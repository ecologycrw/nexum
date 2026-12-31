// The heights of the ground: the one of whoever stands on a point and the one of the ground that is drawn
// (CA-15 of slice 10). The expected heights were worked out by hand from the rule in the plan of the slice
// ("A altura de um ponto"), and the numbers are of the tests alone (GroundMaps.hpp).
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace {

using ground_test::GridOf;
using ground_test::kAfter;
using ground_test::kBefore;
using ground_test::kRules;
using ground_test::kSide;
using ground_test::kSpecial;
using ground_test::Map;
using ground_test::MapOf;
using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::CellGround;
using nexum::gridrpg::FarCorners;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::HeightRules;

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

static_assert(!HeightRules{}.AreComplete());
static_assert(HeightRules{.cellSide = 1.0F}.AreComplete());
static_assert(!HeightRules{.cellSide = -1.0F}.AreComplete());
static_assert(!HeightRules{.cellSide = kInfinity}.AreComplete());
static_assert(!HeightRules{.cellSide = kNan}.AreComplete());
static_assert(!HeightRules{.cellSide = 1.0F, .heightBefore = kNan}.AreComplete());
static_assert(!HeightRules{.cellSide = 1.0F, .heightAfter = kInfinity}.AreComplete());
static_assert(!HeightRules{.cellSide = 1.0F, .specialHeight = -kInfinity}.AreComplete());

// The point of a cell at a part of its two sides.
[[nodiscard]] Vec2 PointIn(GridCell cell, float alongX, float alongY) {
    return {(static_cast<float>(cell.x) + alongX) * kSide, (static_cast<float>(cell.y) + alongY) * kSide};
}

// No two corners of the first cell are alike, and they are not in one plane.
//   y = 1: 80  32   8
//   y = 0: 16  48   8
[[nodiscard]] Map TwistedMap() {
    return MapOf({.columns = 3, .rows = 2}, {16, 48, 8, 80, 32, 8});
}

[[nodiscard]] std::string Refusal(std::uint16_t columns, std::uint16_t rows, std::vector<float> heights) {
    const auto attributes =
        AttributeGrid::FromValues(columns, rows, std::vector<std::uint8_t>(std::size_t{columns} * rows));
    REQUIRE(attributes.has_value());
    const auto grid = HeightGrid::FromHeights(*attributes, std::move(heights), kRules);
    REQUIRE_FALSE(grid.has_value());
    return grid.error().message;
}

} // namespace

TEST_CASE("[0010-CA-15] the height of a point is the mix of the four corners of its cell") {
    const HeightGrid grid = GridOf(TwistedMap());
    // The corners themselves.
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.0F, 0.0F)) == 16.0F);
    CHECK(grid.HeightAt(PointIn({.x = 1, .y = 0}, 0.0F, 0.0F)) == 48.0F);
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 1}, 0.0F, 0.0F)) == 80.0F);
    CHECK(grid.HeightAt(PointIn({.x = 1, .y = 1}, 0.0F, 0.0F)) == 32.0F);
    // A quarter along x and half along y: 48 on one side of the cell, 40 on the other.
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.25F, 0.5F)) == 46.0F);
    // The other way around: 32 and 44.
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.25F)) == 38.0F);
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.5F)) == 44.0F);
    // The next cell has its own corners: 40 and 8 halfway along y.
    CHECK(grid.HeightAt(PointIn({.x = 1, .y = 0}, 0.25F, 0.5F)) == 32.0F);
}

TEST_CASE("[0010-CA-15] the mix goes first along y and then along x") {
    // The heights at x = 0 are so large that a 1 added to one of them is lost. Along y, they cancel each
    // other first, and the 1 at x = 1 stays. Along x first, each of them would take the 1 away.
    constexpr float kHuge = 144115188075855872.0F; // 2 to the power of 57
    const HeightGrid grid = GridOf(MapOf({.columns = 2, .rows = 2}, {kHuge, 1, -kHuge, 1}));
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.5F)) == 0.5F);
}

