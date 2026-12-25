#pragma once

// What the tests of the walk of the MU share: the maps made in the test, with walls and people, and a path
// written as the plan of slice 9 does, by the number of the direction of each step. Nothing here comes from a
// file of the game (INV-17).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Rules/ClickPath.hpp"
#include "Mu/World/Directions.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace walk_test_map {

// The size of a map of the game.
inline constexpr nexum::gridrpg::GridSize kMapSize{.columns = 256, .rows = 256};

// A cell without passage, and one in the safe zone.
inline constexpr std::uint8_t kWall = 4;
inline constexpr std::uint8_t kSafe = 1;

// The cells from the column `left` to `right` and from the row `top` to `bottom`, all included, with a value.
struct Area {
    std::int32_t left = 0;
    std::int32_t right = 0;
    std::int32_t top = 0;
    std::int32_t bottom = 0;
    std::uint8_t value = kWall;
};

// The ground of the values, one for each cell, with nobody on it.
[[nodiscard]] inline mu::rules::WalkGround GroundOf(nexum::gridrpg::GridSize size,
                                                    std::vector<std::uint8_t> values) {
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(size.columns, size.rows, std::move(values));
    REQUIRE(grid.has_value());
    return mu::rules::WalkGround(*std::move(grid));
}

// An open field with the areas and the people on it.
[[nodiscard]] inline mu::rules::WalkGround
MakeGround(std::initializer_list<Area> areas = {},
           std::initializer_list<nexum::gridrpg::GridCell> people = {}) {
    std::vector<std::uint8_t> values(kMapSize.CellCount());
    for (const Area& area : areas) {
        for (std::int32_t y = area.top; y <= area.bottom; ++y) {
            for (std::int32_t x = area.left; x <= area.right; ++x) {
                values.at(kMapSize.PlaceOf({.x = x, .y = y})) = area.value;
            }
        }
    }
    mu::rules::WalkGround ground = GroundOf(kMapSize, std::move(values));
    for (const nexum::gridrpg::GridCell cell : people) {
        ground.people.Mark(cell);
    }
    return ground;
}

// The number of the direction of each step, one digit each: "655". A cell that is not a neighbor of the one
// before is a "?".
[[nodiscard]] inline std::string StepsOf(std::span<const nexum::gridrpg::GridCell> cells) {
    std::string steps;
    for (std::size_t index = 1; index < cells.size(); ++index) {
        char number = '?';
        for (std::size_t direction = 0; direction < mu::world::kDirectionSteps.size(); ++direction) {
            const mu::world::CellStep step = mu::world::kDirectionSteps.at(direction);
            if (cells[index - 1] + nexum::gridrpg::GridStep{.x = step.x, .y = step.y} == cells[index]) {
                number = static_cast<char>('0' + direction);
            }
        }
        steps += number;
    }
    return steps;
}

} // namespace walk_test_map
