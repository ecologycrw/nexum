#pragma once

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace nexum::render {

// Checks the ground of a scene before any GPU work starts: the store belongs to the device of the target, the
// parts, the textures and the light of the list are in it, and no part reaches beyond the textures of the
// stack or the corners of the light. `store` may be null for a list without a ground, the only one with
// nothing to check.
[[nodiscard]] core::Result<void> CheckGround(SDL_GPUDevice* device, const SceneList& list,
                                             const GroundStore* store);

// What a scene needs to draw a ground into a color texture and a depth texture of these formats: the pipeline
// of the shaders Private/Shaders/Ground.vert.hlsl and Ground.frag.hlsl. Creating it asks for memory;
// recording a ground does not (INV-13). It must be destroyed before its device.
class GroundPass {
public:
    [[nodiscard]] static core::Result<GroundPass>
    Create(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, SDL_GPUTextureFormat depthFormat);

    // Draws the parts of the ground of the list, in their order, in a render pass already started, with the
    // sampler of the scene. The textures and the light are bound once, for all of the parts. CheckGround must
    // have accepted the list. Gives what the ground asked of the GPU, counted only in the development build
    // (kFrameStatsEnabled).
    [[nodiscard]] core::Result<PassStats> Record(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                                 const SceneList& list, const GroundStore& store,
                                                 SDL_GPUSampler* sampler) const;

private:
    explicit GroundPass(GpuGraphicsPipelinePointer pipeline) noexcept;

    GpuGraphicsPipelinePointer m_pipeline;
};

} // namespace nexum::render
