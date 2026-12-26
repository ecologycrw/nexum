#pragma once

// What the tests of the search for a path share: the numbers of the examples of the plan of slice 9 and the
// maps made in the test, with someone on some cells. The kit has no number of its own (INV-03).

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"

namespace path_test {

// The numbers of the examples of the plan.
inline constexpr nexum::gridrpg::PathRules kRules{
    .straightCost = 5,
    .diagonalCost = 7,
    .estimate = {.added = 1, .numerator = 3, .denominator = 4, .cornerCountsAsSide = true},
    .neighbors = {{{.x = -1, .y = -1},
                   {.x = 0, .y = -1},
                   {.x = 1, .y = -1},
                   {.x = -1, .y = 0},
                   {.x = 1, .y = 0},
                   {.x = -1, .y = 1},
                   {.x = 0, .y = 1},
                   {.x = 1, .y = 1}}},
    .firstOrigin = {.x = 1, .y = 1}};
static_assert(kRules.AreComplete());

// The value of a wall, and the rule that walks on every value below it.
inline constexpr std::uint8_t kWall = 9;
inline constexpr nexum::gridrpg::WalkRule kWalk{.ignoredBits = 0, .firstBlocked = kWall};

// The cells from the column `left` to `right` and from the row `top` to `bottom`, all included.
struct Walls {
    std::int32_t left = 0;
    std::int32_t right = 0;
    std::int32_t top = 0;
    std::int32_t bottom = 0;
};

struct Board {
    nexum::gridrpg::AttributeGrid grid;
    nexum::gridrpg::OccupancyGrid occupancy;
};

// The board of the values, one for each cell, with nobody on it.
[[nodiscard]] inline Board BoardOf(nexum::gridrpg::GridSize size, std::vector<std::uint8_t> values) {
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(size.columns, size.rows, std::move(values));
    REQUIRE(grid.has_value());
    return {.grid = *std::move(grid), .occupancy = nexum::gridrpg::OccupancyGrid(size)};
}

// An open field of this size, with the walls and nobody on it.
[[nodiscard]] inline Board MakeBoard(nexum::gridrpg::GridSize size, std::initializer_list<Walls> walls = {}) {
    std::vector<std::uint8_t> values(size.CellCount());
    for (const Walls& wall : walls) {
        for (std::int32_t y = wall.top; y <= wall.bottom; ++y) {
            for (std::int32_t x = wall.left; x <= wall.right; ++x) {
                values.at(size.PlaceOf({.x = x, .y = y})) = kWall;
            }
        }
    }
    return BoardOf(size, std::move(values));
}

} // namespace path_test
