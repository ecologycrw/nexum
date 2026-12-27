#include <doctest/doctest.h>

#include <cstdint>
#include <vector>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "OtherGame/OtherGame.hpp"

using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;

TEST_CASE("another game of the genre works with the engine and the kit alone") {
    CHECK(other_game::DescribeFoundation() == "Nexum GridRpg 0.0.0");
}

TEST_CASE("another game of the genre runs on the tick clock of the engine") {
    other_game::Walker walker;

    // One second in frames of 200 ms: 5 ticks each, 25 in all.
    for (int frame = 0; frame < 5; ++frame) {
        CHECK(walker.Frame(Seconds{0.2}) == 5);
    }
    CHECK(walker.Cell() == 25);
    CHECK(walker.Clock().ElapsedTicks() == 25);
    CHECK(walker.Clock().Alpha() == doctest::Approx(0.0));

    // A frame of one second runs at most 5 ticks: the rest is dropped, as for any game of the engine.
    CHECK(walker.Frame(Seconds{1.0}) == 5);
    CHECK(walker.Cell() == 30);
}

TEST_CASE("[0008-CA-10] another game of the genre walks on the grid of the kit by a rule of its own") {
    // y = 0: dry land, water up to the depth of 3, water of the depth of 4, and grass on dry land.
    // y = 1: grass at the depths of 3 and 4, the deepest water, and water of the depth of 1.
    constexpr std::uint8_t kGrass = other_game::kTallGrass;
    constexpr std::uint8_t kGrassAtThree = other_game::kTallGrass | 3;
    constexpr std::uint8_t kGrassAtFour = other_game::kTallGrass | 4;
    const auto grid = AttributeGrid::FromValues(4, 2, {0, 3, 4, kGrass, kGrassAtThree, kGrassAtFour, 7, 1});
    REQUIRE(grid.has_value());

    const nexum::gridrpg::WalkRule hero = other_game::HeroWalkRule();
    CHECK(grid->IsWalkable({.x = 0, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 1, .y = 0}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 2, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 3, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 0, .y = 1}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 1, .y = 1}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 2, .y = 1}, hero));
    CHECK(grid->IsWalkable({.x = 3, .y = 1}, hero));
    CHECK(grid->CountWalkable(hero) == 5);

    // The kit keeps no rule: the same grid answers a stricter one, of someone who never enters the water.
    CHECK(grid->CountWalkable({.ignoredBits = other_game::kTallGrass, .firstBlocked = 1}) == 2);
}

TEST_CASE("[0009-CA-08] another game of the genre finds paths with the search of the kit and its own costs") {
    // Dry land but for two cells of the row y = 2: grass at the depth of 3 in (1, 2), which the hero wades
    // through, and at the depth of 4 in (2, 2), which stops it.
    std::vector<std::uint8_t> depths(24);
    depths[13] = other_game::kTallGrass | 3;
    depths[14] = other_game::kTallGrass | 4;
    const auto grid = AttributeGrid::FromValues(6, 4, depths);
    REQUIRE(grid.has_value());
    nexum::gridrpg::OccupancyGrid occupancy(grid->Size());
    nexum::gridrpg::PathFinder finder(grid->Size(), other_game::HeroPathRules());
    nexum::gridrpg::PathQuery query{.origin = {.x = 0, .y = 2},
                                    .target = {.x = 4, .y = 2},
                                    .walk = other_game::HeroWalkRule(),
                                    .mostExamined = 24};
    const auto findCells = [&] {
        const nexum::gridrpg::Path path = finder.Find(*grid, occupancy, query);
        return std::vector<GridCell>(path.cells.begin(), path.cells.end());
    };
    // The way through the grass has one corner less than the one over dry land. The costs of this game choose
    // it. With the ones of another game, whose corner costs less than two sides, such as 5 and 7, the path
    // goes over dry land, and another order of the neighbors changes it too.
    const std::vector<GridCell> throughTheGrass{{.x = 0, .y = 2}, {.x = 1, .y = 2}, {.x = 1, .y = 3},
                                                {.x = 2, .y = 3}, {.x = 3, .y = 2}, {.x = 4, .y = 2}};
    const std::vector<GridCell> overDryLand{
        {.x = 0, .y = 2}, {.x = 1, .y = 3}, {.x = 2, .y = 3}, {.x = 3, .y = 2}, {.x = 4, .y = 2}};
    CHECK(findCells() == throughTheGrass);

    // Someone in the grass is in the way, unless the game says that it does not matter.
    occupancy.Mark({.x = 1, .y = 2});
    CHECK(findCells() == overDryLand);
    query.occupiedBlocks = false;
    CHECK(findCells() == throughTheGrass);
}
