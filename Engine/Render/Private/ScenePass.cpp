#include "ScenePass.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include "BufferUpload.hpp"
#include "GpuColor.hpp"
#include "MeshStoreAccess.hpp"
#include "Nexum/Core/Math.hpp"
#include "TextureStoreAccess.hpp"

namespace nexum::render {

namespace {

// The palette of the GPU has room for every bone a list may have, 48 bytes each, as Model.vert.hlsl reads
// them.
constexpr std::uint32_t kPaletteBytes =
    static_cast<std::uint32_t>(SceneList::kMaxBones * sizeof(PaletteBone));

// The constants of the shaders, in the layout of their cbuffers, which SDL asks to follow std140.
struct FrameConstants {
    // Column by column, as the core keeps it and the shader reads it.
    core::Mat4 viewProjection;
    core::Vec4 lightDirection;
    core::Vec4 lightFactor;
};
static_assert(sizeof(FrameConstants) == 96);

struct DrawConstants {
    core::Vec4 objectLight;
    std::uint32_t firstBone = 0;
    std::uint32_t usesLightFactor = 0;
    std::array<std::uint32_t, 2> padding{};
};
static_assert(sizeof(DrawConstants) == 32);

struct CutConstants {
    core::Vec4 cut;
};
static_assert(sizeof(CutConstants) == 16);

// The slots of the uniform buffers: b0 and b1 of the vertex stage, b0 of the pixel stage.
constexpr Uint32 kFrameSlot = 0;
constexpr Uint32 kDrawSlot = 1;
constexpr Uint32 kCutSlot = 0;

// Each mesh binds its texture with the one sampler of the pass, and draws a list of triangles.
constexpr Uint32 kSamplersPerMesh = 1;
constexpr std::uint32_t kCornersPerTriangle = 3;

// The most precise depth the GPU keeps: SDL promises D24 or D32 on every GPU, and D16 always.
[[nodiscard]] SDL_GPUTextureFormat DepthFormat(SDL_GPUDevice* device) noexcept {
    for (const SDL_GPUTextureFormat format :
         {SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM}) {
        if (SDL_GPUTextureSupportsFormat(device, format, SDL_GPU_TEXTURETYPE_2D,
                                         SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)) {
            return format;
        }
    }
    return SDL_GPU_TEXTUREFORMAT_D16_UNORM;
}

[[nodiscard]] core::Result<GpuTexturePointer>
CreateDepthTexture(SDL_GPUDevice* device, SDL_GPUTextureFormat format, TextureSize size) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    info.width = size.width;
    info.height = size.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    GpuTexturePointer texture(SDL_CreateGPUTexture(device, &info), ReleaseGpuTexture{device});
    if (!texture) {
        return tl::unexpected(SdlFailure("could not create the depth texture"));
    }
    return texture;
}

// The nearest texel, with the texture repeated beyond 0 and 1.
[[nodiscard]] core::Result<GpuSamplerPointer> CreateSampler(SDL_GPUDevice* device) {
    SDL_GPUSamplerCreateInfo info{};
    info.min_filter = SDL_GPU_FILTER_NEAREST;
    info.mag_filter = SDL_GPU_FILTER_NEAREST;
    info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
    GpuSamplerPointer sampler(SDL_CreateGPUSampler(device, &info), ReleaseGpuSampler{device});
    if (!sampler) {
        return tl::unexpected(SdlFailure("could not create the sampler of the models"));
    }
    return sampler;
}

// The palette of the GPU and the buffer that takes the bones of each scene to it.
[[nodiscard]] core::Result<GpuBufferPointer> CreatePalette(SDL_GPUDevice* device) {
    return CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, kPaletteBytes,
                           "palette of bones");
}

[[nodiscard]] core::Result<GpuTransferBufferPointer> CreatePaletteUpload(SDL_GPUDevice* device) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = kPaletteBytes;
    GpuTransferBufferPointer buffer(SDL_CreateGPUTransferBuffer(device, &info),
                                    ReleaseGpuTransferBuffer{device});
    if (!buffer) {
        return tl::unexpected(SdlFailure("could not create the upload buffer of the bones"));
    }
    return buffer;
}

[[nodiscard]] core::Result<void> CheckDraw(const MeshDraw& draw, std::size_t bones, const MeshStore& meshes,
                                           const TextureStore& textures) {
    const Mesh* const mesh = MeshStoreAccess::Find(meshes, draw.mesh);
    if (mesh == nullptr) {
        return core::MakeError("the scene draws a mesh that is not in the store");
    }
    if (TextureStoreAccess::Find(textures, draw.texture) == nullptr) {
        return core::MakeError("the scene draws a texture that is not in the store");
    }
    if (auto known = CheckBlending(draw.material); !known) {
        return known;
    }
    // A mesh reaches at least its bone 0.
    const std::uint64_t lastBone = std::uint64_t{draw.firstBone} + mesh->boneCount - 1;
    if (lastBone >= bones) {
        return core::MakeError("the scene draws a mesh that reaches bone " + std::to_string(lastBone) +
                               " of the palette, but the list has " + std::to_string(bones) +
                               (bones == 1 ? " bone" : " bones"));
    }
    return {};
}

