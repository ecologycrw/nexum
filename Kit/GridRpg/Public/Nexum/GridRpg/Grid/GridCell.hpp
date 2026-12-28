#pragma once

// A cell of a grid, the step to one of its neighbors and the size of a grid, which every part of the kit
// shares.

#include <cstddef>
#include <cstdint>

namespace nexum::gridrpg {

// A cell by its column (x) and its row (y), both from 0. The numbers have a sign, so the neighbor of a cell
// on the edge of a grid has a name too: it is outside the grid.
struct GridCell {
    std::int32_t x = 0;
    std::int32_t y = 0;

    friend constexpr bool operator==(GridCell, GridCell) noexcept = default;
};

// The way from a cell to one of its eight neighbors: -1, 0 or 1 columns, and as many rows.
struct GridStep {
    std::int32_t x = 0;
    std::int32_t y = 0;

    [[nodiscard]] constexpr bool IsDiagonal() const noexcept { return x != 0 && y != 0; }

    friend constexpr bool operator==(GridStep, GridStep) noexcept = default;
};

// The cell where a step from a cell of a grid ends, which may be outside the grid.
[[nodiscard]] constexpr GridCell operator+(GridCell cell, GridStep step) noexcept {
    return {.x = cell.x + step.x, .y = cell.y + step.y};
}

// The step that goes from a cell to another one: from + (to - from) is `to`. It does not check that the two
// are neighbors: whoever does not know it asks first, or refuses the step.
[[nodiscard]] constexpr GridStep operator-(GridCell to, GridCell from) noexcept {
    return {.x = to.x - from.x, .y = to.y - from.y};
}

// How many columns and rows a grid has. What a grid keeps for each cell goes row by row, so the cell (x, y)
// has the place y × columns + x.
struct GridSize {
    std::uint16_t columns = 0;
    std::uint16_t rows = 0;

    [[nodiscard]] constexpr std::size_t CellCount() const noexcept { return std::size_t{columns} * rows; }

    [[nodiscard]] constexpr bool Contains(GridCell cell) const noexcept {
        return cell.x >= 0 && cell.y >= 0 && cell.x < columns && cell.y < rows;
    }

    // The place of a cell that the grid contains.
    [[nodiscard]] constexpr std::size_t PlaceOf(GridCell cell) const noexcept {
        return (static_cast<std::size_t>(cell.y) * columns) + static_cast<std::size_t>(cell.x);
    }

    friend constexpr bool operator==(GridSize, GridSize) noexcept = default;
};

} // namespace nexum::gridrpg
