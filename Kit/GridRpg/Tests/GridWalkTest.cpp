// The steps of a path in time (CA-09 of slice 9). The lengths of the steps and what a tick walks come from
// the test, as they come from a game: the kit has none of its own (INV-03). They are not the ones of a game
// either.
//
// The expected places were worked out by a script apart from this code, with fractions: after a number of
// ticks, how far along the whole path someone is. WalkPlaces.hpp says how a place is written.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "WalkPlaces.hpp"

namespace {

using nexum::core::Vec2;
using nexum::gridrpg::FollowOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::GridWalk;
using nexum::gridrpg::PointBetweenTicks;
using nexum::gridrpg::StepLengths;
using nexum::gridrpg::WalkPosition;
using walk_test::kEast;
using walk_test::kLengths;
using walk_test::kNorth;
using walk_test::kNorthEast;
using walk_test::kNorthWest;
using walk_test::kSouth;
using walk_test::kSouthEast;
using walk_test::kSouthWest;
using walk_test::kStart;
using walk_test::kTick;
using walk_test::kWest;
using walk_test::PathFrom;
using walk_test::TextOf;

constexpr std::size_t kRoom = 32;

static_assert(kLengths.AreComplete());
static_assert(!StepLengths{}.AreComplete());
static_assert(!StepLengths{.straight = 7}.AreComplete());
static_assert(!StepLengths{.diagonal = 10}.AreComplete());

[[nodiscard]] GridWalk StandingOnStart() {
    return {kStart, kLengths, kRoom};
}

// Gives the path of the steps, from the cell where they are.
void FollowSteps(GridWalk& walk, const std::vector<GridStep>& steps) {
    REQUIRE(walk.Follow(PathFrom(walk.Cell(), steps)) == FollowOutcome::Following);
}

// Runs one tick for each place and checks where they are after each one, with the cell and the position of
// the tick before.
void CheckTicks(GridWalk& walk, std::initializer_list<std::string_view> places,
                std::uint32_t distance = kTick) {
    int tick = 0;
    for (const std::string_view place : places) {
        ++tick;
        CAPTURE(tick);
        const WalkPosition last = walk.Position();
        walk.Advance(distance);
        CHECK(TextOf(walk.Position()) == place);
        CHECK(walk.PositionBefore() == last);
        CHECK(walk.Cell() == walk.Position().to);
    }
}

// The ticks, counted from now, in which each step ends, until they stand.
[[nodiscard]] std::vector<int> TicksOfTheEnds(GridWalk& walk) {
    constexpr int kTooMany = 1'000;
    std::vector<int> ends;
    GridCell from = walk.Cell();
    for (int tick = 1; walk.IsWalking() && tick < kTooMany; ++tick) {
        walk.Advance(kTick);
        if (walk.Position().from != from) {
            from = walk.Position().from;
            ends.push_back(tick);
        }
    }
    return ends;
}

} // namespace

TEST_CASE("[0009-CA-09] the rest of a straight step goes to the next one") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kEast, kEast});
    // The third step ends with nothing left in the seventh tick, and the fourth one begins there.
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20>12,20 2/7", "11,20>12,20 5/7",
                      "12,20>13,20 1/7", "12,20>13,20 4/7", "13,20>14,20 0/7", "13,20>14,20 3/7",
                      "13,20>14,20 6/7", "14,20", "14,20"});
}

TEST_CASE("[0009-CA-09] a diagonal step has a length of its own") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kNorthEast, kNorthEast, kNorthEast});
    CheckTicks(walk, {"10,20>11,21 3/10", "10,20>11,21 6/10", "10,20>11,21 9/10", "11,21>12,22 2/10",
                      "11,21>12,22 5/10", "11,21>12,22 8/10", "12,22>13,23 1/10", "12,22>13,23 4/10",
                      "12,22>13,23 7/10", "13,23", "13,23"});
}

