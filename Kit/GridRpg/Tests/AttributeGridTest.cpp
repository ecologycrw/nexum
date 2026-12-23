// The grid of a map and the walk rule that the game gives it (CA-10 of slice 8). The grids, the values and
// the rules here are the test's own: the kit knows no game (INV-03).
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace {

using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::WalkRule;

// A rule that lets every value through, because it looks at no bit.
constexpr WalkRule kEverything{.ignoredBits = 0xFF, .firstBlocked = 1};

[[nodiscard]] AttributeGrid Make(std::uint16_t columns, std::uint16_t rows,
                                 std::vector<std::uint8_t> values) {
    auto grid = AttributeGrid::FromValues(columns, rows, std::move(values));
    REQUIRE_MESSAGE(grid.has_value(), (grid ? "" : grid.error().message));
    return *std::move(grid);
}

// The reason for refusing `count` values in a grid of `columns` by `rows`.
[[nodiscard]] std::string Refusal(std::uint16_t columns, std::uint16_t rows, std::size_t count) {
    const auto grid = AttributeGrid::FromValues(columns, rows, std::vector<std::uint8_t>(count));
    REQUIRE_FALSE(grid.has_value());
    return grid.error().message;
}

// The 256 values, one for each cell, in a grid of 16 by 16.
[[nodiscard]] AttributeGrid EveryValue() {
    std::vector<std::uint8_t> values;
    for (int value = 0; value < 256; ++value) {
        values.push_back(static_cast<std::uint8_t>(value));
    }
    return Make(16, 16, std::move(values));
}

} // namespace

TEST_CASE("[0008-CA-10] a grid gives the value of each cell by its column and its row") {
    // Row by row: y = 0 has 10, 20 and 30, and y = 1 has 40, 50 and 60.
    const AttributeGrid grid = Make(3, 2, {10, 20, 30, 40, 50, 60});
    CHECK(grid.Columns() == 3);
    CHECK(grid.Rows() == 2);
    CHECK(grid.At({.x = 0, .y = 0}) == std::uint8_t{10});
    CHECK(grid.At({.x = 1, .y = 0}) == std::uint8_t{20});
    CHECK(grid.At({.x = 2, .y = 0}) == std::uint8_t{30});
    CHECK(grid.At({.x = 0, .y = 1}) == std::uint8_t{40});
    CHECK(grid.At({.x = 1, .y = 1}) == std::uint8_t{50});
    CHECK(grid.At({.x = 2, .y = 1}) == std::uint8_t{60});
}

TEST_CASE("[0008-CA-10] a grid needs exactly one value for each cell") {
    CHECK(Refusal(3, 2, 5) == "a grid of 3 x 2 needs 6 values, one for each cell, not 5");
    CHECK(Refusal(3, 2, 7) == "a grid of 3 x 2 needs 6 values, one for each cell, not 7");
    CHECK(Refusal(3, 2, 0) == "a grid of 3 x 2 needs 6 values, one for each cell, not 0");
    CHECK(Refusal(0, 2, 1) == "a grid of 0 x 2 needs 0 values, one for each cell, not 1");
    // The largest sides: the number of cells is worked out whole.
    constexpr std::uint16_t kLargest = std::numeric_limits<std::uint16_t>::max();
    CHECK(Refusal(kLargest, kLargest, 1) ==
          "a grid of 65535 x 65535 needs 4294836225 values, one for each cell, not 1");
}

