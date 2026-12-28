// The walk ahead of the server (CA-10 of slice 9): one case for each line of the table of the prediction in
// the plan, and the edges between them. The numbers and the cells are not the ones of a game (INV-03).
//
// The expected places were worked out by a script apart from this code, written only from the table.
// WalkPlaces.hpp says how a place is written.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "WalkPlaces.hpp"

namespace {

using nexum::gridrpg::AnswerOutcome;
using nexum::gridrpg::AskOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::PredictedWalk;
using nexum::gridrpg::PredictionLimits;
using nexum::gridrpg::RequestCounts;
using nexum::gridrpg::TickOutcome;
using nexum::gridrpg::WalkPosition;
using walk_test::kEast;
using walk_test::kLengths;
using walk_test::kNorth;
using walk_test::kNorthEast;
using walk_test::kSouth;
using walk_test::kStart;
using walk_test::kTick;
using walk_test::kWest;
using walk_test::PathFrom;
using walk_test::TextOf;

constexpr PredictionLimits kLimits{
    .mostWaiting = 3, .mostTicksWaiting = 30, .mostRequestCells = 9, .mostPathCells = 16};
static_assert(kLimits.AreComplete());
static_assert(!PredictionLimits{}.AreComplete());
static_assert(
    !PredictionLimits{.mostTicksWaiting = 1, .mostRequestCells = 2, .mostPathCells = 2}.AreComplete());
static_assert(!PredictionLimits{.mostWaiting = 1, .mostRequestCells = 2, .mostPathCells = 2}.AreComplete());
static_assert(!PredictionLimits{
    .mostWaiting = 1, .mostTicksWaiting = 1, .mostRequestCells = 1, .mostPathCells = 2}
                   .AreComplete());
static_assert(!PredictionLimits{
    .mostWaiting = 1, .mostTicksWaiting = 1, .mostRequestCells = 3, .mostPathCells = 2}
                   .AreComplete());

// The request of most cases: eight steps, from (10, 20) to (10, 28).
constexpr GridCell kEnd{.x = 10, .y = 28};
constexpr GridCell kEarlierEnd{.x = 10, .y = 25};

[[nodiscard]] std::vector<GridStep> EightSteps() {
    return std::vector<GridStep>(8, kNorth);
}

[[nodiscard]] PredictedWalk StandingOnStart(std::uint32_t mostTicksWaiting = kLimits.mostTicksWaiting) {
    PredictionLimits limits = kLimits;
    limits.mostTicksWaiting = mostTicksWaiting;
    return {kStart, kLengths, limits};
}

// Asks for the path of the steps, from the cell where they are.
void AskSteps(PredictedWalk& walk, const std::vector<GridStep>& steps) {
    REQUIRE(walk.Ask(PathFrom(walk.Walk().Cell(), steps)) == AskOutcome::Asked);
}

// Runs one tick for each place and checks where they are after each one. A place with " gave up" is the one
// of a tick that gave up. In every other tick, they go on from where they were, without a jump.
void CheckTicks(PredictedWalk& walk, std::initializer_list<std::string_view> places) {
    int tick = 0;
    for (const std::string_view place : places) {
        ++tick;
        CAPTURE(tick);
        const WalkPosition last = walk.Walk().Position();
        const TickOutcome outcome = walk.Advance(kTick);
        const bool gaveUp = outcome == TickOutcome::GaveUp;
        CHECK(TextOf(walk.Walk().Position()) + (gaveUp ? " gave up" : "") == place);
        CHECK(walk.Walk().PositionBefore() == (gaveUp ? walk.Walk().Position() : last));
    }
}

// Runs this many ticks, which other cases check, and says where they are after the last one.
[[nodiscard]] std::string PlaceAfter(PredictedWalk& walk, int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
        REQUIRE(walk.Advance(kTick) == TickOutcome::Walked);
    }
    return TextOf(walk.Walk().Position());
}

} // namespace

TEST_CASE("[0009-CA-10] a confirmed request changes nothing in the walk") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    // They walk before any answer.
    CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7"});
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
    CheckTicks(walk,
               {"10,21>10,22 2/7", "10,21>10,22 5/7", "10,22>10,23 1/7", "10,22>10,23 4/7", "10,23>10,24 0/7",
                "10,23>10,24 3/7", "10,23>10,24 6/7", "10,24>10,25 2/7", "10,24>10,25 5/7", "10,25>10,26 1/7",
                "10,25>10,26 4/7", "10,26>10,27 0/7", "10,26>10,27 3/7", "10,26>10,27 6/7", "10,27>10,28 2/7",
                "10,27>10,28 5/7", "10,28", "10,28"});
    CHECK(walk.Counts() == RequestCounts{.asked = 1, .confirmed = 1});
}

