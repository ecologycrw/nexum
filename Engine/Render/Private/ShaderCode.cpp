#include "ShaderCode.hpp"

#include <array>

namespace nexum::render {

namespace {

// The bytes that the target nexum_render_shaders wrote, aligned to 16 bytes: Vulkan reads SPIR-V in words of
// 4 bytes, and SDL hands it the bytes as they are.
alignas(16) constexpr auto kModelVertexSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Model.vert.spv.inc"
});
alignas(16) constexpr auto kModelVertexDxil = std::to_array<std::uint8_t>({
#include "Shaders/Model.vert.dxil.inc"
});
alignas(16) constexpr auto kModelVertexMsl = std::to_array<std::uint8_t>({
#include "Shaders/Model.vert.msl.inc"
});
alignas(16) constexpr auto kModelPixelSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Model.frag.spv.inc"
});
alignas(16) constexpr auto kModelPixelDxil = std::to_array<std::uint8_t>({
#include "Shaders/Model.frag.dxil.inc"
});
alignas(16) constexpr auto kModelPixelMsl = std::to_array<std::uint8_t>({
#include "Shaders/Model.frag.msl.inc"
});

[[nodiscard]] ShaderCode Code(SDL_GPUShaderFormat format, ShaderStage stage,
                              std::span<const std::uint8_t> vertex, std::span<const std::uint8_t> pixel,
                              const char* entryPoint) noexcept {
    return ShaderCode{
        .format = format, .bytes = stage == ShaderStage::Vertex ? vertex : pixel, .entryPoint = entryPoint};
}

} // namespace

std::optional<ShaderCode> ModelShader(ShaderStage stage, SDL_GPUShaderFormat accepted) noexcept {
    if ((accepted & SDL_GPU_SHADERFORMAT_SPIRV) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_SPIRV, stage, kModelVertexSpirv, kModelPixelSpirv, "main");
    }
    if ((accepted & SDL_GPU_SHADERFORMAT_DXIL) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_DXIL, stage, kModelVertexDxil, kModelPixelDxil, "main");
    }
    if ((accepted & SDL_GPU_SHADERFORMAT_MSL) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_MSL, stage, kModelVertexMsl, kModelPixelMsl, "main0");
    }
    return std::nullopt;
}

} // namespace nexum::render
