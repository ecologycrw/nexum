#pragma once

#include <array>
#include <cstddef>
#include <span>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace nexum::render {

// Whether the engine knows the blending of a material: a value cast from outside the three is refused before
// it reaches the cache.
[[nodiscard]] constexpr bool IsKnown(Blending blending) noexcept {
    return blending == Blending::None || blending == Blending::Alpha || blending == Blending::Add;
}

// Refuses a mesh whose blending the engine does not know, with its number.
[[nodiscard]] core::Result<void> CheckBlending(const MeshMaterial& material);

// The sides of the triangles and the test of the depth of a material: the front of a triangle is the side
// where the corners 0, 1 and 2 turn counterclockwise on the screen, and the depth is always tested "less or
// equal".
[[nodiscard]] SDL_GPUGraphicsPipelineCreateInfo MaterialState(const MeshMaterial& material) noexcept;

// The pipelines of the models, one for each way of drawing a mesh that the scenes have used (IV.9.3 of the
// reference spec): the blending, the sides and whether the depth is written. All of them have the same
// shaders (Private/Shaders/Model.vert.hlsl and Model.frag.hlsl), the same color and depth formats, and the
// depth tested "less or equal". The cut is not part of a pipeline: the pixel stage takes it with each mesh. A
// pipeline is made the first time a scene needs it, before the scene is recorded, and stays until the cache
// is destroyed, which must happen before its device.
class PipelineCache {
public:
    [[nodiscard]] static core::Result<PipelineCache>
    Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat);

    // Makes the pipeline of each mesh of `draws` that the cache does not have yet, and refuses a mesh whose
    // blending is not known (CheckBlending). When no pipeline is missing, it asks for no memory.
    [[nodiscard]] core::Result<void> Prepare(std::span<const MeshDraw> draws);

    // The pipeline of a material, or nullptr when Prepare has not made it.
    [[nodiscard]] SDL_GPUGraphicsPipeline* Find(const MeshMaterial& material) const noexcept;

private:
    // Three blendings, each with one or both sides, and each with the depth written or not.
    static constexpr std::size_t kWaysOfDrawing = std::size_t{3} * 2 * 2;

    PipelineCache(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat,
                  GpuShaderPointer vertexShader, GpuShaderPointer pixelShader) noexcept;

    SDL_GPUDevice* m_device = nullptr; // Not owned: the device outlives the cache.
    SDL_GPUTextureFormat m_colorFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    SDL_GPUTextureFormat m_depthFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    GpuShaderPointer m_vertexShader;
    GpuShaderPointer m_pixelShader;
    std::array<GpuGraphicsPipelinePointer, kWaysOfDrawing> m_pipelines;
};

} // namespace nexum::render