TEST_CASE("[0009-CA-10] a request with an earlier end stops there, without a jump") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7", "10,21>10,22 2/7"});
    CHECK(walk.Answer({.from = kStart, .to = kEarlierEnd}) == AnswerOutcome::Shortened);
    CheckTicks(walk,
               {"10,21>10,22 5/7", "10,22>10,23 1/7", "10,22>10,23 4/7", "10,23>10,24 0/7", "10,23>10,24 3/7",
                "10,23>10,24 6/7", "10,24>10,25 2/7", "10,24>10,25 5/7", "10,25", "10,25"});
    CHECK(walk.IsSettled());
    CHECK(walk.Counts() == RequestCounts{.asked = 1, .shortened = 1});
}

TEST_CASE("[0009-CA-10] they walk back to an end that they already passed") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 15) == "10,26>10,27 3/7");
    CHECK(walk.Answer({.from = kStart, .to = kEarlierEnd}) == AnswerOutcome::Shortened);
    // The step that began goes to its end, and then they turn.
    CheckTicks(walk, {"10,26>10,27 6/7", "10,27>10,26 2/7", "10,27>10,26 5/7", "10,26>10,25 1/7",
                      "10,26>10,25 4/7", "10,25", "10,25"});
    // The server goes the whole way to that end, from the answer on: it is on the last step in the tick 10.
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,25", "10,25", "10,25"});
    CHECK(walk.IsSettled());
}

TEST_CASE("[0009-CA-10] an end on the cell of the step only lets the step end") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 10) == "10,24>10,25 2/7");
    CHECK(walk.Answer({.from = kStart, .to = kEarlierEnd}) == AnswerOutcome::Shortened);
    CheckTicks(walk, {"10,24>10,25 5/7", "10,25", "10,25"});
}

TEST_CASE("[0009-CA-10] the way back is the one they came by, also after they arrived") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kEast, kNorthEast, kNorth, kNorth});
    REQUIRE(PlaceAfter(walk, 12) == "12,23");
    CHECK(walk.Answer({.from = kStart, .to = {.x = 11, .y = 20}}) == AnswerOutcome::Shortened);
    CheckTicks(walk, {"12,23>12,22 3/7", "12,23>12,22 6/7", "12,22>12,21 2/7", "12,22>12,21 5/7",
                      "12,21>11,20 1/10", "12,21>11,20 4/10", "12,21>11,20 7/10", "11,20", "11,20"});
}

TEST_CASE("[0009-CA-10] a correction puts them there at once and ends every request") {
    constexpr GridCell kCorrected{.x = 8, .y = 20};
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
    AskSteps(walk, {kEast, kEast});
    walk.Place(kCorrected);
    CHECK(TextOf(walk.Walk().Position()) == "8,20");
    // The drawing does not slide to it.
    CHECK(TextOf(walk.Walk().PositionBefore()) == "8,20");
    CHECK(walk.IsSettled());
    CHECK(walk.Counts() == RequestCounts{.asked = 2, .corrected = 2});
    CheckTicks(walk, {"8,20", "8,20"});
    // None of the two waits any more: their answers are walks that nobody asked for.
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Unasked);
    CHECK(walk.Answer({.from = {.x = 10, .y = 22}, .to = {.x = 12, .y = 22}}) == AnswerOutcome::Unasked);
}

TEST_CASE("[0009-CA-10] a walk that nobody asked for is walked from its first cell to its last") {
    constexpr GridCell kFrom{.x = 8, .y = 20};
    constexpr GridCell kTo{.x = 10, .y = 24};
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
    CHECK(walk.Answer({.from = kFrom, .to = kTo}) == AnswerOutcome::Unasked);
    // Nothing changes before the game has the path.
    CHECK(walk.Counts() == RequestCounts{.asked = 1});
    CheckTicks(walk, {"10,22>10,23 1/7"});

    walk.Obey({.from = kFrom, .to = kTo}, PathFrom(kFrom, {kNorth, kNorth, kNorthEast, kNorthEast}));
    CHECK(TextOf(walk.Walk().Position()) == "8,20");
    CHECK(TextOf(walk.Walk().PositionBefore()) == "8,20");
    CHECK(walk.Counts() == RequestCounts{.asked = 1, .corrected = 1});
    CheckTicks(walk, {"8,20>8,21 3/7", "8,20>8,21 6/7", "8,21>8,22 2/7", "8,21>8,22 5/7", "8,22>9,23 1/10",
                      "8,22>9,23 4/10", "8,22>9,23 7/10", "9,23>10,24 0/10", "9,23>10,24 3/10",
                      "9,23>10,24 6/10", "9,23>10,24 9/10", "10,24", "10,24"});
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Unasked);
}

TEST_CASE("[0009-CA-10] a walk that nobody asked for from their own cell does not jump") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
    const std::vector<GridCell> path = PathFrom({.x = 10, .y = 22}, {kEast, kEast});
    walk.Obey({.from = path.front(), .to = path.back()}, path);
    CheckTicks(walk, {"10,22>11,22 1/7", "10,22>11,22 4/7", "11,22>12,22 0/7", "11,22>12,22 3/7",
                      "11,22>12,22 6/7", "12,22"});
}