TEST_CASE("[0009-CA-09] the rest goes from a straight step to a diagonal one") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kNorthEast, kNorthEast});
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20>12,20 2/7", "11,20>12,20 5/7",
                      "12,20>13,21 1/10", "12,20>13,21 4/10", "12,20>13,21 7/10", "13,21>14,22 0/10",
                      "13,21>14,22 3/10", "13,21>14,22 6/10", "13,21>14,22 9/10", "14,22"});
}

TEST_CASE("[0009-CA-09] the rests of a long path add up to the exact tick of each step") {
    GridWalk straight = StandingOnStart();
    FollowSteps(straight, std::vector<GridStep>(20, kEast));
    CHECK(TicksOfTheEnds(straight) ==
          std::vector{3, 5, 7, 10, 12, 14, 17, 19, 21, 24, 26, 28, 31, 33, 35, 38, 40, 42, 45, 47});

    GridWalk diagonal = StandingOnStart();
    FollowSteps(diagonal, std::vector<GridStep>(10, kSouthWest));
    CHECK(TicksOfTheEnds(diagonal) == std::vector{4, 7, 10, 14, 17, 20, 24, 27, 30, 34});
}

TEST_CASE("[0009-CA-09] the direction is the one of the step, in each of the eight") {
    const std::vector<GridStep> steps{kEast, kNorthEast, kNorth, kNorthWest,
                                      kWest, kSouthWest, kSouth, kSouthEast};
    // Around and back to the start: the tick in which each step ends.
    constexpr std::array kEnds{3, 6, 8, 12, 14, 17, 20, 23};
    GridWalk walk = StandingOnStart();
    CHECK(walk.Direction() == std::nullopt);
    FollowSteps(walk, steps);
    std::size_t step = 0;
    for (int tick = 1; tick < kEnds.back(); ++tick) {
        CAPTURE(tick);
        walk.Advance(kTick);
        step += tick == kEnds.at(step) ? 1U : 0U;
        CHECK(walk.Direction() == steps.at(step));
        CHECK(walk.Position().from + steps.at(step) == walk.Position().to);
    }
    // Whoever stopped still has the direction of the last step.
    CheckTicks(walk, {"10,20", "10,20"});
    CHECK(walk.Direction() == kSouthEast);
}

TEST_CASE("[0009-CA-09] a path changes nothing before the next tick") {
    GridWalk walk = StandingOnStart();
    CHECK_FALSE(walk.IsWalking());
    FollowSteps(walk, {kEast, kEast});
    CHECK(walk.IsWalking());
    CHECK(TextOf(walk.Position()) == "10,20");
    CHECK(walk.Cell() == kStart);
    // So another path, or none, still starts from the same cell.
    FollowSteps(walk, {kNorth});
    CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7", "10,21"});
    CHECK_FALSE(walk.IsWalking());

    FollowSteps(walk, {kNorth});
    walk.Stop();
    CHECK_FALSE(walk.IsWalking());
    CheckTicks(walk, {"10,21"});
}

TEST_CASE("[0009-CA-09] a path in two pieces takes the same ticks as in one") {
    // The rest crosses the seam: the first piece ends in the sixth tick, with 1 left.
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kNorthEast, kEast});
    CheckTicks(walk, {"10,20>11,21 3/10", "10,20>11,21 6/10", "10,20>11,21 9/10", "11,21>12,21 2/7",
                      "11,21>12,21 5/7", "12,21"});
    CHECK_FALSE(walk.IsWalking());
    FollowSteps(walk, {kEast, kNorthEast});
    CheckTicks(walk, {"12,21>13,21 4/7", "13,21>14,22 0/10", "13,21>14,22 3/10", "13,21>14,22 6/10",
                      "13,21>14,22 9/10", "14,22"});
}

