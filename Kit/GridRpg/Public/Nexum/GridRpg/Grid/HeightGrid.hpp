#pragma once

// The heights of the ground of a map: one for each cell, at its first corner, the one with the least x and
// the least y. The size of a cell, the heights outside the map and the cells with a height of their own come
// from the game, as data (HeightRules), so the kit has no number of any game (INV-03).
//
// The ground has two heights, on purpose:
// - the one of whoever stands on it (HeightAt), which mixes the four corners of the cell;
// - the one of the ground that is drawn (GroundOf), two flat triangles, which is also what a ray hits
//   (GroundRay.hpp).
// Inside a cell whose corners are not in one plane, the two are not the same.

#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace nexum::gridrpg {

// The far corners of the last column and of the last row, which the grid does not have: a height is kept only
// for the first corner of each cell.
enum class FarCorners : std::uint8_t {
    // The last corner of the grid again, so the ground is level up to the edge of the map.
    RepeatLast,
    // The first corner of the other side, as if the map went around.
    GoAround,
};

// The numbers of a game for the heights of its maps, all in the unit of the heights.
struct HeightRules {
    // The side of a cell.
    float cellSide = 0.0F;
    // The height of a point before the first column or the first row.
    float heightBefore = 0.0F;
    // The height of a point after the last column or the last row.
    float heightAfter = 0.0F;
    // A cell whose attribute has one of these bits has the special height instead of its own.
    std::uint8_t specialBits = 0;
    float specialHeight = 0.0F;
    FarCorners farCorners = FarCorners::RepeatLast;

    // Whether a grid can use the numbers: a side above 0, and only finite numbers. Rules that nobody filled
    // in are not complete.
    [[nodiscard]] constexpr bool AreComplete() const noexcept {
        constexpr float kLargest = std::numeric_limits<float>::max();
        const auto isFinite = [](float number) { return number >= -kLargest && number <= kLargest; };
        return cellSide > 0.0F && isFinite(cellSide) && isFinite(heightBefore) && isFinite(heightAfter) &&
               isFinite(specialHeight);
    }
};

// The ground of a cell as it is drawn: two flat triangles, which meet on the diagonal from the corner (x, y)
// to the corner (x + 1, y + 1). The first triangle has also the corner (x + 1, y), and the second one, the
// corner (x, y + 1).
struct CellGround {
    // The heights of the four corners: (x, y), (x + 1, y), (x, y + 1) and (x + 1, y + 1).
    float corner = 0.0F;
    float cornerAlongX = 0.0F;
    float cornerAlongY = 0.0F;
    float cornerAcross = 0.0F;

    // The height of the triangle at a point of the cell, given by how far it is from the corner (x, y) along
    // each side, from 0 to 1. On the diagonal, the two triangles have the same height.
    [[nodiscard]] constexpr double HeightAt(double alongX, double alongY) const noexcept {
        const double base = corner;
        const double across = cornerAcross;
        if (alongX >= alongY) {
            const double middle = cornerAlongX;
            return base + ((middle - base) * alongX) + ((across - middle) * alongY);
        }
        const double middle = cornerAlongY;
        return base + ((across - middle) * alongX) + ((middle - base) * alongY);
    }

    friend constexpr bool operator==(const CellGround&, const CellGround&) noexcept = default;
};

// The heights of a map, read by the rules of the game. No question asks for memory (INV-13).
class HeightGrid {
public:
    // A grid of the size of the attributes, with the heights that came from elsewhere, such as a file: one
    // for each cell, row by row, as in AttributeGrid. The special cells are the ones of these attributes.
    // Returns an error when there is not exactly one height for each cell, or when one is not a finite number
    // (INV-12). The rules have to be complete: they are constants of the game.
    [[nodiscard]] static core::Result<HeightGrid>
    FromHeights(const AttributeGrid& attributes, std::vector<float> heights, const HeightRules& rules);

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }
    [[nodiscard]] float CellSide() const noexcept { return m_rules.cellSide; }

    // The height of whoever stands on a point of the map. The cell of the point is the one with its whole
    // part, so a point on the edge between two cells is of the one after it.
    // - Before the first column or the first row, it is heightBefore, whatever the other side says. After the
    //   last ones, or at a place that is not a number, it is heightAfter.
    // - In a special cell, it is the special height, in the whole cell.
    // - In any other cell, it is the mix of the heights of its four corners, first along y and then along x.
    //   The own heights of the corners count, also when the cell of one of them is special.
    [[nodiscard]] float HeightAt(core::Vec2 point) const noexcept;

    // Whether the point is in a special cell, where whoever stands has the special height. Never outside the
    // map, whatever the height there.
    [[nodiscard]] bool IsSpecialAt(core::Vec2 point) const noexcept;

    // The height of a corner of the ground that is drawn, the first one of its cell: the special height when
    // the cell is special. Nothing for a corner that the grid does not have.
    [[nodiscard]] std::optional<float> CornerHeight(GridCell corner) const noexcept;

    // The height that came with the grid for a corner, also when its cell is special. The far corners of the
    // last column and of the last row have the one that the rules give them (FarCorners). Nothing for a
    // corner beyond those.
    [[nodiscard]] std::optional<float> OwnCornerHeight(GridCell corner) const noexcept;

    // The ground of a cell as it is drawn, with the heights of CornerHeight. Nothing for a cell outside the
    // grid or in its last column or its last row, which do not have their four corners.
    [[nodiscard]] std::optional<CellGround> GroundOf(GridCell cell) const noexcept;

private:
    HeightGrid(GridSize size, std::vector<float> heights, std::vector<bool> special,
               const HeightRules& rules) noexcept;

    // The cell of a point, or nothing when it is outside the map.
    [[nodiscard]] std::optional<GridCell> CellOf(core::Vec2 point) const noexcept;

    // OwnCornerHeight for a corner that has one.
    [[nodiscard]] float OwnHeight(GridCell corner) const noexcept;

    GridSize m_size;
    std::vector<float> m_heights;
    // Whether each cell has the special height.
    std::vector<bool> m_special;
    HeightRules m_rules;
};

} // namespace nexum::gridrpg
