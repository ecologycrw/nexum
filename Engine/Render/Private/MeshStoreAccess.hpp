#pragma once

#include <cstdint>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/HandlePool.hpp"
#include "Nexum/Render/MeshStore.hpp"

namespace nexum::render {

struct Mesh {
    GpuBufferPointer vertices;
    GpuBufferPointer indices;
    std::uint32_t indexCount = 0;
    std::uint32_t boneCount = 0;
};

struct MeshStore::State {
    SDL_GPUDevice* device = nullptr; // Not owned: the device outlives the store.
    core::HandlePool<Mesh> meshes;

    State(SDL_GPUDevice* owner, std::uint32_t capacity) : device(owner), meshes(capacity) {}
};

// Gives the other parts of this module the SDL objects behind a store, which the public header hides
// (INV-10).
struct MeshStoreAccess {
    [[nodiscard]] static SDL_GPUDevice* Device(const MeshStore& store) noexcept {
        return store.m_state->device;
    }

    [[nodiscard]] static const Mesh* Find(const MeshStore& store, MeshHandle mesh) noexcept {
        return store.m_state->meshes.Find(mesh);
    }
};

} // namespace nexum::render