TEST_CASE("[0009-CA-09] a path that comes later starts with nothing walked") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast});
    // The step ends in the third tick with 2 left, and one tick standing uses them up.
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20", "11,20"});
    FollowSteps(walk, {kEast, kEast});
    CheckTicks(walk, {"11,20>12,20 3/7", "11,20>12,20 6/7", "12,20>13,20 2/7", "12,20>13,20 5/7", "13,20"});
}

TEST_CASE("[0009-CA-09] another path in the middle of a step comes after the end of the step") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kEast});
    CheckTicks(walk, {"10,20>11,20 3/7"});
    // The new path starts from the cell of the step, and the rest of the step goes to it.
    CHECK(walk.Cell() == GridCell{.x = 11, .y = 20});
    FollowSteps(walk, {kNorth, kNorth});
    CHECK(TextOf(walk.Position()) == "10,20>11,20 3/7");
    CHECK(walk.Direction() == kEast);
    CheckTicks(walk, {"10,20>11,20 6/7", "11,20>11,21 2/7", "11,20>11,21 5/7", "11,21>11,22 1/7",
                      "11,21>11,22 4/7", "11,22"});
    CHECK(walk.Direction() == kNorth);
}

TEST_CASE("[0009-CA-09] a path may go back in the middle of a step") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast});
    CheckTicks(walk, {"10,20>11,20 3/7"});
    FollowSteps(walk, {kWest});
    CheckTicks(walk, {"10,20>11,20 6/7", "11,20>10,20 2/7", "11,20>10,20 5/7", "10,20"});
}

TEST_CASE("[0009-CA-09] a stop in the middle of a step lets the step end") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kEast});
    CheckTicks(walk, {"10,20>11,20 3/7"});
    walk.Stop();
    CHECK(walk.IsWalking());
    CheckTicks(walk, {"10,20>11,20 6/7", "11,20", "11,20"});
    CHECK_FALSE(walk.IsWalking());
}

TEST_CASE("[0009-CA-09] someone placed on a cell is there at once, with nothing of the walk") {
    constexpr GridCell kElsewhere{.x = 40, .y = 5};
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kEast});
    CheckTicks(walk, {"10,20>11,20 3/7"});
    walk.Place(kElsewhere);
    CHECK(TextOf(walk.Position()) == "40,5");
    CHECK(TextOf(walk.PositionBefore()) == "40,5");
    CHECK(walk.Cell() == kElsewhere);
    CHECK(walk.Direction() == std::nullopt);
    CHECK_FALSE(walk.IsWalking());
    CheckTicks(walk, {"40,5"});

    // Also what the last tick left: this path ends with 2, which do not go to the one from the new place.
    FollowSteps(walk, {kEast});
    CheckTicks(walk, {"40,5>41,5 3/7", "40,5>41,5 6/7", "41,5"});
    walk.Place(kStart);
    FollowSteps(walk, {kEast});
    CheckTicks(walk, {"10,20>11,20 3/7"});
}

TEST_CASE("[0009-CA-12] someone who skips to a cell ahead is at the start of the step to it") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kNorthEast, kNorth});
    CheckTicks(walk, {"10,20>11,20 3/7"});
    SUBCASE("the next one") {
        walk.SkipTo({.x = 12, .y = 20});
        CHECK(TextOf(walk.Position()) == "11,20>12,20 0/7");
        CHECK(walk.Direction() == kEast);
        CHECK(walk.CellsAhead().size() == 2);
        CheckTicks(walk, {"11,20>12,20 3/7", "11,20>12,20 6/7", "12,20>13,21 2/10"});
    }
    SUBCASE("one by the corner, further on") {
        walk.SkipTo({.x = 13, .y = 21});
        CHECK(TextOf(walk.Position()) == "12,20>13,21 0/10");
        CHECK(walk.Direction() == kNorthEast);
        CheckTicks(walk, {"12,20>13,21 3/10"});
    }
    SUBCASE("the last one") {
        walk.SkipTo({.x = 13, .y = 22});
        CHECK(TextOf(walk.Position()) == "13,21>13,22 0/7");
        CHECK(walk.CellsAhead().empty());
        CheckTicks(walk, {"13,21>13,22 3/7", "13,21>13,22 6/7", "13,22", "13,22"});
    }
    SUBCASE("their own, which changes nothing") {
        walk.SkipTo({.x = 11, .y = 20});
        CHECK(walk.CellsAhead().size() == 3);
        CheckTicks(walk, {"10,20>11,20 6/7", "11,20>12,20 2/7"});
    }
}