TEST_CASE("[0009-CA-10] without a path that serves, they are on the last cell of the walk at once") {
    constexpr GridCell kFrom{.x = 8, .y = 20};
    constexpr GridCell kTo{.x = 8, .y = 23};
    // Along another column and back: one cell more than a path may have.
    std::vector<GridStep> tooLong{kNorthEast};
    tooLong.insert(tooLong.end(), 8, kNorth);
    tooLong.push_back(kWest);
    tooLong.insert(tooLong.end(), 6, kSouth);
    struct Useless {
        std::string_view what;
        std::vector<GridCell> path;
    };
    const std::vector<Useless> paths{
        {.what = "none", .path = {}},
        {.what = "one that ends before", .path = PathFrom(kFrom, {kNorth, kNorth})},
        {.what = "one from another cell", .path = PathFrom(kStart, {kNorth, kNorth, kNorth})},
        {.what = "one with a hole", .path = {kFrom, kTo}},
        {.what = "one with too many cells", .path = PathFrom(kFrom, tooLong)},
    };
    REQUIRE(paths.back().path.size() == kLimits.mostPathCells + 1);
    REQUIRE(paths.back().path.back() == kTo);
    for (const Useless& useless : paths) {
        CAPTURE(useless.what);
        PredictedWalk walk = StandingOnStart();
        AskSteps(walk, EightSteps());
        REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
        walk.Obey({.from = kFrom, .to = kTo}, useless.path);
        CheckTicks(walk, {"8,23", "8,23"});
        CHECK(walk.IsSettled());
        CHECK(walk.Counts() == RequestCounts{.asked = 1, .corrected = 1});
    }
}

TEST_CASE("[0009-CA-10] the answer to a request that was replaced does not change the new path") {
    // The whole path, and one that the server ended on the first cell.
    for (const GridCell to : {kEnd, GridCell{.x = 10, .y = 21}}) {
        CAPTURE(to.y);
        PredictedWalk walk = StandingOnStart();
        AskSteps(walk, EightSteps());
        REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
        AskSteps(walk, {kEast, kEast, kEast});
        CheckTicks(walk, {"10,22>11,22 1/7"});
        CHECK(walk.Answer({.from = kStart, .to = to}) == AnswerOutcome::Confirmed);
        CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 1});
        CheckTicks(walk, {"10,22>11,22 4/7", "11,22>12,22 0/7"});
        CHECK(walk.Answer({.from = {.x = 10, .y = 22}, .to = {.x = 13, .y = 22}}) ==
              AnswerOutcome::Confirmed);
        CheckTicks(walk, {"11,22>12,22 3/7", "11,22>12,22 6/7", "12,22>13,22 2/7", "12,22>13,22 5/7", "13,22",
                          "13,22"});
        CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 2});
    }
}

TEST_CASE("[0009-CA-10] without an answer for too long, they are back on the last confirmed cell") {
    constexpr std::uint32_t kPatience = 8;
    PredictedWalk walk = StandingOnStart(kPatience);
    AskSteps(walk, EightSteps());
    // The request has eight whole ticks, and the next one gives up.
    CheckTicks(walk,
               {"10,20>10,21 3/7", "10,20>10,21 6/7", "10,21>10,22 2/7", "10,21>10,22 5/7", "10,22>10,23 1/7",
                "10,22>10,23 4/7", "10,23>10,24 0/7", "10,23>10,24 3/7", "10,20 gave up", "10,20"});
    CHECK(walk.IsSettled());
    CHECK(walk.Counts() == RequestCounts{.asked = 1, .unanswered = 1});
    // An answer that comes later still is, but as a walk that nobody asked for.
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Unasked);
}

TEST_CASE("[0009-CA-10] an answer in the tick that would give up is still in time") {
    constexpr std::uint32_t kPatience = 8;
    PredictedWalk walk = StandingOnStart(kPatience);
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 8) == "10,23>10,24 3/7");
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
    CheckTicks(walk, {"10,23>10,24 6/7", "10,24>10,25 2/7"});
}

TEST_CASE("[0009-CA-10] the last confirmed cell is the end of the last walk that the server told about") {
    constexpr std::uint32_t kPatience = 8;
    struct Known {
        std::string_view what;
        GridCell cell;
        void (*tell)(PredictedWalk& walk);
    };
    const std::vector<Known> all{
        {.what = "a confirmed request",
         .cell = {.x = 10, .y = 24},
         .tell =
             [](PredictedWalk& walk) {
                 AskSteps(walk, {kNorth, kNorth, kNorth, kNorth});
                 CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 24}}) == AnswerOutcome::Confirmed);
             }},
        {.what = "a request with an earlier end",
         .cell = {.x = 10, .y = 23},
         .tell =
             [](PredictedWalk& walk) {
                 AskSteps(walk, {kNorth, kNorth, kNorth, kNorth});
                 CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 23}}) == AnswerOutcome::Shortened);
             }},
        {.what = "a walk that nobody asked for",
         .cell = {.x = 9, .y = 23},
         .tell =
             [](PredictedWalk& walk) {
                 const std::vector<GridCell> path = PathFrom({.x = 8, .y = 20}, {kNorth, kNorth, kNorthEast});
                 walk.Obey({.from = path.front(), .to = path.back()}, path);
             }},
        {.what = "a correction",
         .cell = {.x = 40, .y = 5},
         .tell = [](PredictedWalk& walk) { walk.Place({.x = 40, .y = 5}); }},
    };
    for (const Known& known : all) {
        CAPTURE(known.what);
        PredictedWalk walk = StandingOnStart(kPatience);
        known.tell(walk);
        REQUIRE(walk.Advance(kTick) == TickOutcome::Walked);
        // A request that the server ignores, from where they are now.
        AskSteps(walk, {kEast, kEast});
        for (std::uint32_t tick = 0; tick < kPatience; ++tick) {
            CHECK(walk.Advance(kTick) == TickOutcome::Walked);
        }
        CHECK(walk.Walk().Cell() != known.cell);
        CheckTicks(walk, {TextOf(known.cell) + " gave up", TextOf(known.cell)});
    }
}