// Copies the bones of the list to the start of the palette, before the scene draws. Both buffers cycle: when
// an earlier frame still reads one of them, SDL writes into another one, and that frame keeps its bones.
[[nodiscard]] core::Result<void> UploadBones(SDL_GPUDevice* device, SDL_GPUCommandBuffer* commands,
                                             SDL_GPUTransferBuffer* upload, SDL_GPUBuffer* palette,
                                             std::span<const PaletteBone> bones) {
    if (bones.empty()) {
        return {};
    }
    const std::span<const std::byte> bytes = std::as_bytes(bones);
    void* const mapped = SDL_MapGPUTransferBuffer(device, upload, true);
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure("could not write the bones of the scene"));
    }
    std::memcpy(mapped, bytes.data(), bytes.size());
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        return tl::unexpected(SdlFailure("could not start the copy of the bones"));
    }
    const SDL_GPUTransferBufferLocation source{.transfer_buffer = upload, .offset = 0};
    const SDL_GPUBufferRegion destination{
        .buffer = palette, .offset = 0, .size = static_cast<std::uint32_t>(bytes.size())};
    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    SDL_EndGPUCopyPass(copy);
    return {};
}

// Starts the render pass of a scene: the target filled with the clear color, and the depth at the far end, 1,
// kept only during the pass.
[[nodiscard]] core::Result<SDL_GPURenderPass*> BeginScene(SDL_GPUCommandBuffer* commands,
                                                          SDL_GPUTexture* target,
                                                          SDL_GPUTexture* depthTexture,
                                                          core::Rgba8 clearColor) {
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.clear_color = ToFloatColor(clearColor);
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = depthTexture;
    depth.clear_depth = 1.0F;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &color, 1, &depth);
    if (pass == nullptr) {
        return tl::unexpected(SdlFailure("could not start the scene"));
    }
    return pass;
}

// The camera and the light of the list.
void PushFrameConstants(SDL_GPUCommandBuffer* commands, const SceneList& list) noexcept {
    const SceneLight& light = list.Light();
    const FrameConstants frame{.viewProjection = list.ViewProjection(),
                               .lightDirection = core::Vec4{light.direction, 0.0F},
                               .lightFactor = core::Vec4{light.scale, light.offset, light.minimum, 0.0F}};
    SDL_PushGPUVertexUniformData(commands, kFrameSlot, &frame, sizeof(frame));
}

// The light of the mesh, the place of its bones and its cut; the draws that come after it in the command
// buffer use them until the next mesh pushes its own.
void PushDrawConstants(SDL_GPUCommandBuffer* commands, const MeshDraw& draw) noexcept {
    const DrawConstants constants{.objectLight = core::Vec4{draw.light.color, draw.light.alpha},
                                  .firstBone = draw.firstBone,
                                  .usesLightFactor = draw.light.usesDirection ? 1U : 0U,
                                  .padding = {}};
    SDL_PushGPUVertexUniformData(commands, kDrawSlot, &constants, sizeof(constants));
    const CutConstants cut{.cut = core::Vec4{draw.material.cut, 0.0F, 0.0F, 0.0F}};
    SDL_PushGPUFragmentUniformData(commands, kCutSlot, &cut, sizeof(cut));
}

// A pipeline, and the palette its vertex stage reads.
void BindPipeline(SDL_GPURenderPass* pass, SDL_GPUGraphicsPipeline* pipeline,
                  SDL_GPUBuffer* palette) noexcept {
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_BindGPUVertexStorageBuffers(pass, 0, &palette, 1);
}

void RecordMesh(SDL_GPURenderPass* pass, const Mesh& mesh, const Texture& texture,
                SDL_GPUSampler* sampler) noexcept {
    const SDL_GPUBufferBinding vertices{.buffer = mesh.vertices.get(), .offset = 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
    const SDL_GPUBufferBinding indices{.buffer = mesh.indices.get(), .offset = 0};
    SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    const SDL_GPUTextureSamplerBinding binding{.texture = texture.gpu.get(), .sampler = sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, kSamplersPerMesh);
    SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, 1, 0, 0, 0);
}

// Counts a mesh drawn, in the development build.
void CountMesh(FrameStats& stats, const Mesh& mesh) noexcept {
    if constexpr (kFrameStatsEnabled) {
        stats.samplers += kSamplersPerMesh;
        ++stats.draws;
        stats.triangles += mesh.indexCount / kCornersPerTriangle;
    }
}

// Counts a pipeline bound, in the development build.
void CountPipelineChange(FrameStats& stats) noexcept {
    if constexpr (kFrameStatsEnabled) {
        ++stats.pipelineChanges;
    }
}

} // namespace