TEST_CASE("[0009-CA-12] someone who skips to a cell that is not ahead is placed there") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kEast});
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20>12,20 2/7"});
    GridCell cell;
    SUBCASE("one that they passed") {
        cell = {.x = 11, .y = 20};
    }
    SUBCASE("one far away") {
        cell = {.x = 40, .y = 5};
    }
    SUBCASE("one of the path that a stop took away") {
        walk.Stop();
        cell = {.x = 13, .y = 20};
    }
    walk.SkipTo(cell);
    CHECK(TextOf(walk.Position()) == TextOf(cell));
    CHECK(TextOf(walk.PositionBefore()) == TextOf(cell));
    CHECK_FALSE(walk.IsWalking());
    CHECK_FALSE(walk.Direction().has_value());
}

TEST_CASE("[0009-CA-16] the walk counts each step that begins, and no cell where they are placed") {
    GridWalk walk = StandingOnStart();
    CHECK(walk.StepsBegun() == 0);
    FollowSteps(walk, {kEast, kNorthEast, kNorth, kNorth, kNorth});
    // The first step only begins with the tick.
    CHECK(walk.StepsBegun() == 0);
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7"});
    CHECK(walk.StepsBegun() == 1);
    CheckTicks(walk, {"11,20>12,21 2/10"});
    CHECK(walk.StepsBegun() == 2);
    // The steps up to a cell ahead were walked in another run, and count here too.
    walk.SkipTo({.x = 12, .y = 23});
    CHECK(walk.StepsBegun() == 4);
    // Neither a stop, nor a refused path, nor the ticks standing count.
    walk.Stop();
    CHECK(walk.Follow({}) == FollowOutcome::NoStep);
    CheckTicks(walk, {"12,22>12,23 3/7", "12,22>12,23 6/7", "12,23", "12,23"});
    CHECK(walk.StepsBegun() == 4);
    walk.Place({.x = 40, .y = 5});
    walk.SkipTo(kStart);
    CHECK(walk.StepsBegun() == 4);
    // One tick that ends more than one step counts all of them.
    FollowSteps(walk, {kEast, kEast, kEast});
    walk.Advance(25);
    CHECK(walk.StepsBegun() == 7);
}

TEST_CASE("[0009-CA-09] a tick may end more than one step") {
    constexpr std::uint32_t kFast = 25;
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, {kEast, kEast, kNorthEast, kNorth, kNorth});
    // 7, 7 and 10 of the first tick end three steps, and the second tick ends the path.
    CheckTicks(walk, {"13,21>13,22 1/7", "13,23", "13,23"}, kFast);
    CHECK(walk.Direction() == kNorth);
}

TEST_CASE("[0009-CA-09] the time that no path used is never more than one tick") {
    // Each path has one step of 7, much less than the 25 of a tick. What is left could only grow, tick after
    // tick, if the walk kept all of it.
    constexpr std::uint32_t kFast = 25;
    GridWalk walk = StandingOnStart();
    for (int path = 0; path < 10; ++path) {
        FollowSteps(walk, {kEast});
        walk.Advance(kFast);
        CHECK_FALSE(walk.IsWalking());
    }
    FollowSteps(walk, std::vector<GridStep>(10, kEast));
    // At most two ticks of 25: seven steps of 7, and 1 of the next one.
    CheckTicks(walk, {"27,20>28,20 1/7"}, kFast);
}

