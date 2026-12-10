#include "PipelineCache.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <type_traits>
#include <utility>

#include "GpuColor.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "ShaderCode.hpp"

namespace nexum::render {

namespace {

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

// The place of a material in the cache. The blending is known.
[[nodiscard]] std::size_t WayOf(const MeshMaterial& material) noexcept {
    return (static_cast<std::size_t>(material.blending) * 4) + (material.twoSided ? 2U : 0U) +
           (material.writesDepth ? 1U : 0U);
}

// How the color of a pixel joins the color of the target. A mesh that blends keeps the alpha of the target:
// zero of its own alpha, all of the target's.
[[nodiscard]] SDL_GPUColorTargetBlendState BlendState(Blending blending) noexcept {
    SDL_GPUColorTargetBlendState state{};
    if (blending == Blending::None) {
        return state;
    }
    state.enable_blend = true;
    state.color_blend_op = SDL_GPU_BLENDOP_ADD;
    if (blending == Blending::Alpha) {
        state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
        state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    } else {
        state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
        state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    }
    state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
    state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    return state;
}

// The state of a material: the front of a triangle is the side where the corners 0, 1 and 2 turn
// counterclockwise on the screen, and the depth is always tested "less or equal".
[[nodiscard]] SDL_GPUGraphicsPipelineCreateInfo MaterialState(const MeshMaterial& material) noexcept {
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
    info.rasterizer_state.cull_mode = material.twoSided ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
    info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
    info.rasterizer_state.enable_depth_clip = true;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = material.writesDepth;
    return info;
}

} // namespace

core::Result<void> CheckBlending(const MeshMaterial& material) {
    if (IsKnown(material.blending)) {
        return {};
    }
    return core::MakeError("the scene draws a mesh with an unknown blending (" +
                           std::to_string(static_cast<unsigned>(material.blending)) + ")");
}

core::Result<PipelineCache> PipelineCache::Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat,
                                                  SDL_GPUTextureFormat depthFormat) {
    auto vertexShader = CreateShader(device, ShaderStage::Vertex, kVertexResources);
    if (!vertexShader) {
        return tl::unexpected(vertexShader.error());
    }
    auto pixelShader = CreateShader(device, ShaderStage::Pixel, kPixelResources);
    if (!pixelShader) {
        return tl::unexpected(pixelShader.error());
    }
    return PipelineCache(device, colorFormat, depthFormat, std::move(*vertexShader), std::move(*pixelShader));
}

PipelineCache::PipelineCache(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat,
                             SDL_GPUTextureFormat depthFormat, GpuShaderPointer vertexShader,
                             GpuShaderPointer pixelShader) noexcept
    : m_device(device), m_colorFormat(colorFormat), m_depthFormat(depthFormat),
      m_vertexShader(std::move(vertexShader)), m_pixelShader(std::move(pixelShader)) {}

core::Result<void> PipelineCache::Prepare(std::span<const MeshDraw> draws) {
    for (const MeshDraw& draw : draws) {
        if (auto known = CheckBlending(draw.material); !known) {
            return known;
        }
        GpuGraphicsPipelinePointer& pipeline = m_pipelines[WayOf(draw.material)];
        if (pipeline) {
            continue;
        }
        const SDL_GPUVertexBufferDescription vertexBuffer{.slot = 0,
                                                          .pitch = sizeof(MeshVertex),
                                                          .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
                                                          .instance_step_rate = 0};
        SDL_GPUColorTargetDescription colorTarget{};
        colorTarget.format = m_colorFormat;
        colorTarget.blend_state = BlendState(draw.material.blending);

        SDL_GPUGraphicsPipelineCreateInfo info = MaterialState(draw.material);
        info.vertex_shader = m_vertexShader.get();
        info.fragment_shader = m_pixelShader.get();
        info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
        info.vertex_input_state.num_vertex_buffers = 1;
        info.vertex_input_state.vertex_attributes = kVertexAttributes.data();
        info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(kVertexAttributes.size());
        info.target_info.color_target_descriptions = &colorTarget;
        info.target_info.num_color_targets = 1;
        info.target_info.depth_stencil_format = m_depthFormat;
        info.target_info.has_depth_stencil_target = true;
        pipeline = GpuGraphicsPipelinePointer(SDL_CreateGPUGraphicsPipeline(m_device, &info),
                                              ReleaseGpuGraphicsPipeline{m_device});
        if (!pipeline) {
            return tl::unexpected(SdlFailure("could not create a pipeline of the models"));
        }
    }
    return {};
}

SDL_GPUGraphicsPipeline* PipelineCache::Find(const MeshMaterial& material) const noexcept {
    if (!IsKnown(material.blending)) {
        return nullptr;
    }
    return m_pipelines[WayOf(material)].get();
}

} // namespace nexum::render
