#pragma once

#include <SDL3/SDL.h>

namespace nexum::render {

// The device of a store of this module (MeshStore, TextureStore or GroundStore), which its public header
// hides (INV-10). The access of each store, such as MeshStoreAccess, has it from here.
template <typename Store>
struct StoreDevice {
    [[nodiscard]] static SDL_GPUDevice* Device(const Store& store) noexcept { return store.m_state->device; }
};

} // namespace nexum::render