TEST_CASE("[0010-CA-15] a point outside the map has the heights that the game gives") {
    const HeightGrid grid = GridOf(TwistedMap());
    constexpr float kEndX = 3 * kSide;
    constexpr float kEndY = 2 * kSide;
    // The first and the last points of the map are inside it.
    CHECK(grid.HeightAt({0.0F, 0.0F}) == 16.0F);
    CHECK(grid.HeightAt({kEndX - 0.5F, kEndY - 0.5F}) == 8.0F);

    CHECK(grid.HeightAt({-0.5F, 4.0F}) == kBefore);
    CHECK(grid.HeightAt({4.0F, -0.5F}) == kBefore);
    CHECK(grid.HeightAt({-kInfinity, 4.0F}) == kBefore);
    CHECK(grid.HeightAt({kEndX, 4.0F}) == kAfter);
    CHECK(grid.HeightAt({4.0F, kEndY}) == kAfter);
    CHECK(grid.HeightAt({kInfinity, 4.0F}) == kAfter);
    CHECK(grid.HeightAt({4.0F, std::numeric_limits<float>::max()}) == kAfter);
    // Before the first one comes first.
    CHECK(grid.HeightAt({-0.5F, kEndY}) == kBefore);
    CHECK(grid.HeightAt({kEndX, -0.5F}) == kBefore);
    // A place that is not a number.
    CHECK(grid.HeightAt({kNan, 4.0F}) == kAfter);
    CHECK(grid.HeightAt({4.0F, kNan}) == kAfter);
}

TEST_CASE("[0010-CA-15] a special cell has the special height, in the whole cell") {
    // Level at 16, with the cell (1, 1) special by one of the bits, and (2, 1) with every other bit.
    Map map = ground_test::LevelMap({.columns = 4, .rows = 4}, 16.0F);
    constexpr std::uint8_t kSpecialBits = ground_test::kOneBit | ground_test::kOtherBit;
    map.attributes.at(5) = ground_test::kOtherBit;
    map.attributes.at(6) = static_cast<std::uint8_t>(~kSpecialBits);
    const HeightGrid grid = GridOf(map);
    const GridCell special{.x = 1, .y = 1};
    CHECK(grid.HeightAt(PointIn(special, 0.0F, 0.0F)) == kSpecial);
    CHECK(grid.HeightAt(PointIn(special, 0.5F, 0.5F)) == kSpecial);
    CHECK(grid.HeightAt(PointIn(special, 0.875F, 0.875F)) == kSpecial);
    // The cells around it mix the own heights of their corners, also the one of the special cell.
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.875F, 0.875F)) == 16.0F);
    CHECK(grid.HeightAt(PointIn({.x = 1, .y = 0}, 0.0F, 0.875F)) == 16.0F);
    CHECK(grid.HeightAt(PointIn({.x = 2, .y = 1}, 0.0F, 0.0F)) == 16.0F);
    // The same cells, asked by name: only the one with a bit of the rules is special.
    CHECK(grid.IsSpecialAt(PointIn(special, 0.0F, 0.0F)));
    CHECK(grid.IsSpecialAt(PointIn(special, 0.875F, 0.875F)));
    CHECK_FALSE(grid.IsSpecialAt(PointIn({.x = 0, .y = 1}, 0.875F, 0.875F)));
    CHECK_FALSE(grid.IsSpecialAt(PointIn({.x = 2, .y = 1}, 0.0F, 0.0F)));

    // The ground that is drawn has the special height at the corner of the cell, and goes down from it.
    CHECK(grid.CornerHeight(special) == kSpecial);
    CHECK(grid.CornerHeight({.x = 2, .y = 1}) == 16.0F);
    CHECK(grid.GroundOf(special) ==
          CellGround{.corner = kSpecial, .cornerAlongX = 16, .cornerAlongY = 16, .cornerAcross = 16});
    CHECK(grid.GroundOf({.x = 0, .y = 0}) ==
          CellGround{.corner = 16, .cornerAlongX = 16, .cornerAlongY = 16, .cornerAcross = kSpecial});

    // The other bit is enough too, and without bits in the rules there is no special cell.
    map.attributes.at(5) = ground_test::kOneBit;
    CHECK(GridOf(map).HeightAt(PointIn(special, 0.5F, 0.5F)) == kSpecial);
    HeightRules none = kRules;
    none.specialBits = 0;
    CHECK(GridOf(map, none).HeightAt(PointIn(special, 0.5F, 0.5F)) == 16.0F);
}

