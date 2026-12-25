#include "OverlayPass.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <optional>
#include <span>
#include <utility>

#include "BufferUpload.hpp"
#include "GpuColor.hpp"
#include "Nexum/Core/Math.hpp"
#include "ShaderCode.hpp"
#include "TextureStoreAccess.hpp"

namespace nexum::render {

namespace {

// The vertex buffer and the index buffer of the GPU hold a full list. The buffer that takes each list to them
// holds both, the indices after the vertices.
constexpr std::uint32_t kVertexBytes =
    static_cast<std::uint32_t>(OverlayList::kMaxVertices * sizeof(OverlayVertex));
constexpr std::uint32_t kIndexBytes =
    static_cast<std::uint32_t>(OverlayList::kMaxIndices * sizeof(OverlayIndex));

// Metal, on macOS, copies between buffers only sizes and offsets that are multiples of 4 bytes. The vertices
// have 20 bytes each; the indices, 2, so an odd number of them is copied with 2 bytes more, which no command
// reads.
constexpr std::uint32_t kCopyAlignment = 4;
static_assert(sizeof(OverlayVertex) % kCopyAlignment == 0);
static_assert(kVertexBytes % kCopyAlignment == 0 && kIndexBytes % kCopyAlignment == 0);

// The constants of the vertex stage, in the layout of its cbuffer, which SDL asks to follow std140: the size
// of the target, and the rest of its 16 bytes.
struct TargetConstants {
    core::Vec2 size;
    core::Vec2 padding;
};
static_assert(sizeof(TargetConstants) == 16);

// The slot of the uniform buffer: b0 of the vertex stage.
constexpr Uint32 kTargetSlot = 0;

// Each texture is bound with the sampler of its sampling, and each command draws a list of triangles.
constexpr Uint32 kSamplersPerTexture = 1;
constexpr std::uint32_t kCornersPerTriangle = 3;

// The inputs of Overlay.vert.hlsl, TEXCOORD0 to TEXCOORD2, read from an OverlayVertex. The four bytes of the
// color become numbers from 0 to 1.
constexpr std::array<SDL_GPUVertexAttribute, 3> kVertexAttributes{{
    {.location = 0,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
     .offset = offsetof(OverlayVertex, position)},
    {.location = 1,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
     .offset = offsetof(OverlayVertex, uv)},
    {.location = 2,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM,
     .offset = offsetof(OverlayVertex, color)},
}};

// The shader of one stage, as Overlay.vert.hlsl and Overlay.frag.hlsl declare it: the constants of the target
// in the vertex stage, the texture in the pixel stage. PipelineCache.cpp creates the shaders of the models
// the same way: a third kind of shader makes one function of both (docs/CONVENTIONS.md, "Regra de três").
[[nodiscard]] core::Result<GpuShaderPointer> CreateShader(SDL_GPUDevice* device, ShaderStage stage) {
    const std::optional<ShaderCode> code = OverlayShader(stage, SDL_GetGPUShaderFormats(device));
    if (!code) {
        return core::MakeError("the GPU takes none of the formats of the shaders (SPIR-V, DXIL and MSL)");
    }
    const bool vertex = stage == ShaderStage::Vertex;
    SDL_GPUShaderCreateInfo info{};
    info.code_size = code->bytes.size();
    info.code = code->bytes.data();
    info.entrypoint = code->entryPoint;
    info.format = code->format;
    info.stage = vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = vertex ? 0 : kSamplersPerTexture;
    info.num_uniform_buffers = vertex ? 1 : 0;
    GpuShaderPointer shader(SDL_CreateGPUShader(device, &info), ReleaseGpuShader{device});
    if (!shader) {
        return tl::unexpected(SdlFailure("could not create a shader of the overlay"));
    }
    return shader;
}

// The color of a pixel mixed by its alpha with the color of the target, which keeps its own alpha: zero of
// the alpha of the pixel, all of the target's.
[[nodiscard]] SDL_GPUColorTargetBlendState BlendState() noexcept {
    SDL_GPUColorTargetBlendState state{};
    state.enable_blend = true;
    state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    return state;
}

// Both sides of each triangle, with no depth: the commands cover the scene and each other in their order.
[[nodiscard]] core::Result<GpuGraphicsPipelinePointer> CreatePipeline(SDL_GPUDevice* device,
                                                                      SDL_GPUTextureFormat colorFormat) {
    auto vertexShader = CreateShader(device, ShaderStage::Vertex);
    if (!vertexShader) {
        return tl::unexpected(vertexShader.error());
    }
    auto pixelShader = CreateShader(device, ShaderStage::Pixel);
    if (!pixelShader) {
        return tl::unexpected(pixelShader.error());
    }
    const SDL_GPUVertexBufferDescription vertexBuffer{.slot = 0,
                                                      .pitch = sizeof(OverlayVertex),
                                                      .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
                                                      .instance_step_rate = 0};
    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format = colorFormat;
    colorTarget.blend_state = BlendState();

    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader->get();
    info.fragment_shader = pixelShader->get();
    info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = kVertexAttributes.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(kVertexAttributes.size());
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
    info.target_info.color_target_descriptions = &colorTarget;
    info.target_info.num_color_targets = 1;
    info.target_info.has_depth_stencil_target = false;
    // The pipeline keeps what it needs of the shaders, which SDL releases when this function returns.
    GpuGraphicsPipelinePointer pipeline(SDL_CreateGPUGraphicsPipeline(device, &info),
                                        ReleaseGpuGraphicsPipeline{device});
    if (!pipeline) {
        return tl::unexpected(SdlFailure("could not create the pipeline of the overlay"));
    }
    return pipeline;
}

// The filter for a texture drawn smaller or larger than it is, with the texture clamped to its edges beyond 0
// and 1.
[[nodiscard]] core::Result<GpuSamplerPointer> CreateSampler(SDL_GPUDevice* device, SDL_GPUFilter filter) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = filter;
    info.mag_filter = filter;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    GpuSamplerPointer sampler(SDL_CreateGPUSampler(device, &info), ReleaseGpuSampler{device});
    if (!sampler) {
        return tl::unexpected(SdlFailure("could not create the sampler of the overlay"));
    }
    return sampler;
}

[[nodiscard]] core::Result<GpuTransferBufferPointer> CreateUpload(SDL_GPUDevice* device) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = kVertexBytes + kIndexBytes;
    GpuTransferBufferPointer buffer(SDL_CreateGPUTransferBuffer(device, &info),
                                    ReleaseGpuTransferBuffer{device});
    if (!buffer) {
        return tl::unexpected(SdlFailure("could not create the upload buffer of the overlay"));
    }
    return buffer;
}

