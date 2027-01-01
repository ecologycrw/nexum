#pragma once

#include <cstdint>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/HandlePool.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "StoreDevice.hpp"

namespace nexum::render {

struct GroundMesh {
    GpuBufferPointer vertices;
    GpuBufferPointer indices;
    std::uint32_t indexCount = 0;
    // How far the vertices reach: one more than the highest number of a texture, and the smallest light grid
    // that has all of their corners.
    std::uint32_t textureCount = 0;
    LightGridSize light;
};

struct GroundTextures {
    GpuTexturePointer gpu;
    std::uint32_t layers = 0;
};

struct GroundLight {
    GpuBufferPointer colors;
    // The buffer that takes each light to the GPU, with room for the whole grid.
    GpuTransferBufferPointer upload;
    LightGridSize size;
};

struct GroundStore::State {
    SDL_GPUDevice* device = nullptr; // Not owned: the device outlives the store.
    core::HandlePool<GroundMesh> meshes;
    core::HandlePool<GroundTextures> textures;
    core::HandlePool<GroundLight> lights;

    State(SDL_GPUDevice* owner, GroundCounts capacity)
        : device(owner), meshes(capacity.meshes), textures(capacity.textures), lights(capacity.lights) {}
};

// Gives the other parts of this module the SDL objects behind a store, which the public header hides
// (INV-10).
struct GroundStoreAccess : StoreDevice<GroundStore> {
    [[nodiscard]] static const GroundMesh* Find(const GroundStore& store, GroundMeshHandle mesh) noexcept {
        return store.m_state->meshes.Find(mesh);
    }

    [[nodiscard]] static const GroundTextures* Find(const GroundStore& store,
                                                    GroundTexturesHandle textures) noexcept {
        return store.m_state->textures.Find(textures);
    }

    [[nodiscard]] static const GroundLight* Find(const GroundStore& store, GroundLightHandle light) noexcept {
        return store.m_state->lights.Find(light);
    }
};

} // namespace nexum::render
