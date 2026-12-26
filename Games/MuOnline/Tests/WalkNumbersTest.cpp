// The numbers of the walk of the MU (Mu/Rules/WalkNumbers.hpp): the ones of the search, against the table of
// the knowledge center (docs/specs/protocolo/protocolo-106-3-m2.md, section 8.2), written here apart; and the
// pace, by the ticks in which each step ends, against the examples of the plan of slice 9 ("O ritmo dos
// passos").
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Rules/WalkNumbers.hpp"
#include "Mu/World/Directions.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace {

using nexum::gridrpg::FollowOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::GridWalk;

// The path of these directions, one digit each.
[[nodiscard]] std::vector<GridCell> PathOf(GridCell origin, std::string_view directions) {
    std::vector<GridCell> cells{origin};
    for (const char direction : directions) {
        const mu::world::CellStep step =
            mu::world::kDirectionSteps.at(static_cast<std::size_t>(direction - '0'));
        cells.push_back(cells.back() + GridStep{.x = step.x, .y = step.y});
    }
    return cells;
}

// The tick in which each step of the path ends: the first one after which the position left its cell.
[[nodiscard]] std::vector<int> EndsOf(const std::vector<GridCell>& path) {
    GridWalk walk(path.front(), mu::rules::kStepLengths, path.size());
    REQUIRE(walk.Follow(path) == FollowOutcome::Following);
    std::vector<int> ends;
    std::size_t arrived = 0;
    for (int tick = 1; walk.IsWalking(); ++tick) {
        walk.Advance(mu::rules::kWalkedPerTick);
        // No step is short enough to end in the tick of the one before.
        if (walk.Position().from != path.at(arrived)) {
            ++arrived;
            REQUIRE(walk.Position().from == path.at(arrived));
            ends.push_back(tick);
        }
    }
    CHECK(arrived + 1 == path.size());
    return ends;
}

} // namespace

TEST_CASE("[0009-CA-08] the numbers of the search are the ones of the knowledge center") {
    const nexum::gridrpg::PathRules& rules = mu::rules::kPathRules;
    CHECK(rules.straightCost == 5);
    CHECK(rules.diagonalCost == 7);
    // (the cost + 1) × 3/4, with the neighbor by a corner as the one by a side.
    CHECK(rules.estimate.added == 1);
    CHECK(rules.estimate.numerator == 3);
    CHECK(rules.estimate.denominator == 4);
    CHECK(rules.estimate.cornerCountsAsSide);
    CHECK(rules.neighbors ==
          std::array<GridStep, 8>{{{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}}});
    // No path starts from the column 0 nor from the row 0.
    CHECK(rules.firstOrigin == GridCell{.x = 1, .y = 1});
    CHECK(mu::rules::kMostExaminedForTarget == 500);
    CHECK(mu::rules::kMostExaminedForNearest == 50);
}

TEST_CASE("[0009-CA-11] a request has at most 13 steps, and at most 4 of them wait 10 seconds") {
    CHECK(mu::rules::kMostRequestSteps == 13);
    // The room is for any command, as one of a recording: 15 steps, counting the cell where they start. The
    // requests of the game stay within the 13 (HeroWalkTest.cpp).
    CHECK(mu::rules::kPredictionLimits.mostRequestCells == 16);
    CHECK(mu::rules::kPredictionLimits.mostWaiting == 4);
    // At 25 ticks per second.
    CHECK(mu::rules::kPredictionLimits.mostTicksWaiting == 250);
    // The longest path that the searches give.
    CHECK(mu::rules::kPredictionLimits.mostPathCells == 500);
}

TEST_CASE("[0009-CA-09] each step ends in the tick of the plan") {
    // 13 straight steps, 3 by the corner, and the two and two of the walk V1.
    CHECK(EndsOf(PathOf({.x = 100, .y = 100}, "5555555555555")) ==
          std::vector{9, 17, 25, 34, 42, 50, 59, 67, 75, 84, 92, 100, 109});
    CHECK(EndsOf(PathOf({.x = 100, .y = 100}, "444")) == std::vector{12, 24, 36});
    CHECK(EndsOf(PathOf({.x = 147, .y = 120}, "3344")) == std::vector{9, 17, 29, 41});
}

TEST_CASE("[0009-CA-09] a long walk takes the time of the server, without losing a tick") {
    // A straight step takes 333.3 ms, so 240 of them take 80 s, which are 2000 ticks.
    CHECK(EndsOf(PathOf({.x = 5, .y = 5}, std::string(240, '3'))).back() == 2000);
    // One by the corner takes 471.4 ms, so 240 of them take 113.1 s: 2828.4 ticks.
    CHECK(EndsOf(PathOf({.x = 5, .y = 5}, std::string(240, '4'))).back() == 2829);
}
