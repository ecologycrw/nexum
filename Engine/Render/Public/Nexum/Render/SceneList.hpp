#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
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

// One mesh to draw, with its texture. Each vertex takes its bones from the palette of the list, from
// `firstBone` on: the bone b of a vertex is the bone firstBone + b of the list.
struct MeshDraw {
    MeshHandle mesh;
    TextureHandle texture;
    std::uint32_t firstBone = 0;
    MeshLight light;
};

// What one frame draws in 3D, in order: the whole target filled with the clear color, then the meshes, seen
// by the camera, placed by the bones of the palette and lit by the light of the scene. A pixel of a mesh
// stays only where it is as near to the camera as what is already there, or nearer. The list holds a fixed
// number of meshes and bones: creating it asks for memory once, and filling it again each frame never does
// (INV-13). The drawing only reads it (INV-04).
class SceneList {
public:
    static constexpr std::size_t kMaxDraws = 256;
    // The bones of every model of the frame; a model of the cache has at most 1,024.
    static constexpr std::size_t kMaxBones = 4096;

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

    // Empties the meshes and the bones for a new frame. The camera and the light stay.
    void Reset(core::Rgba8 clearColor) noexcept {
        m_clearColor = clearColor;
        m_count = 0;
        m_boneCount = 0;
    }

private:
    core::Rgba8 m_clearColor;
    core::Mat4 m_viewProjection{1.0F};
    SceneLight m_light;
    std::array<MeshDraw, kMaxDraws> m_draws{};
    std::size_t m_count = 0;
    // kMaxBones bones from the start, so that filling them never asks for memory.
    std::vector<PaletteBone> m_bones;
    std::size_t m_boneCount = 0;
};

} // namespace nexum::render
