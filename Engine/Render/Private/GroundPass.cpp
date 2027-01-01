#include "GroundPass.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <utility>

#include "GpuPipeline.hpp"
#include "GroundStoreAccess.hpp"
#include "Nexum/Core/Math.hpp"
#include "PassCounting.hpp"
#include "PipelineCache.hpp"
#include "ShaderCode.hpp"

namespace nexum::render {

namespace {

// The inputs of Ground.vert.hlsl, TEXCOORD0 to TEXCOORD4, read from a GroundVertex. The last one takes four
// bytes in a row: the two numbers, how much of the top is seen and who moves.
static_assert(std::is_standard_layout_v<GroundVertex>);
static_assert(offsetof(GroundVertex, lightRow) ==
              offsetof(GroundVertex, lightColumn) + sizeof(std::uint16_t));
static_assert(offsetof(GroundVertex, topTexture) == offsetof(GroundVertex, baseTexture) + 1);
static_assert(offsetof(GroundVertex, topAlpha) == offsetof(GroundVertex, baseTexture) + 2);
static_assert(offsetof(GroundVertex, moving) == offsetof(GroundVertex, baseTexture) + 3);
// The vertex stage reads who moves as two bits.
static_assert(static_cast<unsigned>(MovingTextures::Base) == 1U);
static_assert(static_cast<unsigned>(MovingTextures::Top) == 2U);
static_assert(static_cast<unsigned>(MovingTextures::Both) == 3U);
constexpr std::array<SDL_GPUVertexAttribute, 5> kVertexAttributes{{
    {.location = 0,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3,
     .offset = offsetof(GroundVertex, position)},
    {.location = 1,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
     .offset = offsetof(GroundVertex, baseUv)},
    {.location = 2,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2,
     .offset = offsetof(GroundVertex, topUv)},
    {.location = 3,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_USHORT2,
     .offset = offsetof(GroundVertex, lightColumn)},
    {.location = 4,
     .buffer_slot = 0,
     .format = SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4,
     .offset = offsetof(GroundVertex, baseTexture)},
}};

// What each shader declares: the light and the constants, and the stack of textures.
constexpr ShaderResources kVertexResources{.samplers = 0, .storageBuffers = 1, .uniformBuffers = 1};
constexpr ShaderResources kPixelResources{.samplers = 1, .storageBuffers = 0, .uniformBuffers = 0};

// The constants of the vertex stage, in the layout of its cbuffer, which SDL asks to follow std140.
struct GroundConstants {
    // Column by column, as the core keeps it and the shader reads it.
    core::Mat4 viewProjection;
    std::uint32_t lightColumns = 0;
    GroundMovement movement;
    std::array<std::uint32_t, 3> padding{};
};
static_assert(sizeof(GroundConstants) == 96);
// The four numbers of the movement, one after the other, from the place where the shader reads them.
static_assert(std::is_standard_layout_v<GroundConstants>);
static_assert(offsetof(GroundConstants, movement) == 68);
static_assert(offsetof(GroundMovement, waveHeight) == 4);
static_assert(offsetof(GroundMovement, wavePhase) == 8);
static_assert(offsetof(GroundMovement, wavePhasePerColumn) == 12);
static_assert(sizeof(GroundMovement) == 16);

// The slot of the uniform buffer: b0 of the vertex stage.
constexpr Uint32 kGroundSlot = 0;

[[nodiscard]] core::Result<GpuShaderPointer> CreateShader(SDL_GPUDevice* device, ShaderStage stage,
                                                          ShaderResources resources) {
    return CreateGpuShader(device, GroundShader(stage, SDL_GetGPUShaderFormats(device)), stage, resources,
                           "the ground");
}

[[nodiscard]] core::Result<void> CheckPart(GroundMeshHandle part, const GroundStore& store,
                                           const GroundTextures& textures, const GroundLight& light) {
    const GroundMesh* const mesh = GroundStoreAccess::Find(store, part);
    if (mesh == nullptr) {
        return core::MakeError("the scene draws a part of the ground that is not in the store");
    }
    if (mesh->textureCount > textures.layers) {
        return core::MakeError("the scene draws a part of the ground with the texture " +
                               std::to_string(mesh->textureCount - 1) + ", but the stack has " +
                               std::to_string(textures.layers) +
                               (textures.layers == 1 ? " texture" : " textures"));
    }
    if (mesh->light.columns > light.size.columns || mesh->light.rows > light.size.rows) {
        return core::MakeError("the scene draws a part of the ground that reaches the column " +
                               std::to_string(mesh->light.columns - 1) + " and the row " +
                               std::to_string(mesh->light.rows - 1) + " of the light, but the light has " +
                               std::to_string(light.size.columns) + "x" + std::to_string(light.size.rows) +
                               " corners");
    }
    return {};
}

} // namespace

core::Result<void> CheckGround(SDL_GPUDevice* device, const SceneList& list, const GroundStore* store) {
    if (store != nullptr && GroundStoreAccess::Device(*store) != device) {
        return core::MakeError("the ground of the scene belongs to another GPU device");
    }
    if (list.GroundParts().empty()) {
        return {};
    }
    if (store == nullptr) {
        return core::MakeError("the scene draws a ground, but it came without a store of grounds");
    }
    const GroundTextures* const textures = GroundStoreAccess::Find(*store, list.Ground().textures);
    if (textures == nullptr) {
        return core::MakeError("the scene draws a ground whose textures are not in the store");
    }
    const GroundLight* const light = GroundStoreAccess::Find(*store, list.Ground().light);
    if (light == nullptr) {
        return core::MakeError("the scene draws a ground whose light is not in the store");
    }
    for (const GroundMeshHandle part : list.GroundParts()) {
        if (auto valid = CheckPart(part, *store, *textures, *light); !valid) {
            return valid;
        }
    }
    return {};
}

core::Result<GroundPass> GroundPass::Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat,
                                            SDL_GPUTextureFormat depthFormat) {
    const auto vertexShader = CreateShader(device, ShaderStage::Vertex, kVertexResources);
    if (!vertexShader) {
        return tl::unexpected(vertexShader.error());
    }
    const auto pixelShader = CreateShader(device, ShaderStage::Pixel, kPixelResources);
    if (!pixelShader) {
        return tl::unexpected(pixelShader.error());
    }
    // The default material: opaque, only the front, with the depth tested and written.
    auto pipeline = CreateGpuPipeline(device, MaterialState(MeshMaterial{}),
                                      PipelineParts{.vertexShader = vertexShader->get(),
                                                    .pixelShader = pixelShader->get(),
                                                    .vertexBytes = sizeof(GroundVertex),
                                                    .attributes = kVertexAttributes,
                                                    .colorFormat = colorFormat,
                                                    .blending = {},
                                                    .depthFormat = depthFormat},
                                      "the ground");
    if (!pipeline) {
        return tl::unexpected(pipeline.error());
    }
    return GroundPass(std::move(*pipeline));
}

