#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>
#include <utility>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

constexpr GridStep kNextColumn{.x = 1, .y = 0};
constexpr GridStep kNextRow{.x = 0, .y = 1};

// The value at `part` of the way from one to the other, from 0 to 1.
[[nodiscard]] double Mix(double from, double to, double part) noexcept {
    return from + ((to - from) * part);
}

// The place of a corner on one side of the grid, of `count` corners. Only the one after the last is missing.
[[nodiscard]] std::int32_t CornerOnSide(std::int32_t corner, std::uint16_t count, FarCorners far) noexcept {
    if (corner < count) {
        return corner;
    }
    return far == FarCorners::GoAround ? 0 : count - 1;
}

} // namespace

HeightGrid::HeightGrid(GridSize size, std::vector<float> heights, std::vector<bool> special,
                       const HeightRules& rules) noexcept
    : m_size(size), m_heights(std::move(heights)), m_special(std::move(special)), m_rules(rules) {}

core::Result<HeightGrid> HeightGrid::FromHeights(const AttributeGrid& attributes, std::vector<float> heights,
                                                 const HeightRules& rules) {
    NEXUM_ASSERT(rules.AreComplete());
    const GridSize size = attributes.Size();
    const std::size_t cells = size.CellCount();
    if (heights.size() != cells) {
        return core::MakeError("a grid of " + std::to_string(size.columns) + " x " +
                               std::to_string(size.rows) + " needs " + std::to_string(cells) +
                               " heights, one for each cell, not " + std::to_string(heights.size()));
    }
    std::vector<bool> special(cells);
    for (std::int32_t y = 0; y < size.rows; ++y) {
        for (std::int32_t x = 0; x < size.columns; ++x) {
            const GridCell cell{.x = x, .y = y};
            const std::size_t place = size.PlaceOf(cell);
            if (!std::isfinite(heights[place])) {
                return core::MakeError("the height of the cell (" + std::to_string(x) + ", " +
                                       std::to_string(y) + ") is not a finite number");
            }
            special[place] = (attributes.At(cell).value_or(0) & rules.specialBits) != 0;
        }
    }
    return HeightGrid(size, std::move(heights), std::move(special), rules);
}

float HeightGrid::HeightAt(core::Vec2 point) const noexcept {
    // Counted in cells from here on, in double: the point is rounded only where it came from.
    const double x = double{point.x} / m_rules.cellSide;
    const double y = double{point.y} / m_rules.cellSide;
    if (x < 0.0 || y < 0.0) {
        return m_rules.heightBefore;
    }
    const std::optional<GridCell> cell = CellOf(point);
    if (!cell) {
        return m_rules.heightAfter;
    }
    if (m_special[m_size.PlaceOf(*cell)]) {
        return m_rules.specialHeight;
    }
    const double alongX = x - cell->x;
    const double alongY = y - cell->y;
    const GridCell nextColumn = *cell + kNextColumn;
    const double here = Mix(OwnHeight(*cell), OwnHeight(*cell + kNextRow), alongY);
    const double next = Mix(OwnHeight(nextColumn), OwnHeight(nextColumn + kNextRow), alongY);
    return static_cast<float>(Mix(here, next, alongX));
}

bool HeightGrid::IsSpecialAt(core::Vec2 point) const noexcept {
    const std::optional<GridCell> cell = CellOf(point);
    return cell && m_special[m_size.PlaceOf(*cell)];
}

std::optional<float> HeightGrid::CornerHeight(GridCell corner) const noexcept {
    if (!m_size.Contains(corner)) {
        return std::nullopt;
    }
    const std::size_t place = m_size.PlaceOf(corner);
    return m_special[place] ? m_rules.specialHeight : m_heights[place];
}

std::optional<float> HeightGrid::OwnCornerHeight(GridCell corner) const noexcept {
    const bool isNamed =
        corner.x >= 0 && corner.y >= 0 && corner.x <= m_size.columns && corner.y <= m_size.rows;
    // A grid without cells has no corner to put in the place of a far one.
    if (!isNamed || m_heights.empty()) {
        return std::nullopt;
    }
    return OwnHeight(corner);
}

std::optional<CellGround> HeightGrid::GroundOf(GridCell cell) const noexcept {
    // The cell first: the step to the corner across has a name only for a cell of the grid.
    if (!m_size.Contains(cell)) {
        return std::nullopt;
    }
    const auto corner = CornerHeight(cell);
    const auto alongX = CornerHeight(cell + kNextColumn);
    const auto alongY = CornerHeight(cell + kNextRow);
    const auto across = CornerHeight(cell + kNextColumn + kNextRow);
    if (!corner || !alongX || !alongY || !across) {
        return std::nullopt;
    }
    return CellGround{
        .corner = *corner, .cornerAlongX = *alongX, .cornerAlongY = *alongY, .cornerAcross = *across};
}

std::optional<GridCell> HeightGrid::CellOf(core::Vec2 point) const noexcept {
    const double x = double{point.x} / m_rules.cellSide;
    const double y = double{point.y} / m_rules.cellSide;
    // Written so that a place that is not a number does not pass either.
    if (!(x >= 0.0 && y >= 0.0 && x < m_size.columns && y < m_size.rows)) {
        return std::nullopt;
    }
    return GridCell{.x = static_cast<std::int32_t>(x), .y = static_cast<std::int32_t>(y)};
}

float HeightGrid::OwnHeight(GridCell corner) const noexcept {
    const GridCell kept{.x = CornerOnSide(corner.x, m_size.columns, m_rules.farCorners),
                        .y = CornerOnSide(corner.y, m_size.rows, m_rules.farCorners)};
    return m_heights[m_size.PlaceOf(kept)];
}

} // namespace nexum::gridrpg