TEST_CASE("[0009-CA-10] the request that waits the longest gives up for all of them") {
    constexpr std::uint32_t kPatience = 8;
    PredictedWalk walk = StandingOnStart(kPatience);
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
    AskSteps(walk, {kEast, kEast, kEast});
    CheckTicks(walk, {"10,22>11,22 1/7", "10,22>11,22 4/7", "11,22>12,22 0/7", "11,22>12,22 3/7",
                      "10,20 gave up", "10,20"});
    CHECK(walk.IsSettled());
    CHECK(walk.Counts() == RequestCounts{.asked = 2, .unanswered = 2});
}

TEST_CASE("[0009-CA-10] each request waits from the tick in which it was asked") {
    constexpr std::uint32_t kPatience = 8;
    PredictedWalk walk = StandingOnStart(kPatience);
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 4) == "10,21>10,22 5/7");
    AskSteps(walk, {kEast, kEast, kEast});
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
    // Four ticks more than the first request had left.
    CheckTicks(walk,
               {"10,22>11,22 1/7", "10,22>11,22 4/7", "11,22>12,22 0/7", "11,22>12,22 3/7", "11,22>12,22 6/7",
                "12,22>13,22 2/7", "12,22>13,22 5/7", "13,22", "10,28 gave up", "10,28"});
    CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 1, .unanswered = 1});
}

TEST_CASE("[0009-CA-10] the next piece of a way waits for the end of the last one and for its answer") {
    // A way of two pieces, (10, 20) to (10, 22) and on to (11, 24), asked for as a game does: in each tick,
    // the answer, the next piece if it may go, and the step. The first piece goes in the first tick and ends
    // in the fifth one. The server walks it from the answer on, and it is on the last step three ticks later.
    struct Order {
        int answeredAt;
        int nextAskedAt;
    };
    for (const Order order :
         {Order{.answeredAt = 2, .nextAskedAt = 6}, Order{.answeredAt = 3, .nextAskedAt = 6},
          Order{.answeredAt = 4, .nextAskedAt = 7}, Order{.answeredAt = 5, .nextAskedAt = 8},
          Order{.answeredAt = 6, .nextAskedAt = 9}, Order{.answeredAt = 7, .nextAskedAt = 10},
          Order{.answeredAt = 12, .nextAskedAt = 15}}) {
        CAPTURE(order.answeredAt);
        PredictedWalk walk = StandingOnStart();
        int askedAt = 0;
        for (int tick = 1; tick <= 20; ++tick) {
            if (tick == order.answeredAt) {
                CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 22}}) == AnswerOutcome::Confirmed);
            }
            if (tick == 1) {
                AskSteps(walk, {kNorth, kNorth});
            } else if (askedAt == 0 && walk.IsSettled()) {
                AskSteps(walk, {kNorth, kNorthEast});
                askedAt = tick;
            }
            REQUIRE(walk.Advance(kTick) == TickOutcome::Walked);
        }
        CHECK(askedAt == order.nextAskedAt);
        CHECK(TextOf(walk.Walk().Position()) == "11,24");
    }
}

TEST_CASE("[0009-CA-10] a piece answered before its end goes on as if the way were one") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth});
    CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7"});
    CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 22}}) == AnswerOutcome::Confirmed);
    // Answered, but not at the end yet.
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,21>10,22 2/7", "10,21>10,22 5/7"});
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,22"});
    CHECK(walk.IsSettled());
    AskSteps(walk, {kNorth, kNorthEast});
    CheckTicks(walk, {"10,22>10,23 4/7", "10,23>11,24 0/10", "10,23>11,24 3/10", "10,23>11,24 6/10",
                      "10,23>11,24 9/10", "11,24"});
}

TEST_CASE("[0009-CA-10] a piece answered after its end lets them stand until the server gets there too") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth});
    CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7", "10,21>10,22 2/7", "10,21>10,22 5/7", "10,22"});
    // At the end, but not answered yet.
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,22", "10,22"});
    CHECK_FALSE(walk.IsSettled());
    CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 22}}) == AnswerOutcome::Confirmed);
    // The server only begins now, and it is on the last step after three ticks.
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,22", "10,22"});
    CHECK_FALSE(walk.IsSettled());
    CheckTicks(walk, {"10,22"});
    CHECK(walk.IsSettled());
    AskSteps(walk, {kNorth, kNorthEast});
    CheckTicks(walk, {"10,22>10,23 3/7", "10,22>10,23 6/7", "10,23>11,24 2/10", "10,23>11,24 5/10",
                      "10,23>11,24 8/10", "11,24"});
}

