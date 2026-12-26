// The search for a path asks for memory only when its finder is created (CA-08 of slice 9, INV-13).
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "PathBoard.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::OccupancyGrid;
using nexum::gridrpg::Path;
using nexum::gridrpg::PathFinder;
using nexum::gridrpg::PathOutcome;
using nexum::gridrpg::PathQuery;
using path_test::Board;
using path_test::kRules;
using path_test::kWalk;
using path_test::kWall;
using path_test::MakeBoard;

constexpr GridSize kLarge{.columns = 256, .rows = 256};
constexpr auto kEveryCell = static_cast<std::uint32_t>(kLarge.CellCount());
constexpr GridCell kFirst{.x = 1, .y = 1};
constexpr GridCell kLast{.x = 255, .y = 255};

struct Measured {
    PathOutcome outcome = PathOutcome::Unreachable;
    std::size_t cells = 0;
    AllocationTally tally;
};

// One search, with the memory it asked for.
[[nodiscard]] Measured MeasureSearch(PathFinder& finder, const Board& board, const PathQuery& query) {
    Measured measured;
    const AllocationCounter counter;
    const Path path = finder.Find(board.grid, board.occupancy, query);
    measured.tally = counter.Tally();
    measured.outcome = path.outcome;
    measured.cells = path.cells.size();
    return measured;
}

void CheckNothingAsked(const Measured& measured) {
    CHECK_MESSAGE(measured.tally.requests == 0, measured.tally.bytes, " bytes asked");
}

} // namespace

TEST_CASE("[0009-CA-08] a search that opens every cell of the map asks for no memory") {
    // The target is closed in a corner of the map, so the search opens all the other cells before giving up.
    const Board board = MakeBoard(kLarge, {{.left = 254, .right = 254, .top = 254, .bottom = 255},
                                           {.left = 255, .right = 255, .top = 254, .bottom = 254}});
    PathFinder finder(kLarge, kRules);
    PathQuery query{.origin = kFirst, .target = kLast, .walk = kWalk, .mostExamined = kEveryCell};
    const Measured whole = MeasureSearch(finder, board, query);
    CHECK(whole.outcome == PathOutcome::Unreachable);
    CheckNothingAsked(whole);

    // Once more, with the memory that the first search used, and now with a path to give.
    query.acceptsNearest = true;
    const Measured nearest = MeasureSearch(finder, board, query);
    CHECK(nearest.outcome == PathOutcome::Nearest);
    CHECK(nearest.cells >= 253);
    CheckNothingAsked(nearest);
}

TEST_CASE("[0009-CA-08] a path that winds through the whole map asks for no memory") {
    // A wall on every other row, each with one free cell, at one end and at the other: the path walks every
    // free row from end to end.
    std::vector<std::uint8_t> values(kLarge.CellCount());
    for (std::int32_t y = 2; y < kLarge.rows; y += 2) {
        const std::int32_t gap = y % 4 == 2 ? kLarge.columns - 1 : 0;
        for (std::int32_t x = 0; x < kLarge.columns; ++x) {
            values.at(kLarge.PlaceOf({.x = x, .y = y})) = x == gap ? std::uint8_t{0} : kWall;
        }
    }
    const Board maze = path_test::BoardOf(kLarge, std::move(values));
    PathFinder finder(kLarge, kRules);
    const Measured measured = MeasureSearch(
        finder, maze,
        {.origin = kFirst, .target = {.x = 128, .y = 255}, .walk = kWalk, .mostExamined = kEveryCell});
    CHECK(measured.outcome == PathOutcome::Found);
    CHECK(measured.cells > kLarge.CellCount() / 3);
    CheckNothingAsked(measured);
}

TEST_CASE("[0009-CA-08] the marks of a tick and a refused search ask for no memory") {
    Board board = MakeBoard(kLarge);
    PathFinder finder(kLarge, kRules);
    AllocationTally marks;
    {
        const AllocationCounter counter;
        board.occupancy.Clear();
        board.occupancy.Mark(kLast);
        board.occupancy.Mark(kLast);
        board.occupancy.Unmark(kLast);
        marks = counter.Tally();
    }
    CHECK(marks.requests == 0);

    const Measured refused = MeasureSearch(
        finder, board, {.origin = kFirst, .target = kLast, .walk = kWalk, .mostExamined = kEveryCell});
    CHECK(refused.outcome == PathOutcome::TargetBlocked);
    CheckNothingAsked(refused);
}

// The control case: the counter sees what the two ask for when they are created.
TEST_CASE("[0009-CA-08] the memory of the search is asked for when its finder is created") {
    AllocationTally ofFinder;
    {
        const AllocationCounter counter;
        const PathFinder finder(kLarge, kRules);
        ofFinder = counter.Tally();
    }
    // At least the room of a path through every cell.
    CHECK(ofFinder.bytes >= kLarge.CellCount() * sizeof(GridCell));

    AllocationTally ofOccupancy;
    {
        const AllocationCounter counter;
        const OccupancyGrid occupancy(kLarge);
        ofOccupancy = counter.Tally();
    }
    CHECK(ofOccupancy.bytes >= kLarge.CellCount());
}
