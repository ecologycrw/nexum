#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// One corner of a triangle of the overlay: 20 bytes, with no gap. The position is in pixels of the target,
// x to the right and y down, from its top-left corner; the texture coordinate is (0, 0) at the top-left
// corner of the texture and (1, 1) at the bottom-right one. A pixel of the triangle is its texel times the
// color, in the alpha too. It is the layout of the vertex of ImGui (ADR 0049), so a bridge copies it without
// converting.
struct OverlayVertex {
    core::Vec2 position;
    core::Vec2 uv;
    core::Rgba8 color;

    friend bool operator==(const OverlayVertex&, const OverlayVertex&) = default;
};

static_assert(sizeof(OverlayVertex) == 20);
static_assert(offsetof(OverlayVertex, position) == 0);
static_assert(offsetof(OverlayVertex, uv) == 8);
static_assert(offsetof(OverlayVertex, color) == 16);

// The indices of the overlay have 16 bits; the vertex offset of each command lets a list pass 65,536
// vertices.
using OverlayIndex = std::uint16_t;

// A rectangle of the target, in pixels: the column and the row of its top-left corner, its width and its
// height. The part outside the target is cut off.
struct ClipRect {
    std::int32_t x = 0;
    std::int32_t y = 0;
    std::int32_t width = 0;
    std::int32_t height = 0;

    friend bool operator==(const ClipRect&, const ClipRect&) = default;
};

// One drawing of the overlay: the triangles of `indexCount` indices of the list from `firstIndex` on, three
// for each triangle, with the texture, and only inside the clip rectangle. An index i of the command stands
// for the vertex vertexOffset + i of the list.
struct OverlayCommand {
    TextureHandle texture;
    ClipRect clip;
    std::uint32_t firstIndex = 0;
    std::uint32_t indexCount = 0;
    std::uint32_t vertexOffset = 0;

    friend bool operator==(const OverlayCommand&, const OverlayCommand&) = default;
};

// What one frame draws in 2D over the scene, such as the windows of the authoring tools or the interface of a
// game: triangles with a texture and a color, mixed by their alpha with what the target has, each command in
// its order and only inside its clip rectangle. The list holds a fixed number of vertices, indices and
// commands: creating it asks for memory once, and filling it again each frame never does (INV-13). Whatever
// the list holds, it can be drawn: what is added is checked first, except the textures, which only the
// target that draws the list knows. The drawing only reads it (INV-04).
class OverlayList {
public:
    static constexpr std::size_t kMaxVertices = 131'072;
    static constexpr std::size_t kMaxIndices = 262'144;
    static constexpr std::size_t kMaxCommands = 2'048;

    OverlayList() : m_vertices(kMaxVertices), m_indices(kMaxIndices), m_commands(kMaxCommands) {}

    // Adds vertices after the others and returns the place of the first of them, for a vertex offset.
    // Returns an error, and changes nothing, when they do not fit.
    [[nodiscard]] core::Result<std::uint32_t> AddVertices(std::span<const OverlayVertex> vertices);

    // Adds indices after the others and returns the place of the first of them, for a first index. Returns
    // an error, and changes nothing, when they do not fit.
    [[nodiscard]] core::Result<std::uint32_t> AddIndices(std::span<const OverlayIndex> indices);

    // Adds a command after the others, once its indices and the vertices they reach are in the list. Returns
    // an error, and changes nothing, when the list is full, when the clip rectangle has a negative width or
    // height, when the indices of the command go beyond those of the list, and when one of them, with the
    // offset, stands for a vertex beyond those of the list.
    [[nodiscard]] core::Result<void> AddCommand(const OverlayCommand& command);

    [[nodiscard]] std::span<const OverlayVertex> Vertices() const noexcept {
        return std::span(m_vertices).first(m_vertexCount);
    }

    [[nodiscard]] std::span<const OverlayIndex> Indices() const noexcept {
        return std::span(m_indices).first(m_indexCount);
    }

    [[nodiscard]] std::span<const OverlayCommand> Commands() const noexcept {
        return std::span(m_commands).first(m_commandCount);
    }

    // Empties the list for a new frame.
    void Reset() noexcept {
        m_vertexCount = 0;
        m_indexCount = 0;
        m_commandCount = 0;
    }

private:
    // Each one at its capacity from the start, so that filling them never asks for memory.
    std::vector<OverlayVertex> m_vertices;
    std::vector<OverlayIndex> m_indices;
    std::vector<OverlayCommand> m_commands;
    std::size_t m_vertexCount = 0;
    std::size_t m_indexCount = 0;
    std::size_t m_commandCount = 0;
};

} // namespace nexum::render
