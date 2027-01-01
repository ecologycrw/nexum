#include "ScenePass.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>

#include "BufferUpload.hpp"
#include "GpuColor.hpp"
#include "MeshStoreAccess.hpp"
#include "Nexum/Core/Math.hpp"
#include "PassCounting.hpp"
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

// Each mesh binds its texture with the one sampler of the pass.
constexpr Uint32 kSamplersPerMesh = 1;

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
    return CreateGpuBuffer(device, SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, kPaletteBytes,
                           "palette of bones");
}

[[nodiscard]] core::Result<void> CheckDraw(const MeshDraw& draw, std::size_t bones,
                                           const SceneStores& stores) {
    const Mesh* const mesh = MeshStoreAccess::Find(stores.meshes, draw.mesh);
    if (mesh == nullptr) {
        return core::MakeError("the scene draws a mesh that is not in the store");
    }
    if (TextureStoreAccess::Find(stores.textures, draw.texture) == nullptr) {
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

} // namespace

core::Result<void> CheckScene(SDL_GPUDevice* device, const SceneList& list, const SceneStores& stores) {
    if (MeshStoreAccess::Device(stores.meshes) != device) {
        return core::MakeError("the meshes of the scene belong to another GPU device");
    }
    if (TextureStoreAccess::Device(stores.textures) != device) {
        return core::MakeError("the textures of the scene belong to another GPU device");
    }
    for (const MeshDraw& draw : list.Draws()) {
        if (auto valid = CheckDraw(draw, list.Bones().size(), stores); !valid) {
            return valid;
        }
    }
    return CheckGround(device, list, stores.grounds);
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
    auto paletteUpload = CreateUploadBuffer(device, kPaletteBytes, "upload buffer of the bones");
    if (!paletteUpload) {
        return tl::unexpected(paletteUpload.error());
    }
    return ScenePass(device, colorFormat, std::move(*pipelines),
                     Depth{.format = depthFormat, .size = size, .texture = std::move(*depth)},
                     std::move(*sampler),
                     Palette{.bones = std::move(*palette), .upload = std::move(*paletteUpload)});
}

ScenePass::ScenePass(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, PipelineCache pipelines,
                     Depth depth, GpuSamplerPointer sampler, Palette palette) noexcept
    : m_device(device), m_colorFormat(colorFormat), m_pipelines(std::move(pipelines)),
      m_depth(std::move(depth)), m_sampler(std::move(sampler)), m_palette(std::move(palette)) {}

core::Result<void> ScenePass::Prepare(const SceneList& list) {
    if (!list.GroundParts().empty() && !m_ground) {
        auto made = GroundPass::Create(m_device, m_colorFormat, m_depth.format);
        if (!made) {
            return tl::unexpected(made.error());
        }
        m_ground.emplace(std::move(*made));
    }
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
                                           const SceneList& list, const SceneStores& stores) const {
    const BufferContent bones{.buffer = m_palette.bones.get(), .bytes = std::as_bytes(list.Bones())};
    if (auto sent =
            RecordBufferUpload(m_device, commands, m_palette.upload.get(), bones, "the bones of the scene");
        !sent) {
        return tl::unexpected(sent.error());
    }
    const auto pass = BeginScene(commands, target, m_depth.texture.get(), list.ClearColor());
    if (!pass) {
        return tl::unexpected(pass.error());
    }
    auto drawn = RecordParts(*pass, commands, list, stores);
    SDL_EndGPURenderPass(*pass);
    return drawn;
}

core::Result<FrameStats> ScenePass::RecordParts(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                                const SceneList& list, const SceneStores& stores) const {
    FrameStats stats;
    if (!list.GroundParts().empty()) {
        if (!m_ground || stores.grounds == nullptr) {
            return core::MakeError("the scene draws a ground that was not prepared");
        }
        const auto ground = m_ground->Record(pass, commands, list, *stores.grounds, m_sampler.get());
        if (!ground) {
            return tl::unexpected(ground.error());
        }
        stats.ground = *ground;
    }
    // The ground has constants of its own in the same place, so those of the meshes come after it.
    PushFrameConstants(commands, list);
    const auto meshes = RecordDraws(pass, commands, list, stores);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    stats.scene = *meshes;
    return stats;
}

core::Result<PassStats> ScenePass::RecordDraws(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                               const SceneList& list, const SceneStores& stores) const {
    PassStats stats;
    SceneList::DrawOrder order{};
    const std::span<const MeshDraw> draws = list.Draws();
    SDL_GPUGraphicsPipeline* bound = nullptr;
    for (const std::uint16_t place : list.DrawingOrder(order)) {
        const MeshDraw& draw = draws[place];
        const Mesh* const mesh = MeshStoreAccess::Find(stores.meshes, draw.mesh);
        const Texture* const texture = TextureStoreAccess::Find(stores.textures, draw.texture);
        if (mesh == nullptr || texture == nullptr) {
            return core::MakeError("the scene draws a mesh or a texture that is not in its store");
        }
        SDL_GPUGraphicsPipeline* const pipeline = m_pipelines.Find(draw.material);
        if (pipeline == nullptr) {
            return core::MakeError("the scene draws a mesh whose pipeline was not prepared");
        }
        if (pipeline != bound) {
            BindPipeline(pass, pipeline, m_palette.bones.get());
            CountPipelineChange(stats);
            bound = pipeline;
        }
        PushDrawConstants(commands, draw);
        RecordMesh(pass, *mesh, *texture, m_sampler.get());
        CountSampler(stats);
        CountDraw(stats, mesh->indexCount);
    }
    return stats;
}

} // namespace nexum::render
