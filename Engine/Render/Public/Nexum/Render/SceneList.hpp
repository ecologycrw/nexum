#pragma once

#include <array>
#include <cstddef>
#include <span>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// One mesh to draw, with its texture.
struct MeshDraw {
    MeshHandle mesh;
    TextureHandle texture;
};

// What one frame draws in 3D, in order: the whole target filled with the clear color, then the meshes, seen
// by the camera. A pixel of a mesh stays only where it is as near to the camera as what is already there, or
// nearer. The list holds a fixed number of meshes and never asks for memory, so a frame can build one every
// time (INV-13). The drawing only reads it (INV-04).
class SceneList {
public:
    static constexpr std::size_t kMaxDraws = 256;

    explicit SceneList(core::Rgba8 clearColor = core::Rgba8{.r = 0, .g = 0, .b = 0, .a = 255}) noexcept
        : m_clearColor(clearColor) {}

    [[nodiscard]] core::Rgba8 ClearColor() const noexcept { return m_clearColor; }

    // The camera: the view and then the projection, in one matrix that takes a point of the world to the clip
    // space of the GPU (core::LookAt, core::Orthographic and core::Perspective). The identity until it is
    // set.
    [[nodiscard]] const core::Mat4& ViewProjection() const noexcept { return m_viewProjection; }
    void SetViewProjection(const core::Mat4& viewProjection) noexcept { m_viewProjection = viewProjection; }

    // Adds a mesh after the others. Returns an error, and changes nothing, when the list is full.
    [[nodiscard]] core::Result<void> Add(MeshDraw draw);

    [[nodiscard]] std::span<const MeshDraw> Draws() const noexcept {
        return std::span(m_draws).first(m_count);
    }

    // Empties the list for a new frame. The camera stays.
    void Reset(core::Rgba8 clearColor) noexcept {
        m_clearColor = clearColor;
        m_count = 0;
    }

private:
    core::Rgba8 m_clearColor;
    core::Mat4 m_viewProjection{1.0F};
    std::array<MeshDraw, kMaxDraws> m_draws{};
    std::size_t m_count = 0;
};

} // namespace nexum::render
