#pragma once

// The ground of a map in parts to be drawn: the corners of its cells, with their textures and how these mix,
// and a box around each part, so that only the parts that a camera sees go to the GPU (ViewVolume.hpp). A
// game says what covers each cell and how much of a texture a cell takes. The kit does not know what a
// texture is of, nor why a cell has no ground (INV-03).

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"

namespace nexum::gridrpg {

// What covers a cell, by the numbers that the game gives its textures. The one that nobody filled in has no
// ground.
struct CellSurface {
    // A cell without ground is not drawn, and the rest does not count.
    bool hasGround = false;
    std::uint8_t baseTexture = 0;
    // The texture over the base, seen as much as each corner says (GroundCover::topAlphas).
    std::optional<std::uint8_t> topTexture{};
    // Whether each of the two moves with the time.
    bool baseMoves = false;
    bool topMoves = false;

    friend bool operator==(const CellSurface&, const CellSurface&) = default;
};

// What a game says of the ground of a whole map. It is only read while the parts are made.
struct GroundCover {
    // One for each cell, row by row from y = 0, as the heights.
    std::span<const CellSurface> surfaces;
    // How much of the texture on top is seen at each corner, the first one of its cell, in the same order: 0
    // is only the base, and 255 only the top.
    std::span<const std::uint8_t> topAlphas;
    // How much of the image of each texture a cell covers, to the right along x and down along y, in the
    // order of their numbers: with 0.25, the image starts again after 4 cells. All of them start at the first
    // corner of the map, so a texture goes on from one cell to the next.
    std::span<const core::Vec2> textureSteps;
};

// A corner of a cell, as it is drawn. Each cell has its own four, because its textures are of the whole cell.
struct GroundCorner {
    // In the world.
    core::Vec3 position;
    // Its place in the image of each texture. Both grow over the whole map, and the image repeats after 1.
    core::Vec2 baseUv;
    core::Vec2 topUv;
    // The corner of the grid, for the light of the map (LightGrid): a column and a row.
    std::uint16_t column = 0;
    std::uint16_t row = 0;
    // A cell without a texture on top repeats the base, with a topAlpha of 0.
    std::uint8_t baseTexture = 0;
    std::uint8_t topTexture = 0;
    std::uint8_t topAlpha = 0;
    bool baseMoves = false;
    bool topMoves = false;

    friend bool operator==(const GroundCorner&, const GroundCorner&) = default;
};

// How many columns and rows of cells a part has. The parts at the end of a map may have fewer.
inline constexpr std::int32_t kGroundPartSide = 16;

struct GroundPart {
    // The cell with the least x and the least y that the part may have, whether it has ground or not.
    GridCell firstCell{};
    // Around everything that is drawn of the part, and no larger.
    WorldBox box;
    // Four for each cell with ground, never empty. They go around the cell, against the clock seen from
    // above: (x, y), (x + 1, y), (x + 1, y + 1) and (x, y + 1). The two triangles of the cell are the corners
    // 0, 1 and 2 and the corners 0, 2 and 3, the ones of CellGround.
    std::vector<GroundCorner> corners;
};

// The parts of the ground of a map, by their first cell, row by row. The heights are the ones that are drawn
// (HeightGrid::GroundOf), with the special height at the corners that have it. What is not drawn is in no
// part: a cell without ground, and the last column and the last row of the map, which do not have their four
// corners. A part without anything to draw does not exist.
//
// Returns an error, with the reason, when there is not exactly one surface and one alpha for each cell of the
// heights, when a step is not a finite number, and when a cell that is drawn has a texture without a step
// (INV-12). It takes long, and keeps nothing between two calls: a worker can make the parts of a map.
[[nodiscard]] core::Result<std::vector<GroundPart>> MakeGroundParts(const HeightGrid& heights,
                                                                    const GroundCover& cover);

} // namespace nexum::gridrpg
