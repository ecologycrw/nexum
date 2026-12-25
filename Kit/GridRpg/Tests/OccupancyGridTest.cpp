// The cells of a map with someone on them (CA-08 of slice 9).
#include <doctest/doctest.h>

#include <cstdint>
#include <limits>

#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"

namespace {

using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::OccupancyGrid;

// How many cells of the grid have someone.
[[nodiscard]] int CountOccupied(const OccupancyGrid& occupancy) {
    int occupied = 0;
    for (std::int32_t y = 0; y < occupancy.Size().rows; ++y) {
        for (std::int32_t x = 0; x < occupancy.Size().columns; ++x) {
            occupied += occupancy.IsOccupied({.x = x, .y = y}) ? 1 : 0;
        }
    }
    return occupied;
}

} // namespace

TEST_CASE("[0009-CA-08] an occupancy grid has someone only on the marked cells, until it is cleared") {
    OccupancyGrid occupancy(GridSize{.columns = 3, .rows = 2});
    CHECK(occupancy.Size() == GridSize{.columns = 3, .rows = 2});
    CHECK(CountOccupied(occupancy) == 0);

    occupancy.Mark({.x = 2, .y = 0});
    occupancy.Mark({.x = 0, .y = 1});
    // Two on the same cell are one mark.
    occupancy.Mark({.x = 0, .y = 1});
    CHECK(occupancy.IsOccupied({.x = 2, .y = 0}));
    CHECK(occupancy.IsOccupied({.x = 0, .y = 1}));
    CHECK(CountOccupied(occupancy) == 2);

    occupancy.Clear();
    CHECK(CountOccupied(occupancy) == 0);
    occupancy.Mark({.x = 1, .y = 1});
    CHECK(occupancy.IsOccupied({.x = 1, .y = 1}));
    CHECK(CountOccupied(occupancy) == 1);
}

TEST_CASE("[0009-CA-08] a cell outside an occupancy grid marks nothing and has nobody") {
    OccupancyGrid occupancy(GridSize{.columns = 3, .rows = 2});
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    // The first two would be a cell of the other row, if nobody looked at the columns.
    for (const GridCell cell :
         {GridCell{.x = 3, .y = 0}, GridCell{.x = -1, .y = 1}, GridCell{.x = -1, .y = 0},
          GridCell{.x = 0, .y = -1}, GridCell{.x = 0, .y = 2}, GridCell{.x = 3, .y = 1},
          GridCell{.x = kLeast, .y = kLeast}, GridCell{.x = kGreatest, .y = kGreatest}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        occupancy.Mark(cell);
        CHECK(CountOccupied(occupancy) == 0);
        CHECK_FALSE(occupancy.IsOccupied(cell));
    }
    // The same count sees a cell inside, the last one.
    occupancy.Mark({.x = 2, .y = 1});
    CHECK(CountOccupied(occupancy) == 1);
}

TEST_CASE("[0009-CA-08] an occupancy grid may have no cells") {
    OccupancyGrid occupancy(GridSize{.columns = 0, .rows = 2});
    occupancy.Mark({.x = 0, .y = 0});
    CHECK_FALSE(occupancy.IsOccupied({.x = 0, .y = 0}));
}
