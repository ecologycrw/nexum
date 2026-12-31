#include "GpuPipeline.hpp"

#include <string>

#include "GpuColor.hpp"

namespace nexum::render {

core::Result<GpuShaderPointer> CreateGpuShader(SDL_GPUDevice* device, const std::optional<ShaderCode>& code,
                                               ShaderStage stage, ShaderResources resources,
                                               const char* what) {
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
        return tl::unexpected(SdlFailure((std::string("could not create a shader of ") + what).c_str()));
    }
    return shader;
}

core::Result<GpuGraphicsPipelinePointer> CreateGpuPipeline(SDL_GPUDevice* device,
                                                           const SDL_GPUGraphicsPipelineCreateInfo& state,
                                                           const PipelineParts& parts, const char* what) {
    const SDL_GPUVertexBufferDescription vertexBuffer{.slot = 0,
                                                      .pitch = parts.vertexBytes,
                                                      .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX,
                                                      .instance_step_rate = 0};
    SDL_GPUColorTargetDescription colorTarget{};
    colorTarget.format = parts.colorFormat;
    colorTarget.blend_state = parts.blending;

    SDL_GPUGraphicsPipelineCreateInfo info = state;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.vertex_shader = parts.vertexShader;
    info.fragment_shader = parts.pixelShader;
    info.vertex_input_state.vertex_buffer_descriptions = &vertexBuffer;
    info.vertex_input_state.num_vertex_buffers = 1;
    info.vertex_input_state.vertex_attributes = parts.attributes.data();
    info.vertex_input_state.num_vertex_attributes = static_cast<Uint32>(parts.attributes.size());
    info.target_info.color_target_descriptions = &colorTarget;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = parts.depthFormat;
    info.target_info.has_depth_stencil_target = parts.depthFormat != SDL_GPU_TEXTUREFORMAT_INVALID;
    GpuGraphicsPipelinePointer pipeline(SDL_CreateGPUGraphicsPipeline(device, &info),
                                        ReleaseGpuGraphicsPipeline{device});
    if (!pipeline) {
        return tl::unexpected(SdlFailure((std::string("could not create a pipeline of ") + what).c_str()));
    }
    return pipeline;
}

} // namespace nexum::render