// The bytes of a part of the list, rounded up to the copies that Metal takes.
[[nodiscard]] std::uint32_t CopySize(std::size_t bytes) noexcept {
    const auto exact = static_cast<std::uint32_t>(bytes);
    return (exact + kCopyAlignment - 1) / kCopyAlignment * kCopyAlignment;
}

// Copies the vertices and the indices of the list to the start of their buffers. All of them cycle: when an
// earlier frame still reads one of them, SDL writes into another one, and that frame keeps its list.
[[nodiscard]] core::Result<void> UploadList(SDL_GPUDevice* device, SDL_GPUCommandBuffer* commands,
                                            SDL_GPUTransferBuffer* upload, SDL_GPUBuffer* vertexBuffer,
                                            SDL_GPUBuffer* indexBuffer, const OverlayList& list) {
    const std::span<const std::byte> vertices = std::as_bytes(list.Vertices());
    const std::span<const std::byte> indices = std::as_bytes(list.Indices());
    auto* const mapped = static_cast<std::byte*>(SDL_MapGPUTransferBuffer(device, upload, true));
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure("could not write the overlay"));
    }
    std::memcpy(mapped, vertices.data(), vertices.size());
    std::memcpy(mapped + kVertexBytes, indices.data(), indices.size());
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        return tl::unexpected(SdlFailure("could not start the copy of the overlay"));
    }
    if (!vertices.empty()) {
        const SDL_GPUTransferBufferLocation source{.transfer_buffer = upload, .offset = 0};
        const SDL_GPUBufferRegion destination{
            .buffer = vertexBuffer, .offset = 0, .size = CopySize(vertices.size())};
        SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    }
    if (!indices.empty()) {
        const SDL_GPUTransferBufferLocation source{.transfer_buffer = upload, .offset = kVertexBytes};
        const SDL_GPUBufferRegion destination{
            .buffer = indexBuffer, .offset = 0, .size = CopySize(indices.size())};
        SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    }
    SDL_EndGPUCopyPass(copy);
    return {};
}

