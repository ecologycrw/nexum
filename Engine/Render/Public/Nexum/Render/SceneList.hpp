#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// One bone of the palette of a scene: the three rows of a 3 × 4 matrix that takes a point of the space of the
// bone to the world, row 0, then 1, then 2, four values each, 48 bytes. The fourth row of the matrix is
// always (0, 0, 0, 1). It is the layout of the palette of Engine/Animation, which the vertex stage of the
// models reads.
struct PaletteBone {
    std::array<float, 12> rows{};

    friend bool operator==(const PaletteBone&, const PaletteBone&) = default;
};

static_assert(sizeof(PaletteBone) == 48);

// The light of a scene, fixed in the world: turning the camera does not change it. For the normal N of a
// vertex, after its bone has turned it, the factor of the direction is max(scale × (N · direction) + offset,
// minimum), with no limit above; neither N nor the direction is normalized. The game gives the numbers, and
// the engine only follows the formula. With the defaults, the factor is 1.
struct SceneLight {
    core::Vec3 direction{0.0F, 0.0F, 0.0F};
    float scale = 0.0F;
    float offset = 1.0F;
    float minimum = 0.0F;

    friend bool operator==(const SceneLight&, const SceneLight&) = default;
};

// The light of one mesh. The color of each vertex is the color of the light, cut to [0, 1] in each channel,
// then times the factor of the direction of the scene when it applies, and cut to [0, 1] again. Its alpha is
// `alpha`. A pixel is its texel times the color of the vertex, in the alpha too. With the defaults, a pixel
// is its texel.
struct MeshLight {
    core::Vec3 color{1.0F, 1.0F, 1.0F};
    float alpha = 1.0F;
    bool usesDirection = false;

    friend bool operator==(const MeshLight&, const MeshLight&) = default;
};

// How the pixels of a mesh join the color already on the target.
enum class Blending : std::uint8_t {
    // The pixel takes the place of the color there.
    None,
    // Mixed by the alpha of the pixel: pixel × alpha + target × (1 − alpha).
    Alpha,
    // Added to the color there, each channel up to 1.
    Add,
};

// How a mesh is drawn, in the words of the engine: the game turns its own marks into it. Every mesh tests the
// depth: a pixel stays only where it is as near to the camera as what is already there, or nearer. A mesh
// that blends changes only the color of the target, never its alpha. With the defaults, a mesh is opaque: its
// pixels take the place of the color, only the front of each triangle is drawn, and its depth is written.
struct MeshMaterial {
    Blending blending = Blending::None;
    // Both sides of each triangle. Without it, only the front, where the corners 0, 1 and 2 turn
    // counterclockwise on the screen.
    bool twoSided = false;
    // Whether the pixels that stay write their depth, which hides what comes later behind them.
    bool writesDepth = true;
    // A pixel whose alpha, the texel's times the vertex's, is at most this disappears: it changes neither the
    // color nor the depth. Below 0, no pixel does.
    float cut = -1.0F;

    friend bool operator==(const MeshMaterial&, const MeshMaterial&) = default;
};

// One mesh to draw, with its texture. Each vertex takes its bones from the palette of the list, from
// `firstBone` on: the bone b of a vertex is the bone firstBone + b of the list.
struct MeshDraw {
    MeshHandle mesh;
    TextureHandle texture;
    std::uint32_t firstBone = 0;
    MeshLight light;
    MeshMaterial material;
};

// How far the textures that move (MovingTextures) are, in one frame, from the places that the vertices give.
// At a corner in the column c of the light grid, the place in the image moves by `drift` along U and by
// waveHeight × sin(wavePhase + wavePhasePerColumn × c) along V, with the angle in whole turns, and what the
// corners have spreads over each triangle. Only the places in the images move, never the ground.
//
// The game works the four numbers out from its time. They are finite, and small: a phase or a drift that
// only grows loses its last digits in a float, and the movement goes in jerks, so the game keeps only the
// part of the last turn and of the last image. With the defaults, nothing moves.
struct GroundMovement {
    // In whole images. An image that goes to larger U is seen going to the side of smaller U.
    float drift = 0.0F;
    // How far the wave takes a corner to each side, at most, in whole images.
    float waveHeight = 0.0F;
    // Where the column 0 is in the wave, and how much farther in it each column is than the one before it, in
    // whole turns.
    float wavePhase = 0.0F;
    float wavePhasePerColumn = 0.0F;

    friend bool operator==(const GroundMovement&, const GroundMovement&) = default;
};

// What every part of the ground of a scene shares: the stack of its textures, the light of its corners and
// how far the textures that move are. A pixel is the texture at the base mixed with the one on top, by how
// much of the top is seen there, times the light; the light and that part are those of the corners, spread
// over each triangle. The nearest texel is taken, and the light of the scene (SceneLight) does not reach the
// ground. The front of a cell is drawn, opaque: it tests and writes its depth as a mesh with the default
// material does.
struct GroundDraw {
    GroundTexturesHandle textures;
    GroundLightHandle light;
    GroundMovement movement{};