TEST_CASE("[0009-CA-10] the server is behind while they stand and it may have them on another cell") {
    PredictedWalk walk = StandingOnStart();
    CHECK_FALSE(walk.IsServerBehind());
    AskSteps(walk, {kNorth, kNorthEast, kNorth});
    // On the way, a new target does not wait, with an answer or without it. The walk is 24 long and ends in
    // the tick 8, and the server is on its last step after 17 of it, which are 6 ticks.
    CHECK_FALSE(walk.IsServerBehind());
    CHECK(PlaceAfter(walk, 5) == "10,21>11,22 8/10");
    CHECK(walk.Answer({.from = kStart, .to = {.x = 11, .y = 23}}) == AnswerOutcome::Confirmed);
    CHECK_FALSE(walk.IsServerBehind());
    CHECK(PlaceAfter(walk, 3) == "11,23");
    // At the end, with three of the six ticks gone.
    for (int tick = 4; tick <= 6; ++tick) {
        CAPTURE(tick);
        CHECK(walk.IsServerBehind());
        CHECK_FALSE(walk.IsSettled());
        CHECK(PlaceAfter(walk, 1) == "11,23");
    }
    CHECK_FALSE(walk.IsServerBehind());
    CHECK(walk.IsSettled());

    // One step alone is the last one, so the server has them there as soon as it answers.
    AskSteps(walk, {kNorth});
    CHECK(PlaceAfter(walk, 8) == "11,24");
    CHECK_FALSE(walk.IsServerBehind());
    CHECK_FALSE(walk.IsSettled());
    CHECK(walk.Answer({.from = {.x = 11, .y = 23}, .to = {.x = 11, .y = 24}}) == AnswerOutcome::Confirmed);
    CHECK(walk.IsSettled());
}

TEST_CASE("[0009-CA-10] a late answer with an earlier end counts the way of the server only to that end") {
    // They are on the end of the eight steps, and the server ends on the fifth one: five steps, of which four
    // come before the last, 28 of the way, in 10 ticks. They walk back 21, in 7.
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    CHECK(PlaceAfter(walk, 19) == TextOf(kEnd));
    CHECK(walk.Answer({.from = kStart, .to = kEarlierEnd}) == AnswerOutcome::Shortened);
    CHECK(PlaceAfter(walk, 7) == TextOf(kEarlierEnd));
    CHECK(walk.IsServerBehind());
    CHECK(PlaceAfter(walk, 2) == TextOf(kEarlierEnd));
    CHECK(walk.IsServerBehind());
    CHECK(PlaceAfter(walk, 1) == TextOf(kEarlierEnd));
    CHECK_FALSE(walk.IsServerBehind());

    // An end on the first cell has no step at all.
    PredictedWalk stopped = StandingOnStart();
    AskSteps(stopped, {kNorth});
    CHECK(PlaceAfter(stopped, 3) == "10,21");
    CHECK(stopped.Answer({.from = kStart, .to = kStart}) == AnswerOutcome::Shortened);
    CHECK(PlaceAfter(stopped, 3) == TextOf(kStart));
    CHECK(stopped.IsSettled());
}

TEST_CASE("[0009-CA-10] the answer to a request that was replaced says nothing of where the server ends") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    CHECK(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
    AskSteps(walk, {kEast});
    CHECK(PlaceAfter(walk, 6) == "11,21");
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
    CHECK_FALSE(walk.IsServerBehind());
    CHECK_FALSE(walk.IsSettled());
}

TEST_CASE("[0009-CA-10] when the server says where they are, nobody waits for it") {
    struct Told {
        std::string_view what;
        void (*tell)(PredictedWalk& walk);
    };
    constexpr GridCell kPieceEnd{.x = 10, .y = 23};
    for (const Told& one :
         {Told{.what = "a correction", .tell = [](PredictedWalk& walk) { walk.Place(kStart); }},
          Told{.what = "a walk that nobody asked for",
               .tell = [](PredictedWalk& walk) { walk.Obey({.from = kStart, .to = kStart}, {}); }},
          Told{.what = "the end of the session", .tell = [](PredictedWalk& walk) { walk.Stop(); }}}) {
        CAPTURE(one.what);
        PredictedWalk walk = StandingOnStart();
        AskSteps(walk, {kNorth, kNorth, kNorth});
        CHECK(PlaceAfter(walk, 10) == "10,23");
        CHECK(walk.Answer({.from = kStart, .to = kPieceEnd}) == AnswerOutcome::Confirmed);
        CHECK(walk.IsServerBehind());
        one.tell(walk);
        CHECK_FALSE(walk.IsServerBehind());
        CHECK(walk.IsSettled());
    }

    // A new request forgets the walk before it too.
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth, kNorth});
    CHECK(PlaceAfter(walk, 10) == "10,23");
    CHECK(walk.Answer({.from = kStart, .to = kPieceEnd}) == AnswerOutcome::Confirmed);
    AskSteps(walk, {kNorth});
    CHECK(PlaceAfter(walk, 3) == "10,24");
    CHECK_FALSE(walk.IsServerBehind());
    CHECK(walk.Answer({.from = kPieceEnd, .to = {.x = 10, .y = 24}}) == AnswerOutcome::Confirmed);
    CHECK(walk.IsSettled());
}