// Starts the render pass of the overlay, which keeps what the target has.
[[nodiscard]] core::Result<SDL_GPURenderPass*> BeginOverlay(SDL_GPUCommandBuffer* commands,
                                                            SDL_GPUTexture* target) {
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.load_op = SDL_GPU_LOADOP_LOAD;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &color, 1, nullptr);
    if (pass == nullptr) {
        return tl::unexpected(SdlFailure("could not start the overlay"));
    }
    return pass;
}

// The part of a clip rectangle inside a target of `size` pixels, or nothing when none of it is: a rectangle
// that passes the edges is cut to them, because Vulkan refuses a scissor with a corner outside the target.
// The sums use 64 bits, so a rectangle near the limits of 32 bits cannot overflow.
[[nodiscard]] std::optional<SDL_Rect> ScissorOf(const ClipRect& clip, TextureSize size) noexcept {
    const std::int64_t left = std::max<std::int64_t>(clip.x, 0);
    const std::int64_t top = std::max<std::int64_t>(clip.y, 0);
    const std::int64_t right = std::min<std::int64_t>(std::int64_t{clip.x} + clip.width, size.width);
    const std::int64_t bottom = std::min<std::int64_t>(std::int64_t{clip.y} + clip.height, size.height);
    if (right <= left || bottom <= top) {
        return std::nullopt;
    }
    return SDL_Rect{.x = static_cast<int>(left),
                    .y = static_cast<int>(top),
                    .w = static_cast<int>(right - left),
                    .h = static_cast<int>(bottom - top)};
}

// Counts a texture bound, in the development build.
void CountTexture(PassStats& stats) noexcept {
    if constexpr (kFrameStatsEnabled) {
        stats.samplers += kSamplersPerTexture;
    }
}

// Counts a command drawn, in the development build.
void CountCommand(PassStats& stats, const OverlayCommand& command) noexcept {
    if constexpr (kFrameStatsEnabled) {
        ++stats.draws;
        stats.triangles += command.indexCount / kCornersPerTriangle;
    }
}

// Counts the pipeline bound, in the development build.
void CountPipeline(PassStats& stats) noexcept {
    if constexpr (kFrameStatsEnabled) {
        ++stats.pipelineChanges;
    }
}

} // namespace

core::Result<void> CheckOverlay(const OverlayList* list, const TextureStore& textures) {
    if (list == nullptr) {
        return {};
    }
    for (const OverlayCommand& command : list->Commands()) {
        if (TextureStoreAccess::Find(textures, command.texture) == nullptr) {
            return core::MakeError("the overlay draws a texture that is not in the store");
        }
    }
    return {};
}

core::Result<OverlayPass> OverlayPass::Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat) {
    auto pipeline = CreatePipeline(device, colorFormat);
    if (!pipeline) {
        return tl::unexpected(pipeline.error());
    }
    auto smooth = CreateSampler(device, SDL_GPU_FILTER_LINEAR);
    if (!smooth) {
        return tl::unexpected(smooth.error());
    }
    auto sharp = CreateSampler(device, SDL_GPU_FILTER_NEAREST);
    if (!sharp) {
        return tl::unexpected(sharp.error());
    }
    auto vertices =
        CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_VERTEX, kVertexBytes, "vertices of the overlay");
    if (!vertices) {
        return tl::unexpected(vertices.error());
    }
    auto indices = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_INDEX, kIndexBytes, "indices of the overlay");
    if (!indices) {
        return tl::unexpected(indices.error());
    }
    auto upload = CreateUpload(device);
    if (!upload) {
        return tl::unexpected(upload.error());
    }
    return OverlayPass(
        device, std::move(*pipeline), Samplers{.smooth = std::move(*smooth), .sharp = std::move(*sharp)},
        Buffers{
            .vertices = std::move(*vertices), .indices = std::move(*indices), .upload = std::move(*upload)});
}

