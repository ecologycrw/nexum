#pragma once

#include <optional>
#include <span>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "ShaderCode.hpp"

namespace nexum::render {

// What a shader declares, as the reflection of shadercross gives it.
struct ShaderResources {
    Uint32 samplers = 0;
    Uint32 storageBuffers = 0;
    Uint32 uniformBuffers = 0;
};

// Creates the shader of one stage. `code` is the one chosen for the device (ShaderCode.hpp), and nothing when
// the device takes none of the formats. `what` names who draws with it in the errors, as in "the models".
[[nodiscard]] core::Result<GpuShaderPointer> CreateGpuShader(SDL_GPUDevice* device,
                                                             const std::optional<ShaderCode>& code,
                                                             ShaderStage stage, ShaderResources resources,
                                                             const char* what);

// What a pipeline reads and writes: its two shaders, the attributes of its vertices, which come from one
// buffer with `vertexBytes` for each one, and the textures it draws into.
struct PipelineParts {
    SDL_GPUShader* vertexShader = nullptr;
    SDL_GPUShader* pixelShader = nullptr;
    Uint32 vertexBytes = 0;
    std::span<const SDL_GPUVertexAttribute> attributes;
    SDL_GPUTextureFormat colorFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUColorTargetBlendState blending{};
    // Invalid for a pipeline without depth.
    SDL_GPUTextureFormat depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
};

// Creates a pipeline of triangles with these parts. `state` gives the sides of the triangles and the test of
// the depth. The pipeline keeps what it needs of the shaders. `what` names who draws with it in the error.
[[nodiscard]] core::Result<GpuGraphicsPipelinePointer>
CreateGpuPipeline(SDL_GPUDevice* device, const SDL_GPUGraphicsPipelineCreateInfo& state,
                  const PipelineParts& parts, const char* what);

} // namespace nexum::render
