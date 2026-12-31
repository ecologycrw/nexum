#pragma once

#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// The stores that the handles of a scene come from. The overlay over it takes its textures from `textures`
// too.
struct SceneStores {
    const MeshStore& meshes;
    const TextureStore& textures;
    // Null when who draws gave none: a list with a ground is then refused.
    const GroundStore* grounds = nullptr;
};

} // namespace nexum::render
