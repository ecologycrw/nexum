#include "ShaderCode.hpp"

#include <array>

namespace nexum::render {

namespace {

// The bytes that the target nexum_render_shaders wrote, aligned to 16 bytes: Vulkan reads SPIR-V in words of
// 4 bytes, and SDL hands it the bytes as they are.
alignas(16) constexpr auto kGroundVertexSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Ground.vert.spv.inc"
});
alignas(16) constexpr auto kGroundVertexDxil = std::to_array<std::uint8_t>({
#include "Shaders/Ground.vert.dxil.inc"
});
alignas(16) constexpr auto kGroundVertexMsl = std::to_array<std::uint8_t>({
#include "Shaders/Ground.vert.msl.inc"
});
alignas(16) constexpr auto kGroundPixelSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Ground.frag.spv.inc"
});
alignas(16) constexpr auto kGroundPixelDxil = std::to_array<std::uint8_t>({
#include "Shaders/Ground.frag.dxil.inc"
});
alignas(16) constexpr auto kGroundPixelMsl = std::to_array<std::uint8_t>({
#include "Shaders/Ground.frag.msl.inc"
});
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
alignas(16) constexpr auto kOverlayVertexSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.vert.spv.inc"
});
alignas(16) constexpr auto kOverlayVertexDxil = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.vert.dxil.inc"
});
alignas(16) constexpr auto kOverlayVertexMsl = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.vert.msl.inc"
});
alignas(16) constexpr auto kOverlayPixelSpirv = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.frag.spv.inc"
});
alignas(16) constexpr auto kOverlayPixelDxil = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.frag.dxil.inc"
});
alignas(16) constexpr auto kOverlayPixelMsl = std::to_array<std::uint8_t>({
#include "Shaders/Overlay.frag.msl.inc"
});

// The two stages of one way of drawing, in one format.
struct StagePair {
    std::span<const std::uint8_t> vertex;
    std::span<const std::uint8_t> pixel;
};

// The two stages of one way of drawing, in the three formats.
struct ShaderFormats {
    StagePair spirv;
    StagePair dxil;
    StagePair msl;
};

[[nodiscard]] ShaderCode Code(SDL_GPUShaderFormat format, ShaderStage stage, const StagePair& pair,
                              const char* entryPoint) noexcept {
    return ShaderCode{.format = format,
                      .bytes = stage == ShaderStage::Vertex ? pair.vertex : pair.pixel,
                      .entryPoint = entryPoint};
}

// The first format that the device accepts, in the order SPIR-V, DXIL and MSL.
[[nodiscard]] std::optional<ShaderCode> Choose(const ShaderFormats& formats, ShaderStage stage,
                                               SDL_GPUShaderFormat accepted) noexcept {
    if ((accepted & SDL_GPU_SHADERFORMAT_SPIRV) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_SPIRV, stage, formats.spirv, "main");
    }
    if ((accepted & SDL_GPU_SHADERFORMAT_DXIL) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_DXIL, stage, formats.dxil, "main");
    }
    if ((accepted & SDL_GPU_SHADERFORMAT_MSL) != 0) {
        return Code(SDL_GPU_SHADERFORMAT_MSL, stage, formats.msl, "main0");
    }
    return std::nullopt;
}

} // namespace

std::optional<ShaderCode> ModelShader(ShaderStage stage, SDL_GPUShaderFormat accepted) noexcept {
    const ShaderFormats formats{.spirv = {.vertex = kModelVertexSpirv, .pixel = kModelPixelSpirv},
                                .dxil = {.vertex = kModelVertexDxil, .pixel = kModelPixelDxil},
                                .msl = {.vertex = kModelVertexMsl, .pixel = kModelPixelMsl}};
    return Choose(formats, stage, accepted);
}

std::optional<ShaderCode> GroundShader(ShaderStage stage, SDL_GPUShaderFormat accepted) noexcept {
    const ShaderFormats formats{.spirv = {.vertex = kGroundVertexSpirv, .pixel = kGroundPixelSpirv},
                                .dxil = {.vertex = kGroundVertexDxil, .pixel = kGroundPixelDxil},
                                .msl = {.vertex = kGroundVertexMsl, .pixel = kGroundPixelMsl}};
    return Choose(formats, stage, accepted);
}

std::optional<ShaderCode> OverlayShader(ShaderStage stage, SDL_GPUShaderFormat accepted) noexcept {
    const ShaderFormats formats{.spirv = {.vertex = kOverlayVertexSpirv, .pixel = kOverlayPixelSpirv},
                                .dxil = {.vertex = kOverlayVertexDxil, .pixel = kOverlayPixelDxil},
                                .msl = {.vertex = kOverlayVertexMsl, .pixel = kOverlayPixelMsl}};
    return Choose(formats, stage, accepted);
}

} // namespace nexum::render
