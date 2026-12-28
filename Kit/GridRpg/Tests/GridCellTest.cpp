// The step between two cells, which the walks of the kit and of the games take from one place
// (Nexum/GridRpg/Grid/GridCell.hpp).
#include <doctest/doctest.h>

#include <cstdint>

#include "Nexum/GridRpg/Grid/GridCell.hpp"

using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;

TEST_CASE("[0010-CA-06] the step from a cell to another one takes the first to the second") {
    constexpr GridCell kFrom{.x = 7, .y = 2};
    CHECK(GridCell{.x = 8, .y = 1} - kFrom == GridStep{.x = 1, .y = -1});
    CHECK(GridCell{.x = 6, .y = 2} - kFrom == GridStep{.x = -1, .y = 0});
    CHECK(kFrom - kFrom == GridStep{});
    // Also to a cell outside the grid, and to one that is not a neighbor, which is no step of a walk.
    for (std::int32_t x = -3; x <= 3; ++x) {
        for (std::int32_t y = -3; y <= 3; ++y) {
            CAPTURE(x);
            CAPTURE(y);
            const GridCell to{.x = x, .y = y};
            CHECK(kFrom + (to - kFrom) == to);
        }
    }
}
