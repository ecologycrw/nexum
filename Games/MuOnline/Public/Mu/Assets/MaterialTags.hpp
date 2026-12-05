#pragma once

// The marks of a material of a MU model: what the name of its texture asks of the drawing. The importer
// reads them from the name once and keeps them in the cache, where the engine stores them as 32 bits without
// knowing what they mean (injected meanings). The slices that draw the models decide where each mark
// applies, with the tables of the knowledge center (its spec of the textures, "Texture Script" and "Achar o
// arquivo").
//
// One bit per mark. The values are the Nexum's own (the plan of slice 3, "As marcas do MU"); the bits not
// listed here stay 0.

#include <cstdint>

namespace mu::assets {

// R in the name, and the exact name mu_rgb_lights.jpg: the mesh may glow.
inline constexpr std::uint32_t kMaterialMayGlow = 1U << 0U;
// H: some drawings leave the mesh out.
inline constexpr std::uint32_t kMaterialHiddenInSomeDrawings = 1U << 1U;
// N: no reflections on the mesh.
inline constexpr std::uint32_t kMaterialNoReflections = 1U << 2U;
// S: the texture may move.
inline constexpr std::uint32_t kMaterialMovingTexture = 1U << 3U;
// DC: a second copy of the mesh is drawn in black, without the texture.
inline constexpr std::uint32_t kMaterialBlackCopy = 1U << 4U;
// DT: a second copy of the mesh is drawn with the texture.
inline constexpr std::uint32_t kMaterialTexturedCopy = 1U << 5U;
// The prefix hid, in lower case: the mesh has no texture and stays hidden.
inline constexpr std::uint32_t kMaterialHiddenMesh = 1U << 6U;

} // namespace mu::assets