TEST_CASE("[0010-CA-15] no point outside the map is in a special cell, whatever the height there") {
    // Every cell is special, and the height after the map is the same as theirs.
    Map map = ground_test::LevelMap({.columns = 2, .rows = 2}, 16.0F);
    map.attributes.assign(4, ground_test::kOneBit);
    HeightRules rules = kRules;
    rules.heightAfter = kSpecial;
    const HeightGrid grid = GridOf(map, rules);
    const float end = 2.0F * kSide;
    CHECK(grid.IsSpecialAt({0.0F, 0.0F}));
    CHECK(grid.IsSpecialAt({end - 0.5F, end - 0.5F}));
    CHECK(grid.HeightAt({end, 4.0F}) == kSpecial);
    for (const Vec2 point :
         {Vec2{end, 4.0F}, Vec2{4.0F, end}, Vec2{-0.5F, 4.0F}, Vec2{4.0F, -0.5F}, Vec2{kInfinity, 4.0F},
          Vec2{4.0F, -kInfinity}, Vec2{kNan, 4.0F}, Vec2{4.0F, kNan}}) {
        CAPTURE(point.x);
        CAPTURE(point.y);
        CHECK_FALSE(grid.IsSpecialAt(point));
    }
}

TEST_CASE("[0010-CA-15] the game says which are the far corners of the last column and of the last row") {
    const Map map = MapOf({.columns = 2, .rows = 2}, {10, 30, 50, 90});
    const HeightGrid level = GridOf(map);
    HeightRules rules = kRules;
    rules.farCorners = FarCorners::GoAround;
    const HeightGrid around = GridOf(map, rules);

    // The last column: the height stays, or goes to the one of the first column.
    const GridCell lastColumn{.x = 1, .y = 0};
    CHECK(level.HeightAt(PointIn(lastColumn, 0.5F, 0.0F)) == 30.0F);
    CHECK(around.HeightAt(PointIn(lastColumn, 0.5F, 0.0F)) == 20.0F);
    // The last row.
    const GridCell lastRow{.x = 0, .y = 1};
    CHECK(level.HeightAt(PointIn(lastRow, 0.0F, 0.5F)) == 50.0F);
    CHECK(around.HeightAt(PointIn(lastRow, 0.0F, 0.5F)) == 30.0F);
    // The last cell of all: 90 everywhere, or the mix of 90, 50, 30 and 10.
    const GridCell last{.x = 1, .y = 1};
    CHECK(level.HeightAt(PointIn(last, 0.5F, 0.5F)) == 90.0F);
    CHECK(around.HeightAt(PointIn(last, 0.5F, 0.5F)) == 45.0F);
    // The cell with its four corners does not change.
    CHECK(level.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.5F)) == 45.0F);
    CHECK(around.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.5F)) == 45.0F);
    // None of them is drawn.
    CHECK(around.GroundOf(lastColumn) == std::nullopt);
}

TEST_CASE("[0010-CA-15] the ground of a cell is two triangles, which meet from (x, y) to (x + 1, y + 1)") {
    const HeightGrid grid = GridOf(TwistedMap());
    const std::optional<CellGround> ground = grid.GroundOf({.x = 0, .y = 0});
    REQUIRE(ground.has_value());
    CHECK(*ground == CellGround{.corner = 16, .cornerAlongX = 48, .cornerAlongY = 80, .cornerAcross = 32});
    // The four corners.
    CHECK(ground->HeightAt(0.0, 0.0) == 16.0);
    CHECK(ground->HeightAt(1.0, 0.0) == 48.0);
    CHECK(ground->HeightAt(0.0, 1.0) == 80.0);
    CHECK(ground->HeightAt(1.0, 1.0) == 32.0);
    // The middle is on the diagonal, so only its two corners count: half of 16 and 32. With the other
    // diagonal it would be 64, half of 48 and 80, and the height of whoever stands there is 44.
    CHECK(ground->HeightAt(0.5, 0.5) == 24.0);
    CHECK(grid.HeightAt(PointIn({.x = 0, .y = 0}, 0.5F, 0.5F)) == 44.0F);
    // The first triangle, with the corner (1, 0), and the second one, with the corner (0, 1).
    CHECK(ground->HeightAt(0.5, 0.25) == 28.0);
    CHECK(ground->HeightAt(0.25, 0.5) == 36.0);
    CHECK(ground->HeightAt(0.75, 0.0) == 40.0);
    CHECK(ground->HeightAt(0.0, 0.75) == 64.0);
}

