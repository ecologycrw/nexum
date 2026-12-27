// The walk ahead of the server asks for memory only when it is created (CA-10 of slice 9, INV-13).
#include <doctest/doctest.h>

#include <cstddef>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "WalkPlaces.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::gridrpg::AnswerOutcome;
using nexum::gridrpg::AskOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::PredictedWalk;
using nexum::gridrpg::PredictionLimits;
using nexum::gridrpg::RequestCounts;
using nexum::gridrpg::ServerWalk;
using nexum::gridrpg::TickOutcome;
using walk_test::kEast;
using walk_test::kLengths;
using walk_test::kNorth;
using walk_test::kStart;
using walk_test::kTick;
using walk_test::PathFrom;

constexpr PredictionLimits kLimits{
    .mostWaiting = 4, .mostTicksWaiting = 50, .mostRequestCells = 100, .mostPathCells = 500};

[[nodiscard]] std::vector<GridCell> Straight(GridCell origin, GridStep step, std::size_t cells) {
    return PathFrom(origin, std::vector<GridStep>(cells - 1, step));
}

[[nodiscard]] ServerWalk WholeWalk(const std::vector<GridCell>& path) {
    return {.from = path.front(), .to = path.back()};
}

void Run(PredictedWalk& walk, std::size_t ticks) {
    for (std::size_t tick = 0; tick < ticks; ++tick) {
        static_cast<void>(walk.Advance(kTick));
    }
}

} // namespace

TEST_CASE("[0009-CA-10] everything that happens to a request asks for no memory") {
    // Every path is made before: the longest one that each use allows.
    const std::vector<GridCell> longest = Straight(kStart, kEast, kLimits.mostRequestCells);
    // After three ticks along the first one, they are on the way to its second cell from the start.
    const std::vector<GridCell> turned = Straight({.x = 12, .y = 20}, kNorth, kLimits.mostRequestCells);
    const std::vector<GridCell> tooLong = Straight(kStart, kEast, kLimits.mostRequestCells + 1);
    const std::vector<GridCell> ofServer = Straight({.x = 90, .y = 7}, kNorth, kLimits.mostPathCells);
    PredictedWalk walk(kStart, kLengths, kLimits);

    std::vector<AskOutcome> asked(6);
    std::vector<AnswerOutcome> answered(4);
    TickOutcome gaveUp = TickOutcome::Walked;
    GridCell shortenedAt;
    GridCell afterServer;
    GridCell afterGivingUp;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        // A request, another one that replaces it and the two answers, the last one with an end behind them.
        asked[0] = walk.Ask(longest);
        Run(walk, 3);
        asked[1] = walk.Ask(turned);
        Run(walk, 20);
        answered[0] = walk.Answer(WholeWalk(longest));
        answered[1] = walk.Answer({.from = turned.front(), .to = turned.at(1)});
        Run(walk, 40);
        shortenedAt = walk.Walk().Cell();

        // A walk that nobody asked for, with the longest path, and a correction.
        answered[2] = walk.Answer(WholeWalk(ofServer));
        walk.Obey(WholeWalk(ofServer), ofServer);
        Run(walk, (kLimits.mostPathCells * kLengths.straight / kTick) + 1);
        afterServer = walk.Walk().Cell();
        walk.Place(kStart);

        // As many requests as may wait, one more, and no answer until they give up. Then a refused one.
        for (std::size_t request = 0; request < kLimits.mostWaiting; ++request) {
            asked[2] = walk.Ask(longest);
        }
        asked[3] = walk.Ask(longest);
        Run(walk, kLimits.mostTicksWaiting);
        gaveUp = walk.Advance(kTick);
        afterGivingUp = walk.Walk().Cell();
        asked[4] = walk.Ask(tooLong);

        // And a stop in the middle of a request.
        asked[5] = walk.Ask(longest);
        Run(walk, 5);
        walk.Stop();
        Run(walk, 5);
        answered[3] = walk.Answer(WholeWalk(longest));
        tally = counter.Tally();
    }
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
    // All of it did happen.
    CHECK(asked == std::vector{AskOutcome::Asked, AskOutcome::Asked, AskOutcome::Asked,
                               AskOutcome::TooManyWaiting, AskOutcome::TooLong, AskOutcome::Asked});
    CHECK(answered == std::vector{AnswerOutcome::Confirmed, AnswerOutcome::Shortened, AnswerOutcome::Unasked,
                                  AnswerOutcome::Unasked});
    CHECK(shortenedAt == turned.at(1));
    CHECK(afterServer == ofServer.back());
    CHECK(gaveUp == TickOutcome::GaveUp);
    CHECK(afterGivingUp == kStart);
    CHECK(walk.Counts() == RequestCounts{.asked = 7, .confirmed = 1, .shortened = 1, .unanswered = 4});
}

TEST_CASE("[0009-CA-12] a repeated request asks for no memory, wherever they are") {
    const std::vector<GridCell> longest = Straight(kStart, kEast, kLimits.mostRequestCells);
    const std::vector<GridCell> ahead = Straight({.x = 14, .y = 20}, kNorth, kLimits.mostRequestCells);
    PredictedWalk walk(kStart, kLengths, kLimits);
    std::vector<AskOutcome> repeated(kLimits.mostWaiting + 2);
    GridCell skipped;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        repeated[0] = walk.Repeat(longest);
        Run(walk, 3);
        repeated[1] = walk.Repeat(ahead);
        skipped = walk.Walk().Cell();
        // Past the room of the ones that wait, each time from the start.
        for (std::size_t request = 2; request < repeated.size(); ++request) {
            repeated[request] = walk.Repeat(longest);
            Run(walk, 3);
        }
        tally = counter.Tally();
    }
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
    CHECK(repeated == std::vector(repeated.size(), AskOutcome::Asked));
    CHECK(skipped == ahead.front());
    CHECK(walk.Counts() == RequestCounts{.asked = 6, .unanswered = 4});
}

// The control case: the counter sees what the prediction asks for when it is created.
TEST_CASE("[0009-CA-10] the memory of the prediction is asked for when it is created") {
    AllocationTally tally;
    {
        const AllocationCounter counter;
        const PredictedWalk walk(kStart, kLengths, kLimits);
        tally = counter.Tally();
    }
    CHECK(tally.bytes >=
          (kLimits.mostWaiting * kLimits.mostRequestCells + kLimits.mostPathCells) * sizeof(GridCell));
}