    friend bool operator==(const GroundDraw&, const GroundDraw&) = default;
};

// What one frame draws in 3D: the whole target filled with the clear color, then the parts of the ground, and
// then the meshes in the order of DrawingOrder, seen by the camera, placed by the bones of the palette, lit
// by the light of the scene and drawn as their materials say. The ground and the meshes share the depth. The
// list holds a fixed number of parts, meshes and bones: creating it asks for memory once, and filling it
// again each frame never does (INV-13). The drawing only reads it (INV-04).
class SceneList {
public:
    static constexpr std::size_t kMaxDraws = 256;
    // The bones of every model of the frame; a model of the cache has at most 1,024.
    static constexpr std::size_t kMaxBones = 4096;
    // The parts of the ground that one frame draws.
    static constexpr std::size_t kMaxGroundParts = 1024;

    // Room for the place of every mesh of a list.
    using DrawOrder = std::array<std::uint16_t, kMaxDraws>;
    static_assert(kMaxDraws - 1 <= std::numeric_limits<std::uint16_t>::max());

    explicit SceneList(core::Rgba8 clearColor = core::Rgba8{.r = 0, .g = 0, .b = 0, .a = 255})
        : m_clearColor(clearColor), m_bones(kMaxBones) {}

    [[nodiscard]] core::Rgba8 ClearColor() const noexcept { return m_clearColor; }

    // The camera: the view and then the projection, in one matrix that takes a point of the world to the clip
    // space of the GPU (core::LookAt, core::Orthographic and core::Perspective). The identity until it is
    // set.
    [[nodiscard]] const core::Mat4& ViewProjection() const noexcept { return m_viewProjection; }
    void SetViewProjection(const core::Mat4& viewProjection) noexcept { m_viewProjection = viewProjection; }

    // The light of the scene. The defaults until it is set.
    [[nodiscard]] const SceneLight& Light() const noexcept { return m_light; }
    void SetLight(const SceneLight& light) noexcept { m_light = light; }

    // What the parts of the ground share. The textures and the light refer to nothing until they are set, and
    // only a list with parts of a ground needs them.
    [[nodiscard]] const GroundDraw& Ground() const noexcept { return m_ground; }
    void SetGround(const GroundDraw& ground) noexcept { m_ground = ground; }

    // Adds a part of the ground after the others. Returns an error, and changes nothing, when they do not
    // fit.
    [[nodiscard]] core::Result<void> AddGroundPart(GroundMeshHandle part);

    // The parts of the ground, drawn in the order they were added.
    [[nodiscard]] std::span<const GroundMeshHandle> GroundParts() const noexcept {
        return std::span(m_groundParts).first(m_groundPartCount);
    }

    // Adds bones after the others and returns the place of the first of them, for MeshDraw::firstBone.
    // Returns an error, and changes nothing, when they do not fit.
    [[nodiscard]] core::Result<std::uint32_t> AddBones(std::span<const PaletteBone> bones);

    [[nodiscard]] std::span<const PaletteBone> Bones() const noexcept {
        return std::span(m_bones).first(m_boneCount);
    }

    // Adds a mesh after the others. Returns an error, and changes nothing, when the list is full.
    [[nodiscard]] core::Result<void> Add(MeshDraw draw);

    [[nodiscard]] std::span<const MeshDraw> Draws() const noexcept {
        return std::span(m_draws).first(m_count);
    }

    // Writes the places of the meshes of Draws() in the order they go to the GPU, and returns them: first the
    // meshes that do not blend, grouped by how they are drawn (the sides and the depth) and by texture, each
    // group in the order the meshes were added; then the meshes that blend, in the order they were added,
    // never swapped (passes 3 and 6 of IV.9.1 of the reference spec). Asks for no memory.
    [[nodiscard]] std::span<const std::uint16_t> DrawingOrder(DrawOrder& order) const noexcept;

    // Empties the ground, the meshes and the bones for a new frame. The camera and the light stay.
    void Reset(core::Rgba8 clearColor) noexcept {
        m_clearColor = clearColor;
        m_ground = GroundDraw{};
        m_groundPartCount = 0;
        m_count = 0;
        m_boneCount = 0;
    }

private:
    core::Rgba8 m_clearColor;
    core::Mat4 m_viewProjection{1.0F};
    SceneLight m_light;
    GroundDraw m_ground;
    std::array<GroundMeshHandle, kMaxGroundParts> m_groundParts{};
    std::size_t m_groundPartCount = 0;
    std::array<MeshDraw, kMaxDraws> m_draws{};
    std::size_t m_count = 0;
    // kMaxBones bones from the start, so that filling them never asks for memory.
    std::vector<PaletteBone> m_bones;
    std::size_t m_boneCount = 0;
};

} // namespace nexum::render