OverlayPass::OverlayPass(SDL_GPUDevice* device, GpuGraphicsPipelinePointer pipeline, Samplers samplers,
                         Buffers buffers) noexcept
    : m_device(device), m_pipeline(std::move(pipeline)), m_samplers(std::move(samplers)),
      m_buffers(std::move(buffers)) {}

core::Result<PassStats> OverlayPass::Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                            TextureSize size, const OverlayList& list,
                                            const TextureStore& textures) const {
    if (auto sent = UploadList(m_device, commands, m_buffers.upload.get(), m_buffers.vertices.get(),
                               m_buffers.indices.get(), list);
        !sent) {
        return tl::unexpected(sent.error());
    }
    const auto pass = BeginOverlay(commands, target);
    if (!pass) {
        return tl::unexpected(pass.error());
    }
    SDL_BindGPUGraphicsPipeline(*pass, m_pipeline.get());
    const TargetConstants constants{
        .size = core::Vec2{static_cast<float>(size.width), static_cast<float>(size.height)},
        .padding = core::Vec2{0.0F, 0.0F}};
    SDL_PushGPUVertexUniformData(commands, kTargetSlot, &constants, sizeof(constants));
    const SDL_GPUBufferBinding vertices{.buffer = m_buffers.vertices.get(), .offset = 0};
    SDL_BindGPUVertexBuffers(*pass, 0, &vertices, 1);
    const SDL_GPUBufferBinding indices{.buffer = m_buffers.indices.get(), .offset = 0};
    SDL_BindGPUIndexBuffer(*pass, &indices, SDL_GPU_INDEXELEMENTSIZE_16BIT);
    auto drawn = RecordCommands(*pass, size, list, textures);
    SDL_EndGPURenderPass(*pass);
    if (drawn) {
        CountPipeline(*drawn);
    }
    return drawn;
}

SDL_GPUSampler* OverlayPass::SamplerOf(TextureSampling sampling) const noexcept {
    return sampling == TextureSampling::Sharp ? m_samplers.sharp.get() : m_samplers.smooth.get();
}

core::Result<PassStats> OverlayPass::RecordCommands(SDL_GPURenderPass* pass, TextureSize size,
                                                    const OverlayList& list,
                                                    const TextureStore& textures) const {
    PassStats stats;
    // The texture is bound again, with its sampler, only when it changes: the commands of a list often share
    // one.
    const Texture* bound = nullptr;
    for (const OverlayCommand& command : list.Commands()) {
        const Texture* const texture = TextureStoreAccess::Find(textures, command.texture);
        if (texture == nullptr) {
            return core::MakeError("the overlay draws a texture that is not in its store");
        }
        const std::optional<SDL_Rect> scissor = ScissorOf(command.clip, size);
        if (!scissor || command.indexCount == 0) {
            continue;
        }
        SDL_SetGPUScissor(pass, &*scissor);
        if (texture != bound) {
            const SDL_GPUTextureSamplerBinding binding{.texture = texture->gpu.get(),
                                                       .sampler = SamplerOf(texture->sampling)};
            SDL_BindGPUFragmentSamplers(pass, 0, &binding, kSamplersPerTexture);
            CountTexture(stats);
            bound = texture;
        }
        // The indices of a command with indices reach only vertices of the list (OverlayList::AddCommand), so
        // its offset is below OverlayList::kMaxVertices and fits in 32 bits with a sign.
        SDL_DrawGPUIndexedPrimitives(pass, command.indexCount, 1, command.firstIndex,
                                     static_cast<Sint32>(command.vertexOffset), 0);
        CountCommand(stats, command);
    }
    return stats;
}

} // namespace nexum::render
