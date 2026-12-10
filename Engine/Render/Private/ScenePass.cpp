#include "ScenePass.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <type_traits>
#include <utility>

#include "BufferUpload.hpp"
#include "GpuColor.hpp"
#include "MeshStoreAccess.hpp"
#include "Nexum/Core/Math.hpp"
#include "ShaderCode.hpp"
#include "TextureStoreAccess.hpp"

namespace nexum::render {

namespace {

// The palette has a single bone, at the identity: every vertex is drawn where the mesh puts it. The bones of
// the game come with the skinning of the models.
constexpr std::uint32_t kPaletteBones = 1;

// One bone of the palette, as Model.vert.hlsl reads it: the three rows of a 3 x 4 matrix.
using PaletteRows = std::array<float, 12>;
constexpr PaletteRows kIdentityRows{1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F};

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

// The inputs of Model.vert.hlsl, TEXCOORD0 to TEXCOORD3, read from a MeshVertex.
static_assert(std::is_standard_layout_v<MeshVertex>);
static_assert(offsetof(MeshVertex, normalBone) == offsetof(MeshVertex, positionBone) + sizeof(std::uint16_t));
constexpr std::array<SDL_GPUVertexAttribute, 4> kVertexAttributes{{
    {.location = 0,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
     .offset = offsetof(MeshVertex, position)},
    {.location = 1,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
     .offset = offsetof(MeshVertex, normal)},
    {.location = 2,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
     .offset = offsetof(MeshVertex, uv)},
    {.location = 3,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_USHORT2,
     .offset = offsetof(MeshVertex, positionBone)},
}};

// What each shader declares, as the reflection of shadercross gives it.
struct ShaderResources {
    Uint32 samplers = 0;
    Uint32 storageBuffers = 0;
    Uint32 uniformBuffers = 0;
};
constexpr ShaderResources kVertexResources{.samplers = 0, .storageBuffers = 1, .uniformBuffers = 2};
constexpr ShaderResources kPixelResources{.samplers = 1, .storageBuffers = 0, .uniformBuffers = 1};

[[nodiscard]] core::Result<GpuShaderPointer> CreateShader(SDL_GPUDevice* device, ShaderStage stage,
                                                          ShaderResources resources) {
    const std::optional<ShaderCode> code = ModelShader(stage, SDL_GetGPUShaderFormats(device));
    if (!code) {
        return core::MakeError("the GPU takes none of the formats of the shaders (SPIR-V, DXIL and MSL)");
    }
    SDL_GPUShaderCreateInfo info{};
    info.code_size = code->bytes.size();
    info.code = code->bytes.data();
    info.entrypoint = code->entryPoint;
    info.format = code->format;
    info.stage = stage == ShaderStage::Vertex ? SDL_GPU_SHADERSTAGE_VERTEX : SDL_GPU_SHADERSTAGE_FRAGMENT;
    info.num_samplers = resources.samplers;
    info.num_storage_buffers = resources.storageBuffers;
    info.num_uniform_buffers = resources.uniformBuffers;
    GpuShaderPointer shader(SDL_CreateGPUShader(device, &info), ReleaseGpuShader{device});
    if (!shader) {
        return tl::unexpected(SdlFailure("could not create a shader of the models"));
    }
    return shader;
}

// The state of an opaque mesh: no blending, only the front of each triangle, and the depth tested and
// written. The front is the side where the corners 0, 1 and 2 turn counterclockwise on the screen.
[[nodiscard]] SDL_GPUGraphicsPipelineCreateInfo OpaqueState() noexcept {
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    info.rasterizer_state.enable_depth_clip = true;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    return info;
}

[[nodiscard]] core::Result<GpuGraphicsPipelinePointer>
CreatePipeline(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat) {
    auto vertexShader = CreateShader(device, ShaderStage::Vertex, kVertexResources);
    if (!vertexShader) {
        return tl::unexpected(vertexShader.error());
    }
    auto pixelShader = CreateShader(device, ShaderStage::Pixel, kPixelResources);
    if (!pixelShader) {
        return tl::unexpected(pixelShader.error());
    }
    const SDL_GPUVertexBufferDescription vertexBuffer{.slot = 0,
                                                      .pitch = sizeof(MeshVertex),
                                                      .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
                                                      .instance_step_rate = 0};
    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format = colorFormat;

    SDL_GPUGraphicsPipelineCreateInfo info = OpaqueState();
    info.vertex_shader = vertexShader->get();
    info.fragment_shader = pixelShader->get();
    info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = kVertexAttributes.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(kVertexAttributes.size());
    info.target_info.color_target_descriptions = &colorTarget;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = depthFormat;
    info.target_info.has_depth_stencil_target = true;
    GpuGraphicsPipelinePointer pipeline(SDL_CreateGPUGraphicsPipeline(device, &info),
                                        ReleaseGpuGraphicsPipeline{device});
    if (!pipeline) {
        return tl::unexpected(SdlFailure("could not create the pipeline of the models"));
    }
    return pipeline;
}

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

[[nodiscard]] core::Result<GpuBufferPointer> CreatePalette(SDL_GPUDevice* device) {
    auto palette = CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
                                   static_cast<std::uint32_t>(sizeof(PaletteRows)), "palette of bones");
    if (!palette) {
        return palette;
    }
    const std::array contents{
        BufferContent{.buffer = palette->get(), .bytes = std::as_bytes(std::span(kIdentityRows))}};
    if (auto sent = SubmitBufferUpload(device, contents); !sent) {
        return tl::unexpected(sent.error());
    }
    return palette;
}

[[nodiscard]] core::Result<void> CheckDraw(const MeshDraw& draw, const MeshStore& meshes,
                                           const TextureStore& textures) {
    const Mesh* const mesh = MeshStoreAccess::Find(meshes, draw.mesh);
    if (mesh == nullptr) {
        return core::MakeError("the scene draws a mesh that is not in the store");
    }
    if (TextureStoreAccess::Find(textures, draw.texture) == nullptr) {
        return core::MakeError("the scene draws a texture that is not in the store");
    }
    if (mesh->boneCount > kPaletteBones) {
        return core::MakeError("the scene draws a mesh with " + std::to_string(mesh->boneCount) +
                               " bones, but the palette has " + std::to_string(kPaletteBones));
    }
    return {};
}

// The camera of the list. The light of every vertex is 1, without the factor of the direction, so a pixel is
// its texture: the light of the models comes with the numbers of the game. No pixel is cut (x below 0).
void PushConstants(SDL_GPUCommandBuffer* commands, const SceneList& list) noexcept {
    const FrameConstants frame{
        .viewProjection = list.ViewProjection(), .lightDirection = core::Vec4{}, .lightFactor = core::Vec4{}};
    SDL_PushGPUVertexUniformData(commands, kFrameSlot, &frame, sizeof(frame));
    const DrawConstants draw{.objectLight = core::Vec4{1.0F, 1.0F, 1.0F, 1.0F},
                             .firstBone = 0,
                             .usesLightFactor = 0,
                             .padding = {}};
    SDL_PushGPUVertexUniformData(commands, kDrawSlot, &draw, sizeof(draw));
    const CutConstants cut{.cut = core::Vec4{-1.0F, 0.0F, 0.0F, 0.0F}};
    SDL_PushGPUFragmentUniformData(commands, kCutSlot, &cut, sizeof(cut));
}

void RecordMesh(SDL_GPURenderPass* pass, const Mesh& mesh, const Texture& texture,
                SDL_GPUSampler* sampler) noexcept {
    const SDL_GPUBufferBinding vertices{.buffer = mesh.vertices.get(), .offset = 0};
    SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
    const SDL_GPUBufferBinding indices{.buffer = mesh.indices.get(), .offset = 0};
    SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
    const SDL_GPUTextureSamplerBinding binding{.texture = texture.gpu.get(), .sampler = sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    SDL_DrawGPUIndexedPrimitives(pass, mesh.indexCount, 1, 0, 0, 0);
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
        if (auto valid = CheckDraw(draw, meshes, textures); !valid) {
            return valid;
        }
    }
    return {};
}

core::Result<ScenePass> ScenePass::Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat,
                                          TextureSize size) {
    const SDL_GPUTextureFormat depthFormat = DepthFormat(device);
    auto pipeline = CreatePipeline(device, colorFormat, depthFormat);
    if (!pipeline) {
        return tl::unexpected(pipeline.error());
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
    return ScenePass(std::move(*pipeline), std::move(*depth), std::move(*sampler), std::move(*palette));
}

ScenePass::ScenePass(GpuGraphicsPipelinePointer pipeline, GpuTexturePointer depth, GpuSamplerPointer sampler,
                     GpuBufferPointer palette) noexcept
    : m_pipeline(std::move(pipeline)), m_depth(std::move(depth)), m_sampler(std::move(sampler)),
      m_palette(std::move(palette)) {}

core::Result<void> ScenePass::Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                     const SceneList& list, const MeshStore& meshes,
                                     const TextureStore& textures) const {
    SDL_GPUColorTargetInfo color{};
    color.texture = target;
    color.clear_color = ToFloatColor(list.ClearColor());
    color.load_op = SDL_GPU_LOADOP_CLEAR;
    color.store_op = SDL_GPU_STOREOP_STORE;
    // The depth only matters during the pass: the far end, 1, at the start, and nothing kept at the end.
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = m_depth.get();
    depth.clear_depth = 1.0F;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass* const pass = SDL_BeginGPURenderPass(commands, &color, 1, &depth);
    if (pass == nullptr) {
        return tl::unexpected(SdlFailure("could not start the scene"));
    }
    SDL_BindGPUGraphicsPipeline(pass, m_pipeline.get());
    SDL_GPUBuffer* const palette = m_palette.get();
    SDL_BindGPUVertexStorageBuffers(pass, 0, &palette, 1);
    PushConstants(commands, list);
    for (const MeshDraw& draw : list.Draws()) {
        const Mesh* const mesh = MeshStoreAccess::Find(meshes, draw.mesh);
        const Texture* const texture = TextureStoreAccess::Find(textures, draw.texture);
        if (mesh == nullptr || texture == nullptr) {
            SDL_EndGPURenderPass(pass);
            return core::MakeError("the scene draws a mesh or a texture that is not in its store");
        }
        RecordMesh(pass, *mesh, *texture, m_sampler.get());
    }
    SDL_EndGPURenderPass(pass);
    return {};
}

} // namespace nexum::render