core::Result<void> CheckScene(SDL_GPUDevice* device, const SceneList& list, const MeshStore& meshes,
                              const TextureStore& textures) {
    if (MeshStoreAccess::Device(meshes) != device) {
        return core::MakeError("the meshes of the scene belong to another GPU device");
    }
    if (TextureStoreAccess::Device(textures) != device) {
        return core::MakeError("the textures of the scene belong to another GPU device");
    }
    for (const MeshDraw& draw : list.Draws()) {
        if (auto valid = CheckDraw(draw, list.Bones().size(), meshes, textures); !valid) {
            return valid;
        }
    }
    return {};
}

core::Result<ScenePass> ScenePass::Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat,
                                          TextureSize size) {
    const SDL_GPUTextureFormat depthFormat = DepthFormat(device);
    auto pipelines = PipelineCache::Create(device, colorFormat, depthFormat);
    if (!pipelines) {
        return tl::unexpected(pipelines.error());
    }
    auto depth = CreateDepthTexture(device, depthFormat, size);
    if (!depth) {
        return tl::unexpected(depth.error());
    }
    auto sampler = CreateSampler(device);
    if (!sampler) {
        return tl::unexpected(sampler.error());
    }
    auto palette = CreatePalette(device);
    if (!palette) {
        return tl::unexpected(palette.error());
    }
    auto paletteUpload = CreatePaletteUpload(device);
    if (!paletteUpload) {
        return tl::unexpected(paletteUpload.error());
    }
    return ScenePass(device, std::move(*pipelines),
                     Depth{.format = depthFormat, .size = size, .texture = std::move(*depth)},
                     std::move(*sampler), std::move(*palette), std::move(*paletteUpload));
}

ScenePass::ScenePass(SDL_GPUDevice* device, PipelineCache pipelines, Depth depth, GpuSamplerPointer sampler,
                     GpuBufferPointer palette, GpuTransferBufferPointer paletteUpload) noexcept
    : m_device(device), m_pipelines(std::move(pipelines)), m_depth(std::move(depth)),
      m_sampler(std::move(sampler)), m_palette(std::move(palette)),
      m_paletteUpload(std::move(paletteUpload)) {}

core::Result<void> ScenePass::Prepare(const SceneList& list) {
    return m_pipelines.Prepare(list.Draws());
}

core::Result<void> ScenePass::FitDepth(TextureSize size) {
    if (size == m_depth.size) {
        return {};
    }
    auto texture = CreateDepthTexture(m_device, m_depth.format, size);
    if (!texture) {
        return tl::unexpected(texture.error());
    }
    // SDL releases the old texture once the GPU has run the frames that use it.
    m_depth.texture = std::move(*texture);
    m_depth.size = size;
    return {};
}

core::Result<FrameStats> ScenePass::Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                           const SceneList& list, const MeshStore& meshes,
                                           const TextureStore& textures) const {
    if (auto sent = UploadBones(m_device, commands, m_paletteUpload.get(), m_palette.get(), list.Bones());
        !sent) {
        return tl::unexpected(sent.error());
    }
    const auto pass = BeginScene(commands, target, m_depth.texture.get(), list.ClearColor());
    if (!pass) {
        return tl::unexpected(pass.error());
    }
    PushFrameConstants(commands, list);
    auto drawn = RecordDraws(*pass, commands, list, meshes, textures);
    SDL_EndGPURenderPass(*pass);
    return drawn;
}

core::Result<FrameStats> ScenePass::RecordDraws(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                                const SceneList& list, const MeshStore& meshes,
                                                const TextureStore& textures) const {
    FrameStats stats;
    SceneList::DrawOrder order{};
    const std::span<const MeshDraw> draws = list.Draws();
    SDL_GPUGraphicsPipeline* bound = nullptr;
    for (const std::uint16_t place : list.DrawingOrder(order)) {
        const MeshDraw& draw = draws[place];
        const Mesh* const mesh = MeshStoreAccess::Find(meshes, draw.mesh);
        const Texture* const texture = TextureStoreAccess::Find(textures, draw.texture);
        if (mesh == nullptr || texture == nullptr) {
            return core::MakeError("the scene draws a mesh or a texture that is not in its store");
        }
        SDL_GPUGraphicsPipeline* const pipeline = m_pipelines.Find(draw.material);
        if (pipeline == nullptr) {
            return core::MakeError("the scene draws a mesh whose pipeline was not prepared");
        }
        if (pipeline != bound) {
            BindPipeline(pass, pipeline, m_palette.get());
            CountPipelineChange(stats);
            bound = pipeline;
        }
        PushDrawConstants(commands, draw);
        RecordMesh(pass, *mesh, *texture, m_sampler.get());
        CountMesh(stats, *mesh);
    }
    return stats;
}

} // namespace nexum::render