TEST_CASE("[0009-CA-09] a refused path says why and changes nothing") {
    constexpr GridCell kNow{.x = 11, .y = 20};
    struct Refusal {
        std::string_view what;
        std::vector<GridCell> cells;
        FollowOutcome outcome;
    };
    const std::vector<Refusal> refusals{
        {.what = "empty", .cells = {}, .outcome = FollowOutcome::NoStep},
        {.what = "only the own cell", .cells = {kNow}, .outcome = FollowOutcome::NoStep},
        {.what = "only another cell", .cells = {{.x = 50, .y = 50}}, .outcome = FollowOutcome::NoStep},
        {.what = "one cell more than the room",
         .cells = PathFrom(kNow, std::vector<GridStep>(kRoom, kEast)),
         .outcome = FollowOutcome::TooLong},
        {.what = "from the cell that the step left",
         .cells = PathFrom(kStart, {kNorth}),
         .outcome = FollowOutcome::OtherOrigin},
        {.what = "the same cell twice", .cells = {kNow, kNow}, .outcome = FollowOutcome::BrokenPath},
        {.what = "two columns away",
         .cells = {kNow, {.x = 12, .y = 20}, {.x = 14, .y = 20}},
         .outcome = FollowOutcome::BrokenPath},
        {.what = "two rows away", .cells = {kNow, {.x = 12, .y = 18}}, .outcome = FollowOutcome::BrokenPath},
    };
    for (const Refusal& refusal : refusals) {
        CAPTURE(refusal.what);
        GridWalk walk = StandingOnStart();
        FollowSteps(walk, {kEast, kNorth});
        walk.Advance(kTick);
        REQUIRE(walk.Cell() == kNow);
        CHECK(walk.Follow(refusal.cells) == refusal.outcome);
        // The walk goes on by the path it had.
        CheckTicks(walk, {"10,20>11,20 6/7", "11,20>11,21 2/7", "11,20>11,21 5/7", "11,21"});
    }
}

TEST_CASE("[0009-CA-09] the first and the last number of a cell are not neighbors") {
    constexpr GridCell kFirst{.x = std::numeric_limits<std::int32_t>::min(), .y = 20};
    constexpr GridCell kLast{.x = std::numeric_limits<std::int32_t>::max(), .y = 20};
    GridWalk walk(kFirst, kLengths, kRoom);
    CHECK(walk.Follow(std::array{kFirst, kLast}) == FollowOutcome::BrokenPath);
    CHECK(walk.Follow(std::array{kFirst, kFirst + kEast}) == FollowOutcome::Following);
}

TEST_CASE("[0009-CA-09] a path may use the whole room") {
    GridWalk walk = StandingOnStart();
    FollowSteps(walk, std::vector<GridStep>(kRoom - 1, kEast));
    CHECK(TicksOfTheEnds(walk).size() == kRoom - 1);
    CHECK(walk.Cell() == GridCell{.x = 41, .y = 20});
}

TEST_CASE("[0009-CA-09] the cells ahead are the ones whose step did not begin") {
    const std::vector<GridCell> path = PathFrom(kStart, {kEast, kNorth, kNorthEast});
    GridWalk walk = StandingOnStart();
    CHECK(walk.CellsAhead().empty());
    REQUIRE(walk.Follow(path) == FollowOutcome::Following);
    // After each tick, the first cell of the path that is still ahead.
    constexpr std::array<std::size_t, 8> kFirstAhead{2, 2, 3, 3, 4, 4, 4, 4};
    CHECK(std::ranges::equal(walk.CellsAhead(), std::span(path).subspan(1)));
    for (const std::size_t first : kFirstAhead) {
        walk.Advance(kTick);
        CHECK(std::ranges::equal(walk.CellsAhead(), std::span(path).subspan(first)));
    }
    CHECK_FALSE(walk.IsWalking());
    // A stop takes them away.
    FollowSteps(walk, {kEast, kEast});
    CHECK(walk.CellsAhead().size() == 2);
    walk.Stop();
    CHECK(walk.CellsAhead().empty());
}

