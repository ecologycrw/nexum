#pragma once

// How the meshes of a MU model are drawn in the Classic look: the state that each mesh takes, from the marks
// of its material (MaterialTags.hpp) and the alpha channel of its texture, and the light of the models. The
// engine gets only a neutral material and the numbers of the light, without knowing they are MU's (INV-03).
//
// The rules come from the knowledge center, base c405ae907: its spec of the light and materials of the models
// (luz-e-materiais-dos-modelos.md, sections 1 to 7) and its spec of the textures ("Texture Script" and "Achar
// o arquivo"). This is the common drawing only: the glow and the strength that the data of each item, monster
// and object decide (section 8 of the spec of the light) stay out (TD-0051, TD-0058 and TD-0059).

#include <cstdint>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace mu::assets {

// The light of the models, fixed in the world (sections 1 and 2): L = (1.3, 0, 2), pointing to the light,
// with Z up and not normalized, and the factor of the direction max(0.8 × (N · L) + 0.4, 0.2), with no limit
// above.
inline constexpr nexum::render::SceneLight kModelLight{
    .direction = nexum::core::Vec3{1.3F, 0.0F, 2.0F}, .scale = 0.8F, .offset = 0.4F, .minimum = 0.2F};

// The light of the body in the viewer, the same in the three colors: a monster of level 0 (its own light 0.2)
// on a floor of light 0.5, as the knowledge center recommends for a viewer without a map (section 3). In the
// game, it comes from the map and from the object (TD-0050).
inline constexpr float kViewerBodyLight = 0.7F;

// Below this alpha of the object, every mesh that does not glow cuts and blends, even without an alpha
// channel (section 7).
inline constexpr float kOpaqueObjectAlpha = 0.99F;

// A pixel of a mesh that cuts stays only when the alpha of its texel times the alpha of its vertex is greater
// than this (section 5): the byte 63 goes, and 64 stays.
inline constexpr float kCutAlpha = 0.25F;

// The light and the alpha of one model as it is drawn: what comes from the map, from the object and from its
// data. The defaults are the viewer's, provisional until the map and the monsters arrive (TD-0050).
struct ModelLighting {
    // The light of the body in each color, before any cut: the light of the floor under the object plus its
    // own.
    nexum::core::Vec3 body{kViewerBodyLight, kViewerBodyLight, kViewerBodyLight};
    // The strength of the glow (BlendMeshLight), which multiplies the light of the body in the glowing
    // meshes: 1 in the common drawing.
    float glowStrength = 1.0F;
    // The alpha of the object: 1 when it is not fading.
    float alpha = 1.0F;
    // Whether the light of the object is on. Off, the factor of the direction is left out, and the color is
    // flat.
    bool lightOn = true;
};

// The state of a mesh: the three of the knowledge center (section 5), and out of the drawing.
enum class MeshState : std::uint8_t {
    // Not drawn with the body: the prefix hid, whose mesh has no texture, or the letter H.
    LeftOut,
    // Without an alpha channel: no blending and no cut, only the front of each triangle, writing the depth.
    Opaque,
    // With an alpha channel, or with the object fading: the pixel at most 0.25 goes, the rest is mixed by its
    // alpha, both sides, writing the depth even in the half-transparent edges.
    CutAndBlend,
    // The letter R, or the name mu_rgb_lights.jpg: added to the image, both sides, without writing the depth.
    Glow,
};

// What the file of the texture of a mesh says, as the cache gives it.
struct MeshTexture {
    // An alpha channel, as the textures of the original with transparency have: it decides between opaque
    // and cut and blend. False for the checkerboard of a missing texture, which is opaque.
    bool hasAlpha = false;
    // Some alpha up to 63. It does not change the state (the correction of 2026-12-05 in the spec of the
    // textures): it serves the looks of the items, in a later milestone.
    bool hasHoles = false;
};

// The state of a mesh from the marks of its material, its texture and the alpha of the object: out of the
// drawing first (hid and H), then the glow, then cut and blend with an alpha channel or an object below 0.99,
// and opaque otherwise. The marks N and S change nothing here, and neither do DC and DT (AsksForSecondCopy).
[[nodiscard]] MeshState StateOfMesh(std::uint32_t tags, MeshTexture texture, float objectAlpha) noexcept;

// How a mesh is drawn, in the words of the engine.
struct MeshDrawing {
    nexum::render::MeshMaterial material;
    nexum::render::MeshLight light;
};

// The drawing of a mesh in a state other than LeftOut, lit as the model is (section 4). The color of the
// light is the light of the body, times the strength of the glow in the glowing meshes; the engine cuts it to
// [0, 1] before the factor of the direction, as the GPU of the original does. The factor applies only with
// the light of the object on, and never to the glow. The alpha of the vertex is the alpha of the object, and
// 1 in the glow.
[[nodiscard]] MeshDrawing DrawingOfMesh(MeshState state, const ModelLighting& lighting) noexcept;

// Whether the material asks for a second copy of the mesh (DC or DT). No drawing makes it yet, and these
// marks are in none of the real files: whoever draws the model warns in the log.
[[nodiscard]] bool AsksForSecondCopy(std::uint32_t tags) noexcept;

} // namespace mu::assets
