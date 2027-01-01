#pragma once

#include <optional>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "GroundPass.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "PipelineCache.hpp"
#include "SceneStores.hpp"

namespace nexum::render {

// Checks a scene before any GPU work starts: the stores belong to the device of the target, every mesh and
// every texture of the list is in its store, every material has a blending the engine knows, no mesh reaches
// beyond the bones of the list, and the ground can be drawn (CheckGround).
[[nodiscard]] core::Result<void> CheckScene(SDL_GPUDevice* device, const SceneList& list,
                                            const SceneStores& stores);

// What a target needs to draw scenes into a color texture of one format and size: the pipelines of the models
// (PipelineCache), that of the ground (GroundPass), made by the first scene with one, the depth of each
// pixel, the sampler of the textures and the palette of bones, with room for every bone of a list
// (SceneList::kMaxBones). Creating it, making a pipeline that the scenes did not use before, and fitting the
// depth to a new size ask for memory; recording a scene does not (INV-13). It must be destroyed before its
// device.
class ScenePass {
public:
    [[nodiscard]] static core::Result<ScenePass> Create(SDL_GPUDevice* device,
                                                        SDL_GPUTextureFormat colorFormat, TextureSize size);

    // Makes the pipelines that the ground and the meshes of the list need and the pass does not have yet.
    // CheckScene must have accepted the list.
    [[nodiscard]] core::Result<void> Prepare(const SceneList& list);

    // Gives the pass the size of the target it will draw into next, as the image of a window, whose size
    // follows the window: a size other than the one of the pass makes a new depth texture of that size, and
    // the same size changes nothing. A frame already sent keeps the old texture until the GPU is done with
    // it. On failure, the pass keeps its size.
    [[nodiscard]] core::Result<void> FitDepth(TextureSize size);

    // The size of the depth, and of the targets the pass draws into.
    [[nodiscard]] TextureSize Size() const noexcept { return m_depth.size; }

    // Records the copy of the bones of the list to the palette, and then a render pass that fills `target`
    // with the clear color of the list and draws its ground, and then its meshes in the order of
    // SceneList::DrawingOrder. `target` has the format and the size of the pass. CheckScene must have
    // accepted the list and the stores, and Prepare must have made its pipelines. Gives what the pass asked
    // of the GPU, the ground and the scene of the frame, counted only in the development build
    // (kFrameStatsEnabled).
    [[nodiscard]] core::Result<FrameStats> Record(SDL_GPUCommandBuffer* commands, SDL_GPUTexture* target,
                                                  const SceneList& list, const SceneStores& stores) const;

private:
    // The depth of each pixel, in a texture of the size of the targets.
    struct Depth {
        SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
        TextureSize size;
        GpuTexturePointer texture;
    };

    // The palette of the GPU, and the buffer that takes the bones of each scene to it.
    struct Palette {
        GpuBufferPointer bones;
        GpuTransferBufferPointer upload;
    };

    ScenePass(SDL_GPUDevice* device, SDL_GPUTextureFormat colorFormat, PipelineCache pipelines, Depth depth,
              GpuSamplerPointer sampler, Palette palette) noexcept;

    // Draws the ground of the list, and then its meshes, in a render pass already started, and counts them.
    [[nodiscard]] core::Result<FrameStats> RecordParts(SDL_GPURenderPass* pass,
                                                       SDL_GPUCommandBuffer* commands, const SceneList& list,
                                                       const SceneStores& stores) const;

    // Draws the meshes of the list in their order, in a render pass already started, and counts them.
    [[nodiscard]] core::Result<PassStats> RecordDraws(SDL_GPURenderPass* pass, SDL_GPUCommandBuffer* commands,
                                                      const SceneList& list, const SceneStores& stores) const;

    SDL_GPUDevice* m_device = nullptr; // Not owned: the device outlives the pass.
    SDL_GPUTextureFormat m_colorFormat = SDL_GPU_TEXTUREFORMAT_INVALID;
    PipelineCache m_pipelines;
    // Made by the first scene with a ground.
    std::optional<GroundPass> m_ground;
    Depth m_depth;
    GpuSamplerPointer m_sampler;
    Palette m_palette;
};

} // namespace nexum::render
