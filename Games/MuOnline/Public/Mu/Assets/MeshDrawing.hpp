#pragma once

// How the meshes of a MU model are drawn in the Classic look: the state that each mesh takes, from the marks
// of its material (MaterialTags.hpp), the alpha channel of its texture and the data of its figure, and the
// light of the models, of the monsters and of the characters. The engine gets only a neutral material and the
// numbers of the light, without knowing they are MU's (INV-03).
//
// The rules come from the knowledge center, base c405ae907: its spec of the light and materials of the models
// (luz-e-materiais-dos-modelos.md, sections 1 to 7, and 8.5 for the hair), its spec of the textures ("Texture
// Script" and "Achar o arquivo"), its spec of the JSON files of the models ("Monstros por número", the fields
// of the hidden mesh, of the glow mesh and of the look level) and its spec of the animations (section 9, the
// pulse of the hair). The data of the figures come from Mu/Characters/CharactersData.hpp, and this area only
// takes the numbers. The glow and the strength that the data of the items and of the objects of the maps
// decide (section 8 of the spec of the light) stay out (TD-0058 and TD-0059).

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace mu::assets {

// The light of the models, fixed in the world (sections 1 and 2): L = (1.3, 0, 2), pointing to the light,
// with Z up and not normalized, and the factor of the direction max(0.8 × (N · L) + 0.4, 0.2), with no limit
// above.
inline constexpr nexum::render::SceneLight kModelLight{
    .direction = nexum::core::Vec3{1.3F, 0.0F, 2.0F}, .scale = 0.8F, .offset = 0.4F, .minimum = 0.2F};

// The light of the floor in the viewer, which has no map, the same in the three colors: a middle floor, as
// the knowledge center recommends for the viewer of the M1 (its section "Para uma engine moderna"). In the
// game, it is the light grid of the map under the object (section 3, TD-0050).
inline constexpr float kViewerFloorLight = 0.5F;

// The light of its own that a look level gives a monster, which the light of the floor under it adds to
// (section 3).
struct LookLevelLight {
    std::uint8_t level = 0;
    nexum::core::Vec3 light{0.0F, 0.0F, 0.0F};
};

// The look levels that the monsters of the M1 use, with their lights, the same in the three colors (section
// 3): 0, a little lighter than the floor; 1, much darker, the "Elite" monsters; and 3, very light, the Ice
// Queen. The data file refuses any other level (Mu/Characters/CharactersData.hpp).
inline constexpr std::array<LookLevelLight, 3> kLookLevelLights{{
    {.level = 0, .light = nexum::core::Vec3{0.2F, 0.2F, 0.2F}},
    {.level = 1, .light = nexum::core::Vec3{-0.4F, -0.4F, -0.4F}},
    {.level = 3, .light = nexum::core::Vec3{1.5F, 1.5F, 1.5F}},
}};

// The light of the body of a loose model in the viewer, which has no data, the same in the three colors: a
// monster of level 0 on the floor of the viewer, 0.5 + 0.2 = 0.7 (TD-0050).
inline constexpr float kViewerBodyLight = kViewerFloorLight + kLookLevelLights[0].light.x;

// The light of the body of the own player, whatever the floor: (1, 1, 1), so the player is never dark
// (section 3). The viewer lights a character as the own player.
inline constexpr nexum::core::Vec3 kOwnPlayerLight{1.0F, 1.0F, 1.0F};

// The light of its own of a look level, or none for a level without a known light.
[[nodiscard]] std::optional<nexum::core::Vec3> LightOfLookLevel(std::uint8_t level) noexcept;

// Below this alpha of the object, every mesh that does not glow cuts and blends, even without an alpha
// channel (section 7).
inline constexpr float kOpaqueObjectAlpha = 0.99F;

// A pixel of a mesh that cuts stays only when the alpha of its texel times the alpha of its vertex is greater
// than this (section 5): the byte 63 goes, and 64 stays.
inline constexpr float kCutAlpha = 0.25F;

// The light and the alpha of one model as it is drawn: what comes from the map, from the object and from its
// data. The defaults are those of a loose model in the viewer, provisional until the map arrives (TD-0050).
struct ModelLighting {
    // The light of the body in each color, before any cut: the light of the floor under the object plus its
    // own, or the light of the own player.
    nexum::core::Vec3 body{kViewerBodyLight, kViewerBodyLight, kViewerBodyLight};
    // The strength of the glow (BlendMeshLight), which multiplies the light of the body in the glowing
    // meshes: 1 in the common drawing, the one of the data in a monster, and the pulse of the hair in a
    // character whose hair pulses.
    float glowStrength = 1.0F;
    // The alpha of the object: 1 when it is not fading.
    float alpha = 1.0F;
    // Whether the light of the object is on. Off, the factor of the direction is left out, and the color is
    // flat.
    bool lightOn = true;
};

// The lighting of a monster in the viewer: the light of the body is the floor of the viewer plus the light of
// its look level (section 3), and the strength of the glow is the one of its data (section 6.1), with the
// alpha of a whole object and the light of the object on. None for a look level without a known light.
[[nodiscard]] std::optional<ModelLighting> ViewerMonsterLighting(std::uint8_t lookLevel,
                                                                 float glowStrength) noexcept;

// The strength of the glow of the hair of a class whose hair pulses (the spec of the animations, section 9,
// and the spec of the light, section 8.5): 0.7 + 0.1 × sin(0.001 × t), with t in milliseconds counted by the
// ticks, 40 each, plus the part α of the frame between two ticks (Nexum/Time/TickClock.hpp). The same ticks
// and α give the same strength, so the drawing only reads (INV-04). The pulse follows the ticks, not the
// cursor of an animation: in the viewer, a pause holds the animation, and the hair goes on pulsing.
[[nodiscard]] float HairGlowStrength(std::uint64_t ticks, float alpha) noexcept;

// The lighting of a character in the viewer, lit as the own player (section 3): the light (1, 1, 1), the
// alpha of a whole object, the light of the object on, and the strength of the glow 1, or the pulse of the
// hair (HairGlowStrength) in a class whose hair pulses.
[[nodiscard]] ModelLighting ViewerCharacterLighting(bool hairPulses, std::uint64_t ticks,
                                                    float alpha) noexcept;

// The state of a mesh: the three of the knowledge center (section 5), and out of the drawing.
enum class MeshState : std::uint8_t {
    // Not drawn with the body: the prefix hid, whose mesh has no texture, the letter H, or the hidden mesh of
    // the data.
    LeftOut,
    // Without an alpha channel: no blending and no cut, only the front of each triangle, writing the depth.
    Opaque,
    // With an alpha channel, or with the object fading: the pixel at most 0.25 goes, the rest is mixed by its
    // alpha, both sides, writing the depth even in the half-transparent edges.
    CutAndBlend,
    // The letter R, the name mu_rgb_lights.jpg, or the glow mesh of the data: added to the image, both sides,
    // without writing the depth.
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

// A mesh of a model, as its state is decided.
struct MeshOfModel {
    // The place of the mesh in the model.
    std::size_t index = 0;
    // The index of its texture in the model, which the importer keeps as the material of the mesh. In the
    // real models, it is the index of the mesh itself (section 6).
    std::uint16_t texture = 0;
    // The marks of its material (MaterialTags.hpp).
    std::uint32_t tags = 0;
    // What the file of its texture says.
    MeshTexture file;
};

// What the data of a figure decide of the drawing of its meshes (the spec of the JSON files of the models,
// "Monstros por número"): nothing in a loose model, or a figure without these data.
struct MeshesOfData {
    // The mesh left out of the drawing, by its place in the model.
    std::optional<std::uint16_t> hidden;
    // The meshes that glow: those whose texture has this index in the model (section 6).
    std::optional<std::uint16_t> glow;
};

// The state of a mesh, in the order of the knowledge center (sections 5, 6 and 8.2): out of the drawing first
// (the marks hid and H, or the hidden mesh of the data), then the glow (the mark R, or the glow mesh of the
// data), then cut and blend with an alpha channel or an object below 0.99, and opaque otherwise. The marks N
// and S change nothing here, and neither do DC and DT (AsksForSecondCopy).
[[nodiscard]] MeshState StateOfMesh(const MeshOfModel& mesh, float objectAlpha,
                                    const MeshesOfData& data) noexcept;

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
