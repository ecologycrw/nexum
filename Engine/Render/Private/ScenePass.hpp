#pragma once

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// Checks a scene before any GPU work starts: both stores belong to the device of the target, every mesh and
// every texture of the list is in its store, and no mesh reaches beyond the bones of the list.
[[nodiscard]] core::Result<void> CheckScene(SDL_GPUDevice* device, const SceneList& list,
                                            const MeshStore& meshes, const TextureStore& textures);

// What a target needs to draw scenes into a color texture of one format and size: the pipeline of the models
// (Private/Shaders/Model.vert.hlsl and Model.frag.hlsl), the depth of each pixel, the sampler of the textures
// and the palette of bones, with room for every bone of a list (SceneList::kMaxBones). Creating it asks for
// memory, and recording a scene does not (INV-13). It must be destroyed before its device.
class ScenePass {
public:
    [[nodiscard]] static core::Result<ScenePass> Create(SDL_GPUDevice* device,
                                                        SDL_GPUTextureFormat colorFormat, TextureSize size);

    // Records the copy of the bones of the list to the palette, and then a render pass that fills `target`
    // with the clear color of the list and draws its meshes. `target` has the format and the size of the
    // pass. CheckScene must have accepted the list and the stores.
    [[nodiscard]] core::Result<void> Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                            const SceneList& list, const MeshStore& meshes,
                                            const TextureStore& textures) const;

private:
    ScenePass(SDL_GPUDevice* device, GpuGraphicsPipelinePointer pipeline, GpuTexturePointer depth,
              GpuSamplerPointer sampler, GpuBufferPointer palette,
              GpuTransferBufferPointer paletteUpload) noexcept;

    SDL_GPUDevice* m_device = nullptr; // Not owned: the device outlives the pass.
    GpuGraphicsPipelinePointer m_pipeline;
    GpuTexturePointer m_depth;
    GpuSamplerPointer m_sampler;
    GpuBufferPointer m_palette;
    GpuTransferBufferPointer m_paletteUpload;
};

} // namespace nexum::render
