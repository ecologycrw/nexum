// A walk asks for memory only when it is created (CA-09 of slice 9, INV-13).
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::gridrpg::FollowOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridWalk;
using nexum::gridrpg::StepLengths;

constexpr StepLengths kLengths{.straight = 7, .diagonal = 10};
constexpr std::uint32_t kTick = 3;
constexpr std::size_t kRoom = 500;
constexpr GridCell kStart{.x = 1, .y = 1};

// A path from the start, along a row, with this many cells.
[[nodiscard]] std::vector<GridCell> RowOf(std::size_t cells) {
    std::vector<GridCell> row(cells);
    for (std::size_t index = 0; index < cells; ++index) {
        row.at(index) = {.x = kStart.x + static_cast<std::int32_t>(index), .y = kStart.y};
    }
    return row;
}

} // namespace

TEST_CASE("[0009-CA-09] a walk through the longest path asks for no memory") {
    const std::vector<GridCell> path = RowOf(kRoom);
    const std::vector<GridCell> tooLong = RowOf(kRoom + 1);
    GridWalk walk(kStart, kLengths, kRoom);

    FollowOutcome followed = FollowOutcome::NoStep;
    FollowOutcome refused = FollowOutcome::Following;
    std::uint32_t ticks = 0;
    GridCell end;
    GridCell stoppedOn;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        followed = walk.Follow(path);
        while (walk.IsWalking() && ticks < kRoom * kLengths.straight) {
            walk.Advance(kTick);
            ++ticks;
        }
        end = walk.Cell();
        // Once more, from the start: the path in the middle of a step, a refused one, and a stop.
        walk.Place(kStart);
        refused = walk.Follow(tooLong);
        const FollowOutcome again = walk.Follow(path);
        walk.Advance(kTick);
        followed = again == FollowOutcome::Following ? walk.Follow(std::span(path).subspan(1)) : again;
        walk.Advance(kTick);
        walk.Stop();
        walk.Advance(kTick);
        stoppedOn = walk.Cell();
        tally = counter.Tally();
    }
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
    // The walk did happen.
    CHECK(followed == FollowOutcome::Following);
    CHECK(refused == FollowOutcome::TooLong);
    CHECK(end == path.back());
    CHECK(ticks == 1'165);
    CHECK(stoppedOn == path.at(1));
}

// The control case: the counter sees what a walk asks for when it is created.
TEST_CASE("[0009-CA-09] the memory of a walk is asked for when it is created") {
    AllocationTally tally;
    {
        const AllocationCounter counter;
        const GridWalk walk(kStart, kLengths, kRoom);
        tally = counter.Tally();
    }
    CHECK(tally.bytes >= kRoom * sizeof(GridCell));
}