TEST_CASE("[0010-CA-15] a cell without its four corners in the grid has no ground") {
    const HeightGrid grid = GridOf(TwistedMap());
    CHECK(grid.GroundOf({.x = 1, .y = 0}).has_value());
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    for (const GridCell cell : {GridCell{.x = 2, .y = 0}, GridCell{.x = 0, .y = 1}, GridCell{.x = -1, .y = 0},
                                GridCell{.x = 0, .y = -1}, GridCell{.x = kLeast, .y = 0},
                                GridCell{.x = kGreatest, .y = kGreatest}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        CHECK(grid.GroundOf(cell) == std::nullopt);
    }
    // The corner of a cell of the last column or of the last row is there all the same.
    CHECK(grid.CornerHeight({.x = 2, .y = 1}) == 8.0F);
    CHECK(grid.CornerHeight({.x = 0, .y = 1}) == 80.0F);
    CHECK(grid.CornerHeight({.x = 3, .y = 0}) == std::nullopt);
    CHECK(grid.CornerHeight({.x = -1, .y = 1}) == std::nullopt);
    CHECK(grid.CornerHeight({.x = 0, .y = 2}) == std::nullopt);
}

TEST_CASE("[0010-CA-14] a corner has its own height too, also in a special cell and beyond the last ones") {
    Map map = TwistedMap();
    map.attributes[4] = ground_test::kOtherBit;
    HeightRules around = kRules;
    around.farCorners = FarCorners::GoAround;
    const HeightGrid level = GridOf(map);
    const HeightGrid round = GridOf(map, around);
    // The corner (1, 1) is of the special cell.
    REQUIRE(level.CornerHeight({.x = 1, .y = 1}) == kSpecial);
    CHECK(level.OwnCornerHeight({.x = 1, .y = 1}) == 32.0F);
    CHECK(level.OwnCornerHeight({.x = 0, .y = 1}) == 80.0F);
    // The far corners: the last ones again, or the first ones of the other side.
    CHECK(level.OwnCornerHeight({.x = 3, .y = 0}) == 8.0F);
    CHECK(level.OwnCornerHeight({.x = 0, .y = 2}) == 80.0F);
    CHECK(level.OwnCornerHeight({.x = 3, .y = 2}) == 8.0F);
    CHECK(round.OwnCornerHeight({.x = 3, .y = 0}) == 16.0F);
    CHECK(round.OwnCornerHeight({.x = 0, .y = 2}) == 16.0F);
    CHECK(round.OwnCornerHeight({.x = 3, .y = 1}) == 80.0F);
    CHECK(round.OwnCornerHeight({.x = 3, .y = 2}) == 16.0F);
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    for (const GridCell corner : {GridCell{.x = 4, .y = 0}, GridCell{.x = 0, .y = 3},
                                  GridCell{.x = -1, .y = 0}, GridCell{.x = 0, .y = -1},
                                  GridCell{.x = kLeast, .y = 0}, GridCell{.x = kGreatest, .y = kGreatest}}) {
        CAPTURE(corner.x);
        CAPTURE(corner.y);
        CHECK(round.OwnCornerHeight(corner) == std::nullopt);
    }
    // A map without cells has none, on any side.
    for (const FarCorners far : {FarCorners::RepeatLast, FarCorners::GoAround}) {
        HeightRules rules = kRules;
        rules.farCorners = far;
        CHECK(GridOf(ground_test::LevelMap({.columns = 0, .rows = 2}), rules).OwnCornerHeight({}) ==
              std::nullopt);
        CHECK(GridOf(ground_test::LevelMap({.columns = 2, .rows = 0}), rules).OwnCornerHeight({}) ==
              std::nullopt);
    }
}

TEST_CASE("[0010-CA-15] a grid needs exactly one finite height for each cell") {
    CHECK(Refusal(3, 2, {1, 2, 3, 4, 5}) == "a grid of 3 x 2 needs 6 heights, one for each cell, not 5");
    CHECK(Refusal(3, 2, {1, 2, 3, 4, 5, 6, 7}) ==
          "a grid of 3 x 2 needs 6 heights, one for each cell, not 7");
    CHECK(Refusal(3, 2, {1, 2, 3, 4, kNan, 6}) == "the height of the cell (1, 1) is not a finite number");
    CHECK(Refusal(3, 2, {1, 2, kInfinity, 4, 5, 6}) ==
          "the height of the cell (2, 0) is not a finite number");
    CHECK(Refusal(3, 2, {1, 2, 3, -kInfinity, 5, 6}) ==
          "the height of the cell (0, 1) is not a finite number");
}

TEST_CASE("[0010-CA-15] a map without cells has only what is outside it") {
    const HeightGrid grid = GridOf(ground_test::LevelMap({.columns = 0, .rows = 2}));
    CHECK(grid.HeightAt({0.0F, 0.0F}) == kAfter);
    CHECK(grid.HeightAt({-1.0F, 0.0F}) == kBefore);
    CHECK(grid.CornerHeight({.x = 0, .y = 0}) == std::nullopt);
    CHECK(grid.GroundOf({.x = 0, .y = 0}) == std::nullopt);
}