TEST_CASE("[0009-CA-10] of two requests that fit an answer, it is the one of the first") {
    constexpr GridCell kNear{.x = 10, .y = 22};
    PredictedWalk walk = StandingOnStart();

    SUBCASE("from the same cell, with the end of the second one on the way of the first") {
        // Two targets in the same tick. The walk to (10, 22) may be the first request, ended earlier, or the
        // whole second one. The first one is answered first.
        AskSteps(walk, EightSteps());
        AskSteps(walk, {kNorth, kNorth});
        CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Confirmed);
        CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 1});
        CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Confirmed);
        CheckTicks(walk, {"10,20>10,21 3/7", "10,20>10,21 6/7", "10,21>10,22 2/7", "10,21>10,22 5/7", "10,22",
                          "10,22"});
    }
    SUBCASE("the same request twice") {
        AskSteps(walk, {kNorth, kNorth});
        AskSteps(walk, {kNorth, kNorth});
        CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Confirmed);
        CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Confirmed);
    }
    SUBCASE("to the same cell, from two cells") {
        AskSteps(walk, {kNorth, kNorth});
        CheckTicks(walk, {"10,20>10,21 3/7"});
        AskSteps(walk, {kNorth});
        // The cell where a walk starts says which one it is.
        CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Confirmed);
        CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 1});
        CHECK(walk.Answer({.from = {.x = 10, .y = 21}, .to = kNear}) == AnswerOutcome::Confirmed);
    }
    CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 2});
    CHECK(walk.Answer({.from = kStart, .to = kNear}) == AnswerOutcome::Unasked);
}

TEST_CASE("[0009-CA-10] the answer to a later request says that the ones before it have none") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
    AskSteps(walk, {kEast});
    AskSteps(walk, {kWest, kWest, kWest});
    // The last one, ended earlier. The two before it do not wait any more.
    CHECK(walk.Answer({.from = {.x = 10, .y = 21}, .to = {.x = 8, .y = 21}}) == AnswerOutcome::Shortened);
    CHECK(walk.Counts() == RequestCounts{.asked = 3, .shortened = 1, .unanswered = 2});
    CheckTicks(walk, {"10,20>10,21 6/7", "10,21>9,21 2/7", "10,21>9,21 5/7", "9,21>8,21 1/7", "9,21>8,21 4/7",
                      "8,21"});
    CHECK(walk.IsSettled());
}

TEST_CASE("[0009-CA-10] a walk is not the answer to a request that it does not fit") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
    // From another cell of the path, to a cell outside it, and both.
    CHECK(walk.Answer({.from = {.x = 10, .y = 21}, .to = kEnd}) == AnswerOutcome::Unasked);
    CHECK(walk.Answer({.from = kStart, .to = {.x = 11, .y = 25}}) == AnswerOutcome::Unasked);
    CHECK(walk.Answer({.from = kEnd, .to = kStart}) == AnswerOutcome::Unasked);
    CHECK(walk.Counts() == RequestCounts{.asked = 1});
    CheckTicks(walk, {"10,20>10,21 6/7"});
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
}

TEST_CASE("[0009-CA-10] a path that comes back by the same cell is confirmed to its end") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kEast, kWest});
    CHECK(walk.Answer({.from = kStart, .to = kStart}) == AnswerOutcome::Confirmed);
    CheckTicks(walk, {"10,20>11,20 3/7", "10,20>11,20 6/7", "11,20>10,20 2/7", "11,20>10,20 5/7", "10,20"});
}

TEST_CASE("[0009-CA-10] a request that cannot be asked says why and changes nothing") {
    struct Refusal {
        std::string_view what;
        std::vector<GridCell> cells;
        AskOutcome outcome;
    };
    constexpr GridCell kNow{.x = 10, .y = 21};
    const std::vector<Refusal> refusals{
        {.what = "one cell more than a request may have",
         .cells = PathFrom(kNow, std::vector<GridStep>(kLimits.mostRequestCells, kEast)),
         .outcome = AskOutcome::TooLong},
        {.what = "no step", .cells = {kNow}, .outcome = AskOutcome::PathRefused},
        {.what = "empty", .cells = {}, .outcome = AskOutcome::PathRefused},
        {.what = "from the cell that the step left",
         .cells = PathFrom(kStart, {kEast}),
         .outcome = AskOutcome::PathRefused},
        {.what = "with a hole", .cells = {kNow, {.x = 12, .y = 21}}, .outcome = AskOutcome::PathRefused},
    };
    for (const Refusal& refusal : refusals) {
        CAPTURE(refusal.what);
        PredictedWalk walk = StandingOnStart();
        AskSteps(walk, {kNorth, kNorth});
        REQUIRE(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
        CHECK(walk.Ask(refusal.cells) == refusal.outcome);
        CHECK(walk.Counts() == RequestCounts{.asked = 1});
        CheckTicks(walk, {"10,20>10,21 6/7", "10,21>10,22 2/7"});
        // The request before it still waits, and it is the only one.
        CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 22}}) == AnswerOutcome::Confirmed);
        // Its end, and the tick in which the server is on its last step too.
        CheckTicks(walk, {"10,21>10,22 5/7", "10,22", "10,22"});
        CHECK(walk.IsSettled());
    }
}

