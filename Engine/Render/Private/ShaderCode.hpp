#pragma once

#include <cstdint>
#include <optional>
#include <span>

#include <SDL3/SDL.h>

namespace nexum::render {

enum class ShaderStage : std::uint8_t { Vertex, Pixel };

// The code of one shader in one of the formats of SDL GPU, and the function where it starts. The developer
// compiles the shaders, and the build only embeds them (Shaders.cmake and ADR 0048).
struct ShaderCode {
    SDL_GPUShaderFormat format = SDL_GPU_SHADERFORMAT_INVALID;
    std::span<const std::uint8_t> bytes;
    // "main" in SPIR-V and DXIL; the translation to MSL renames it "main0", because main is taken in Metal.
    const char* entryPoint = "";
};

// The shaders that draw a model (Private/Shaders/Model.vert.hlsl and Model.frag.hlsl), in the first format
// that the device accepts, in the order SPIR-V, DXIL and MSL. Nothing when the device accepts none of them.
[[nodiscard]] std::optional<ShaderCode> ModelShader(ShaderStage stage, SDL_GPUShaderFormat accepted) noexcept;

// The shaders that draw a ground (Private/Shaders/Ground.vert.hlsl and Ground.frag.hlsl), chosen in the same
// order.
[[nodiscard]] std::optional<ShaderCode> GroundShader(ShaderStage stage,
                                                     SDL_GPUShaderFormat accepted) noexcept;

// The shaders that draw the overlay (Private/Shaders/Overlay.vert.hlsl and Overlay.frag.hlsl), chosen in the
// same order.
[[nodiscard]] std::optional<ShaderCode> OverlayShader(ShaderStage stage,
                                                      SDL_GPUShaderFormat accepted) noexcept;

} // namespace nexum::render
