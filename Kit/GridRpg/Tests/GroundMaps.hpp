#pragma once

// What the tests of the ground share: the numbers of the heights and the maps made in the test. The kit has
// no number of its own, and these are of the tests alone: with the ones of a game, a number of it that stayed
// in the kit would pass (INV-03).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace ground_test {

inline constexpr float kSide = 8.0F;
inline constexpr float kBefore = -3.0F;
inline constexpr float kAfter = 50.0F;
inline constexpr float kSpecial = 40.0F;
// Two bits, and either of them is enough.
inline constexpr std::uint8_t kOneBit = 0x01;
inline constexpr std::uint8_t kOtherBit = 0x20;

inline constexpr nexum::gridrpg::HeightRules kRules{.cellSide = kSide,
                                                    .heightBefore = kBefore,
                                                    .heightAfter = kAfter,
                                                    .specialBits = kOneBit | kOtherBit,
                                                    .specialHeight = kSpecial,
                                                    .farCorners = nexum::gridrpg::FarCorners::RepeatLast};
static_assert(kRules.AreComplete());

// The heights and the attributes of a map, one of each for each cell, row by row.
struct Map {
    nexum::gridrpg::GridSize size;
    std::vector<float> heights;
    std::vector<std::uint8_t> attributes;
};

// A map with these heights and no special cell.
[[nodiscard]] inline Map MapOf(nexum::gridrpg::GridSize size, std::vector<float> heights) {
    return {.size = size,
            .heights = std::move(heights),
            .attributes = std::vector<std::uint8_t>(size.CellCount())};
}

// A map with the same height everywhere.
[[nodiscard]] inline Map LevelMap(nexum::gridrpg::GridSize size, float height = 0.0F) {
    return MapOf(size, std::vector<float>(size.CellCount(), height));
}

[[nodiscard]] inline nexum::gridrpg::HeightGrid GridOf(const Map& map,
                                                       const nexum::gridrpg::HeightRules& rules = kRules) {
    const auto attributes =
        nexum::gridrpg::AttributeGrid::FromValues(map.size.columns, map.size.rows, map.attributes);
    REQUIRE(attributes.has_value());
    auto grid = nexum::gridrpg::HeightGrid::FromHeights(*attributes, map.heights, rules);
    REQUIRE_MESSAGE(grid.has_value(), (grid ? "" : grid.error().message));
    return *std::move(grid);
}

} // namespace ground_test