TEST_CASE("[0008-CA-10] a cell outside the grid has no value and is never walkable") {
    const AttributeGrid grid = Make(3, 2, {0, 0, 0, 0, 0, 0});
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    // The first two would be a cell of the other row, if nobody looked at the columns.
    for (const GridCell cell :
         {GridCell{.x = 3, .y = 0}, GridCell{.x = -1, .y = 1}, GridCell{.x = -1, .y = 0},
          GridCell{.x = 0, .y = -1}, GridCell{.x = 0, .y = 2}, GridCell{.x = 3, .y = 1},
          GridCell{.x = kLeast, .y = kLeast}, GridCell{.x = kGreatest, .y = kGreatest}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        CHECK(grid.At(cell) == std::nullopt);
        CHECK_FALSE(grid.IsWalkable(cell, kEverything));
    }
    CHECK(grid.IsWalkable({.x = 2, .y = 1}, kEverything));
}

TEST_CASE("[0008-CA-10] a walk rule blocks from its first blocked value on") {
    constexpr WalkRule kRule{.ignoredBits = 0, .firstBlocked = 5};
    CHECK(kRule.Allows(0));
    CHECK(kRule.Allows(4));
    CHECK_FALSE(kRule.Allows(5));
    CHECK_FALSE(kRule.Allows(6));
    CHECK_FALSE(kRule.Allows(0x14));
    CHECK_FALSE(kRule.Allows(0xFF));
}

TEST_CASE("[0008-CA-10] a walk rule does not look at its ignored bits") {
    constexpr WalkRule kRule{.ignoredBits = 0x90, .firstBlocked = 5};
    CHECK(kRule.Allows(0x90));
    CHECK(kRule.Allows(0x14));
    CHECK(kRule.Allows(0x84));
    CHECK(kRule.Allows(0x94));
    CHECK_FALSE(kRule.Allows(0x95));
    CHECK_FALSE(kRule.Allows(0x24));
    CHECK_FALSE(kRule.Allows(5));
}

TEST_CASE("[0008-CA-10] a walk rule that nobody filled in lets nobody walk") {
    const AttributeGrid grid = EveryValue();
    CHECK_FALSE(grid.IsWalkable({.x = 0, .y = 0}, WalkRule{}));
    CHECK(grid.CountWalkable(WalkRule{}) == 0);
}

TEST_CASE("[0008-CA-10] the same grid answers each rule that the game gives") {
    const AttributeGrid grid = Make(2, 2, {1, 0x11, 2, 0x12});
    constexpr WalkRule kStrict{.ignoredBits = 0, .firstBlocked = 2};
    constexpr WalkRule kLoose{.ignoredBits = 0x10, .firstBlocked = 2};
    CHECK(grid.IsWalkable({.x = 0, .y = 0}, kStrict));
    CHECK_FALSE(grid.IsWalkable({.x = 1, .y = 0}, kStrict));
    CHECK_FALSE(grid.IsWalkable({.x = 0, .y = 1}, kStrict));
    CHECK_FALSE(grid.IsWalkable({.x = 1, .y = 1}, kStrict));
    CHECK(grid.IsWalkable({.x = 0, .y = 0}, kLoose));
    CHECK(grid.IsWalkable({.x = 1, .y = 0}, kLoose));
    CHECK_FALSE(grid.IsWalkable({.x = 0, .y = 1}, kLoose));
    CHECK_FALSE(grid.IsWalkable({.x = 1, .y = 1}, kLoose));
}

TEST_CASE("[0008-CA-10] a grid counts the cells that a rule lets be walked on") {
    const AttributeGrid grid = EveryValue();
    CHECK(grid.CountWalkable(kEverything) == 256);
    // The values from 0 to 4.
    CHECK(grid.CountWalkable({.ignoredBits = 0, .firstBlocked = 5}) == 5);
    // The same 5, each with the 4 settings of the two ignored bits.
    CHECK(grid.CountWalkable({.ignoredBits = 0x90, .firstBlocked = 5}) == 20);
    // The first and the last cell of each row count too.
    CHECK(Make(3, 2, {0, 9, 0, 0, 9, 0}).CountWalkable({.ignoredBits = 0, .firstBlocked = 1}) == 4);
}

TEST_CASE("[0008-CA-10] a grid may have no cells") {
    const AttributeGrid grid = Make(0, 2, {});
    CHECK(grid.Columns() == 0);
    CHECK(grid.Rows() == 2);
    CHECK(grid.At({.x = 0, .y = 0}) == std::nullopt);
    CHECK(grid.CountWalkable(kEverything) == 0);
}
