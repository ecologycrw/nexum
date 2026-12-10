#pragma once

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "PipelineCache.hpp"

namespace nexum::render {

// Checks a scene before any GPU work starts: both stores belong to the device of the target, every mesh and
// every texture of the list is in its store, every material has a blending the engine knows, and no mesh
// reaches beyond the bones of the list.
[[nodiscard]] core::Result<void> CheckScene(SDL_GPUDevice* device, const SceneList& list,
                                            const MeshStore& meshes, const TextureStore& textures);

// What a target needs to draw scenes into a color texture of one format and size: the pipelines of the models
// (PipelineCache), the depth of each pixel, the sampler of the textures and the palette of bones, with room
// for every bone of a list (SceneList::kMaxBones). Creating it, and making a pipeline that the scenes did not
// use before, ask for memory; recording a scene does not (INV-13). It must be destroyed before its device.
class ScenePass {
public:
    [[nodiscard]] static core::Result<ScenePass> Create(SDL_GPUDevice* device,
                                                        SDL_GPUTextureFormat colorFormat, TextureSize size);

    // Makes the pipelines that the meshes of the list need and the pass does not have yet. CheckScene must
    // have accepted the list.
    [[nodiscard]] core::Result<void> Prepare(const SceneList& list);

    // Records the copy of the bones of the list to the palette, and then a render pass that fills `target`
    // with the clear color of the list and draws its meshes in the order of SceneList::DrawingOrder. `target`
    // has the format and the size of the pass. CheckScene must have accepted the list and the stores, and
    // Prepare must have made its pipelines. Gives what the pass asked of the GPU, counted only in the
    // development build (kFrameStatsEnabled).
    [[nodiscard]] core::Result<FrameStats> Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                                  const SceneList& list, const MeshStore& meshes,
                                                  const TextureStore& textures) const;

private:
    ScenePass(SDL_GPUDevice* device, PipelineCache pipelines, GpuTexturePointer depth,
              GpuSamplerPointer sampler, GpuBufferPointer palette,
              GpuTransferBufferPointer paletteUpload) noexcept;

    // Draws the meshes of the list in their order, in a render pass already started, and counts them.
    [[nodiscard]] core::Result<FrameStats> RecordDraws(SDL_GPURenderPass* pass,
                                                       SDL_GPUCommandBuffer* commands, const SceneList& list,
                                                       const MeshStore& meshes,
                                                       const TextureStore& textures) const;

    SDL_GPUDevice* m_device = nullptr; // Not owned: the device outlives the pass.
    PipelineCache m_pipelines;
    GpuTexturePointer m_depth;
    GpuSamplerPointer m_sampler;
    GpuBufferPointer m_palette;
    GpuTransferBufferPointer m_paletteUpload;
};

} // namespace nexum::render