GroundPass::GroundPass(GpuGraphicsPipelinePointer pipeline) noexcept : m_pipeline(std::move(pipeline)) {}

core::Result<PassStats> GroundPass::Record(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                           const SceneList& list, const GroundStore& store,
                                           SDL_GPUSampler* sampler) const {
    const GroundTextures* const textures = GroundStoreAccess::Find(store, list.Ground().textures);
    const GroundLight* const light = GroundStoreAccess::Find(store, list.Ground().light);
    if (textures == nullptr || light == nullptr) {
        return core::MakeError("the scene draws a ground whose textures or light are not in the store");
    }
    PassStats stats;
    SDL_BindGPUGraphicsPipeline(pass, m_pipeline.get());
    CountPipelineChange(stats);
    SDL_GPUBuffer* const colors = light->colors.get();
    SDL_BindGPUVertexStorageBuffers(pass, 0, &colors, 1);
    const SDL_GPUTextureSamplerBinding binding{.texture = textures->gpu.get(), .sampler = sampler};
    SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
    CountSampler(stats);
    const GroundConstants constants{.viewProjection = list.ViewProjection(),
                                    .lightColumns = light->size.columns,
                                    .movement = list.Ground().movement,
                                    .padding = {}};
    SDL_PushGPUVertexUniformData(commands, kGroundSlot, &constants, sizeof(constants));
    for (const GroundMeshHandle part : list.GroundParts()) {
        const GroundMesh* const mesh = GroundStoreAccess::Find(store, part);
        if (mesh == nullptr) {
            return core::MakeError("the scene draws a part of the ground that is not in the store");
        }
        const SDL_GPUBufferBinding vertices{.buffer = mesh->vertices.get(), .offset = 0};
        SDL_BindGPUVertexBuffers(pass, 0, &vertices, 1);
        const SDL_GPUBufferBinding indices{.buffer = mesh->indices.get(), .offset = 0};
        SDL_BindGPUIndexBuffer(pass, &indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
        SDL_DrawGPUIndexedPrimitives(pass, mesh->indexCount, 1, 0, 0, 0);
        CountDraw(stats, mesh->indexCount);
    }
    return stats;
}

} // namespace nexum::render
