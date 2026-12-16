#pragma once

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// Checks the overlay of a frame before any GPU work starts: every command draws a texture of `textures`. The
// list checked the rest when each part was added (OverlayList), and CheckScene checks that the store belongs
// to the device of the target. A frame without an overlay has nothing to check.
[[nodiscard]] core::Result<void> CheckOverlay(const OverlayList* list, const TextureStore& textures);

// Whether a frame has an overlay to draw: a list, with at least one command. A frame without one draws only
// its scene, and makes nothing for overlays.
[[nodiscard]] inline bool HasCommands(const OverlayList* list) noexcept {
    return list != nullptr && !list->Commands().empty();
}

// What a target needs to draw overlays into a color texture of one format: the pipeline of the overlay
// (Private/Shaders/Overlay.vert.hlsl and Overlay.frag.hlsl), its sampler, and the vertex and index buffers of
// the GPU, with room for a full list (OverlayList::kMaxVertices and kMaxIndices), with the buffer that takes
// each list to them. Creating it asks for memory; recording a list does not (INV-13). It must be destroyed
// before its device.
class OverlayPass {
public:
    [[nodiscard]] static core::Result<OverlayPass> Create(SDL_GPUDevice* device,
                                                          SDL_GPUTextureFormat colorFormat);

    // Records the copy of the vertices and the indices of the list to the GPU, and then a render pass that
    // keeps what `target` has and draws the commands of the list over it, in their order: the triangles of
    // each one, with its texture (the linear filter, clamped to the edges) times the color of each vertex,
    // mixed by their alpha with what is there, only inside its clip rectangle cut to the target, and without
    // changing the alpha of the target. A command whose clip rectangle has nothing inside the target is
    // skipped. `target` has the format of the pass and `size` pixels. CheckOverlay must have accepted the
    // list. Gives what the pass asked of the GPU, counted only in the development build (kFrameStatsEnabled):
    // each texture bound, each command drawn, its triangles and the pipeline.
    [[nodiscard]] core::Result<FrameStats> Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                                  TextureSize size, const OverlayList& list,
                                                  const TextureStore& textures) const;

private:
    // The buffers of the GPU that the vertices and the indices of each list go to.
    struct Buffers {
        GpuBufferPointer vertices;
        GpuBufferPointer indices;
        GpuTransferBufferPointer upload;
    };

    OverlayPass(SDL_GPUDevice* device, GpuGraphicsPipelinePointer pipeline, GpuSamplerPointer sampler,
                Buffers buffers) noexcept;

    // Draws the commands of the list in their order, in a render pass already started with the pipeline and
    // the buffers of the overlay, and counts them.
    [[nodiscard]] core::Result<FrameStats> RecordCommands(SDL_GPURenderPass* pass, TextureSize size,
                                                          const OverlayList& list,
                                                          const TextureStore& textures) const;

    SDL_GPUDevice* m_device = nullptr; // Not owned: the device outlives the pass.
    GpuGraphicsPipelinePointer m_pipeline;
    GpuSamplerPointer m_sampler;
    Buffers m_buffers;
};

} // namespace nexum::render