TEST_CASE("[0009-CA-10] with as many requests as may wait, another one waits for an answer") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth});
    REQUIRE(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
    AskSteps(walk, {kEast});
    CHECK(walk.MayAsk());
    AskSteps(walk, {kWest, kWest});
    CHECK_FALSE(walk.MayAsk());
    const std::vector<GridCell> next = PathFrom({.x = 10, .y = 21}, {kSouth});
    CHECK(walk.Ask(next) == AskOutcome::TooManyWaiting);
    CHECK(walk.Counts() == RequestCounts{.asked = 3});
    // The path is still the one of the third.
    CheckTicks(walk, {"10,20>10,21 6/7", "10,21>9,21 2/7"});
    CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 22}}) == AnswerOutcome::Confirmed);
    CHECK(walk.MayAsk());
    AskSteps(walk, {kNorth});
    CheckTicks(walk, {"10,21>9,21 5/7", "9,21>9,22 1/7"});
}

TEST_CASE("[0009-CA-12] a request repeated from their own cell is the same as one asked") {
    PredictedWalk asked = StandingOnStart();
    PredictedWalk repeated = StandingOnStart();
    // In each tick: a path, a new one in the middle of a step, the answer to the first and an earlier end of
    // the second.
    for (int tick = 1; tick <= 30; ++tick) {
        CAPTURE(tick);
        if (tick == 1 || tick == 5) {
            const std::vector<GridCell> cells =
                PathFrom(asked.Walk().Cell(), std::vector<GridStep>(8, tick == 1 ? kNorth : kEast));
            CHECK(asked.Ask(cells) == AskOutcome::Asked);
            CHECK(repeated.Repeat(cells) == AskOutcome::Asked);
        }
        if (tick == 7 || tick == 9) {
            const GridCell from = tick == 7 ? kStart : GridCell{.x = 10, .y = 22};
            const GridCell to = tick == 7 ? kEnd : GridCell{.x = 13, .y = 22};
            CHECK(asked.Answer({.from = from, .to = to}) == repeated.Answer({.from = from, .to = to}));
        }
        CHECK(asked.Advance(kTick) == repeated.Advance(kTick));
        CHECK(TextOf(asked.Walk().Position()) == TextOf(repeated.Walk().Position()));
    }
    CHECK(TextOf(repeated.Walk().Position()) == "13,22");
    CHECK(repeated.Counts() == RequestCounts{.asked = 2, .confirmed = 1, .shortened = 1});
    CHECK(asked.Counts() == repeated.Counts());
}

TEST_CASE("[0009-CA-12] a repeated request finds them a tick late or past it, and they are on its first cell "
          "at once") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, EightSteps());
    GridCell first;
    SUBCASE("late, at the end of the step before") {
        REQUIRE(PlaceAfter(walk, 2) == "10,20>10,21 6/7");
        first = {.x = 10, .y = 22};
        REQUIRE(walk.Repeat(PathFrom(first, {kEast, kEast})) == AskOutcome::Asked);
        CheckTicks(walk, {"10,21>10,22 3/7", "10,21>10,22 6/7", "10,22>11,22 2/7"});
    }
    SUBCASE("past it, at the start of the step after") {
        REQUIRE(PlaceAfter(walk, 3) == "10,21>10,22 2/7");
        first = {.x = 10, .y = 21};
        REQUIRE(walk.Repeat(PathFrom(first, {kEast, kEast})) == AskOutcome::Asked);
        CheckTicks(walk, {"10,21>11,21 3/7", "10,21>11,21 6/7", "11,21>12,21 2/7"});
    }
    // The request before it still gets its answer, which changes nothing, and it gets its own.
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Confirmed);
    const GridCell to{.x = first.x + 1, .y = first.y};
    CHECK(walk.Answer({.from = first, .to = to}) == AnswerOutcome::Shortened);
    while (!walk.IsSettled()) {
        REQUIRE(walk.Advance(kTick) == TickOutcome::Walked);
    }
    CHECK(walk.Walk().Cell() == to);
    CHECK(walk.Counts() == RequestCounts{.asked = 2, .confirmed = 1, .shortened = 1});
}