TEST_CASE("[0009-CA-09] the walk keeps its own copy of the path") {
    GridWalk walk = StandingOnStart();
    std::vector<GridCell> cells = PathFrom(kStart, {kEast, kEast});
    REQUIRE(walk.Follow(cells) == FollowOutcome::Following);
    // The cells of a path belong to the search, and the next search changes them.
    cells.assign(cells.size(), GridCell{});
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20>12,20 2/7", "11,20>12,20 5/7", "12,20"});
}

TEST_CASE("[0009-CA-09] the largest lengths and the largest tick fit") {
    constexpr std::uint32_t kMost = std::numeric_limits<std::uint32_t>::max();
    GridWalk walk(kStart, {.straight = kMost, .diagonal = kMost}, kRoom);
    FollowSteps(walk, {kEast, kEast});
    walk.Advance(kMost - 1);
    CHECK(walk.Position().walked == kMost - 1);
    CHECK(walk.Position().from == kStart);
    walk.Advance(kMost);
    CHECK(walk.Position().walked == kMost - 1);
    CHECK(walk.Position().to == GridCell{.x = 12, .y = 20});
    // The end of the path leaves almost a whole tick, which goes to the next one.
    walk.Advance(kMost);
    CHECK_FALSE(walk.IsWalking());
    FollowSteps(walk, {kNorth, kNorth});
    walk.Advance(kMost);
    CHECK(walk.Position().from == GridCell{.x = 12, .y = 21});
    CHECK(walk.Position().walked == kMost - 1);
}

TEST_CASE("[0009-CA-09] the drawing gets a point between the last two ticks") {
    const auto check = [](Vec2 point, float x, float y) {
        CHECK(point.x == doctest::Approx(x));
        CHECK(point.y == doctest::Approx(y));
    };
    // Lengths and a tick whose parts are exact in a fraction of the computer: a quarter of a cell per tick.
    GridWalk walk({.x = 3, .y = 5}, {.straight = 8, .diagonal = 8}, kRoom);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.5F), 3.0F, 5.0F);
    FollowSteps(walk, {kSouthEast, kWest});
    walk.Advance(2);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.0F), 3.0F, 5.0F);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.5F), 3.125F, 4.875F);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 1.0F), 3.25F, 4.75F);
    walk.Advance(2);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.0F), 3.25F, 4.75F);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 1.0F), 3.5F, 4.5F);
    // From one step to the other: from three quarters of the first one to a quarter of the second one.
    walk.Advance(2);
    walk.Advance(4);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.0F), 3.75F, 4.25F);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 0.5F), 3.75F, 4.125F);
    check(PointBetweenTicks(walk.PositionBefore(), walk.Position(), 1.0F), 3.75F, 4.0F);
}

TEST_CASE("[0009-CA-09] the drawing of whoever does not move along an axis is exactly there at every part of "
          "a tick") {
    const auto timesAway = [](const GridWalk& walk, const auto& isThere) {
        int away = 0;
        for (int part = 0; part <= 100; ++part) {
            const float alpha = static_cast<float>(part) / 100.0F;
            away += isThere(PointBetweenTicks(walk.PositionBefore(), walk.Position(), alpha)) ? 0 : 1;
        }
        return away;
    };
    GridWalk walk({.x = 145, .y = 123}, {.straight = 10, .diagonal = 14}, kRoom);
    walk.Advance(3);
    CHECK(timesAway(walk, [](Vec2 point) { return point == Vec2{145.0F, 123.0F}; }) == 0);
    // To the right: only the column moves.
    FollowSteps(walk, {kEast});
    walk.Advance(3);
    walk.Advance(3);
    CHECK(timesAway(walk, [](Vec2 point) { return point.y == 123.0F; }) == 0);
    CHECK(timesAway(walk, [](Vec2 point) { return point.x == 145.0F; }) == 101);
}