TEST_CASE("[0009-CA-12] a repeated request does not wait for room: the ones that wait have no answer") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth});
    AskSteps(walk, {kEast});
    // With room for one more, the two still wait.
    REQUIRE(walk.Repeat(PathFrom(kStart, {kWest, kWest})) == AskOutcome::Asked);
    CHECK(walk.Counts() == RequestCounts{.asked = 3});
    CHECK_FALSE(walk.MayAsk());
    REQUIRE(walk.Repeat(PathFrom(kStart, {kSouth})) == AskOutcome::Asked);
    CHECK(walk.Counts() == RequestCounts{.asked = 4, .unanswered = 3});
    CHECK(walk.Answer({.from = kStart, .to = {.x = 11, .y = 20}}) == AnswerOutcome::Unasked);
    CheckTicks(walk, {"10,20>10,19 3/7", "10,20>10,19 6/7", "10,19"});
    CHECK(walk.Answer({.from = kStart, .to = {.x = 10, .y = 19}}) == AnswerOutcome::Confirmed);
    CHECK(walk.IsSettled());
}

TEST_CASE("[0009-CA-12] a path of the wrong size is not repeated, and changes nothing") {
    PredictedWalk walk = StandingOnStart();
    AskSteps(walk, {kNorth, kNorth});
    AskSteps(walk, {kNorth, kNorth});
    AskSteps(walk, {kNorth, kNorth});
    REQUIRE(PlaceAfter(walk, 1) == "10,20>10,21 3/7");
    constexpr GridCell kElsewhere{.x = 40, .y = 5};
    CHECK(walk.Repeat({}) == AskOutcome::PathRefused);
    CHECK(walk.Repeat(std::vector{kElsewhere}) == AskOutcome::PathRefused);
    CHECK(walk.Repeat(PathFrom(kElsewhere, std::vector<GridStep>(kLimits.mostRequestCells, kEast))) ==
          AskOutcome::TooLong);
    CHECK(walk.Counts() == RequestCounts{.asked = 3});
    CheckTicks(walk, {"10,20>10,21 6/7", "10,21>10,22 2/7"});
    // The longest one is.
    CHECK(walk.Repeat(PathFrom(kElsewhere, std::vector<GridStep>(kLimits.mostRequestCells - 1, kEast))) ==
          AskOutcome::Asked);
    // They stand on its first cell at once, and the step begins in the next tick, with nothing of the one
    // that they were in.
    CHECK(TextOf(walk.Walk().Position()) == "40,5");
    CheckTicks(walk, {"40,5>41,5 3/7", "40,5>41,5 6/7", "41,5>42,5 2/7"});
}

TEST_CASE("[0009-CA-10] when nobody will answer any more, they stand at the end of the step") {
    constexpr std::uint32_t kPatience = 8;
    PredictedWalk walk = StandingOnStart(kPatience);
    AskSteps(walk, EightSteps());
    REQUIRE(PlaceAfter(walk, 5) == "10,22>10,23 1/7");
    walk.Stop();
    // The step goes to its end in its own time, and they stay there: no request gives up later.
    CheckTicks(walk, {"10,22>10,23 4/7", "10,23", "10,23", "10,23", "10,23", "10,23"});
    CHECK(walk.IsSettled());
    CHECK(walk.Counts() == RequestCounts{.asked = 1});
    CHECK(walk.Answer({.from = kStart, .to = kEnd}) == AnswerOutcome::Unasked);
}

TEST_CASE("[0009-CA-10] many requests, one after the other, each with its own cells") {
    // With two waiting at a time, the places in the room are used again and again.
    PredictedWalk walk = StandingOnStart();
    std::vector<GridCell> cells = PathFrom(kStart, EightSteps());
    std::vector<GridCell> origins;
    for (std::int32_t request = 0; request < 20; ++request) {
        CAPTURE(request);
        origins.push_back(walk.Walk().Cell());
        cells = PathFrom(origins.back(), std::vector<GridStep>(8, request % 2 == 0 ? kEast : kNorth));
        REQUIRE(walk.Ask(cells) == AskOutcome::Asked);
        // The cells of the caller are not used after this.
        std::ranges::fill(cells, GridCell{});
        REQUIRE(walk.Advance(kLengths.straight) == TickOutcome::Walked);
        if (request > 0) {
            const GridCell from = origins.at(origins.size() - 2);
            const GridCell to = request % 2 == 1 ? GridCell{.x = from.x + 8, .y = from.y}
                                                 : GridCell{.x = from.x, .y = from.y + 8};
            CHECK(walk.Answer({.from = from, .to = to}) == AnswerOutcome::Confirmed);
        }
    }
    CHECK(walk.Counts() == RequestCounts{.asked = 20, .confirmed = 19});
    // The last one, to the north, with an earlier end.
    const GridCell from = origins.back();
    CHECK(walk.Answer({.from = from, .to = {.x = from.x, .y = from.y + 4}}) == AnswerOutcome::Shortened);
    while (!walk.IsSettled()) {
        REQUIRE(walk.Advance(kTick) == TickOutcome::Walked);
    }
    CHECK(walk.Walk().Cell() == GridCell{.x = from.x, .y = from.y + 4});
}
