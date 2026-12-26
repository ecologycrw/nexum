// The path of a click, with the two searches one after the other (Mu/Rules/ClickPath.hpp; CA-08 of slice 9).
//
// The expected paths are the examples of the plan of the slice ("A busca do caminho"), and others worked out
// from the same description by a script apart from this code. WalkTestMap.hpp says how a path is written.
#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <string_view>

#include "Mu/Rules/ClickPath.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "WalkTestMap.hpp"

namespace {

using mu::rules::FindClickPath;
using mu::rules::FindWholePath;
using mu::rules::FindWholePathThroughPeople;
using mu::rules::WalkGround;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::Path;
using nexum::gridrpg::PathOutcome;
using walk_test_map::kSafe;
using walk_test_map::MakeGround;
using walk_test_map::StepsOf;

constexpr GridCell kStart{.x = 100, .y = 100};

// Checks how a click ends and each step of its path, and gives the last cell, or the origin without a path.
GridCell CheckClick(WalkGround& ground, GridCell origin, GridCell target, PathOutcome outcome,
                    std::string_view steps) {
    CAPTURE(origin.x);
    CAPTURE(origin.y);
    const Path path = FindClickPath(ground, origin, target);
    CHECK(path.outcome == outcome);
    CHECK(StepsOf(path.cells) == steps);
    if (path.cells.empty()) {
        return origin;
    }
    CHECK(path.cells.front() == origin);
    return path.cells.back();
}

// The way from kStart to (110, 100): a corridor of one cell, closed on the left, with someone in the middle
// of it. One cell may have a value of its own.
[[nodiscard]] WalkGround Corridor(GridCell cell = kStart, std::uint8_t value = 0) {
    WalkGround ground =
        MakeGround({{.left = 95, .right = 115, .top = 99, .bottom = 99},
                    {.left = 95, .right = 115, .top = 101, .bottom = 101},
                    {.left = 95, .right = 95, .top = 100, .bottom = 100},
                    {.left = cell.x, .right = cell.x, .top = cell.y, .bottom = cell.y, .value = value}});
    ground.people.Mark({.x = 103, .y = 100});
    return ground;
}

} // namespace

TEST_CASE("[0009-CA-08] a click gives the paths of the plan") {
    WalkGround field = MakeGround();
    // The walks V2 and V4 of the knowledge center, which are real requests.
    CheckClick(field, {.x = 145, .y = 123}, {.x = 144, .y = 126}, PathOutcome::Found, "655");
    CheckClick(field, {.x = 133, .y = 104}, {.x = 134, .y = 101}, PathOutcome::Found, "112");
    CheckClick(field, kStart, {.x = 104, .y = 101}, PathOutcome::Found, "3334");

    // The walk V3, around the wall that it had, and the way without it.
    const GridCell besideTheWall{.x = 138, .y = 116};
    WalkGround walled = MakeGround({{.left = 137, .right = 140, .top = 113, .bottom = 115}});
    CheckClick(walled, besideTheWall, {.x = 135, .y = 115}, PathOutcome::Found, "707");
    CheckClick(field, besideTheWall, {.x = 135, .y = 115}, PathOutcome::Found, "077");

    WalkGround crossed = MakeGround({{.left = 102, .right = 102, .top = 98, .bottom = 102}});
    CheckClick(crossed, kStart, {.x = 104, .y = 100}, PathOutcome::Found, "122454");
    WalkGround corner = MakeGround({{.left = 101, .right = 101, .top = 100, .bottom = 100},
                                    {.left = 100, .right = 100, .top = 101, .bottom = 101}});
    CheckClick(corner, kStart, {.x = 101, .y = 101}, PathOutcome::Found, "4");
}

TEST_CASE("[0009-CA-08] a click on someone leads beside them, and no farther") {
    const GridCell target{.x = 105, .y = 100};
    WalkGround ground = MakeGround({}, {target});
    const GridCell beside = CheckClick(ground, kStart, target, PathOutcome::Nearest, "2333");
    CHECK(beside == GridCell{.x = 104, .y = 99});
    CheckClick(ground, beside, target, PathOutcome::NothingNearer, "");
    // Without anyone there, the same click arrives.
    WalkGround field = MakeGround();
    CheckClick(field, kStart, target, PathOutcome::Found, "33333");
}

TEST_CASE("[0009-CA-08] a click in the middle of a block leads to its side, and no farther") {
    const GridCell target{.x = 105, .y = 100};
    WalkGround ground = MakeGround({{.left = 104, .right = 106, .top = 99, .bottom = 101}});
    const GridCell beside = CheckClick(ground, kStart, target, PathOutcome::Nearest, "333");
    CHECK(beside == GridCell{.x = 103, .y = 100});
    CheckClick(ground, beside, target, PathOutcome::NothingNearer, "");
}

TEST_CASE("[0009-CA-08] a click far away takes three paths, one after the other") {
    const GridCell target{.x = 140, .y = 120};
    WalkGround field = MakeGround();
    const GridCell first = CheckClick(field, kStart, target, PathOutcome::Nearest, "33334444");
    CHECK(first == GridCell{.x = 108, .y = 104});
    const GridCell second = CheckClick(field, first, target, PathOutcome::Nearest, "33334444");
    CHECK(second == GridCell{.x = 116, .y = 108});
    CHECK(CheckClick(field, second, target, PathOutcome::Found, "333333333333444444444444") == target);
}

TEST_CASE("[0009-CA-08] a click has no path to the own cell, out of a closed one or from the column 0") {
    WalkGround field = MakeGround();
    CheckClick(field, kStart, kStart, PathOutcome::AlreadyThere, "");
    CheckClick(field, {.x = 0, .y = 100}, {.x = 5, .y = 100}, PathOutcome::OriginRefused, "");
    CheckClick(field, {.x = 100, .y = 0}, {.x = 100, .y = 5}, PathOutcome::OriginRefused, "");
    CheckClick(field, kStart, {.x = 256, .y = 100}, PathOutcome::OutsideGrid, "");
    WalkGround closed = MakeGround({{.left = 99, .right = 101, .top = 99, .bottom = 101},
                                    {.left = 100, .right = 100, .top = 100, .bottom = 100, .value = 0}});
    CheckClick(closed, kStart, {.x = 110, .y = 100}, PathOutcome::NothingNearer, "");
}

TEST_CASE("[0009-CA-08] from or to the safe zone, the second search walks through people") {
    const GridCell target{.x = 110, .y = 100};
    // Someone closes the corridor, and the hero stops before them, also when only they are in the safe zone.
    WalkGround common = Corridor();
    CheckClick(common, kStart, target, PathOutcome::Nearest, "33");
    WalkGround between = Corridor({.x = 103, .y = 100}, kSafe);
    CheckClick(between, kStart, target, PathOutcome::Nearest, "33");

    WalkGround fromSafe = Corridor(kStart, kSafe);
    CheckClick(fromSafe, kStart, target, PathOutcome::Found, "3333333333");
    WalkGround toSafe = Corridor(target, kSafe);
    CheckClick(toSafe, kStart, target, PathOutcome::Found, "3333333333");

    // A blocked target may be in the safe zone too, or not.
    WalkGround toBlocked = Corridor(target, walk_test_map::kWall);
    CheckClick(toBlocked, kStart, target, PathOutcome::Nearest, "33");
    WalkGround toSafeBlocked = Corridor(target, walk_test_map::kWall | kSafe);
    CheckClick(toSafeBlocked, kStart, target, PathOutcome::Nearest, "333333333");

    // With someone on the target too, nobody is walked through.
    fromSafe.people.Mark(target);
    CheckClick(fromSafe, kStart, target, PathOutcome::Nearest, "33");
}

TEST_CASE("[0009-CA-08] a path goes around the cells that only the client lets be walked on") {
    const GridCell target{.x = 104, .y = 100};
    // Common ground and the safe zone do not change the way. The mark of a character, the action and the
    // special height block, as a wall does.
    for (const std::uint8_t value : std::initializer_list<std::uint8_t>{0, 1}) {
        CAPTURE(static_cast<int>(value));
        WalkGround ground =
            MakeGround({{.left = 102, .right = 102, .top = 98, .bottom = 102, .value = value}});
        CheckClick(ground, kStart, target, PathOutcome::Found, "3333");
    }
    for (const std::uint8_t value : std::initializer_list<std::uint8_t>{2, 3, 4, 16, 32, 33, 64}) {
        CAPTURE(static_cast<int>(value));
        WalkGround ground =
            MakeGround({{.left = 102, .right = 102, .top = 98, .bottom = 102, .value = value}});
        CheckClick(ground, kStart, target, PathOutcome::Found, "122454");
        // Nor does the second search end on one.
        const GridCell beside = CheckClick(ground, kStart, {.x = 102, .y = 100}, PathOutcome::Nearest, "2");
        CHECK(beside == GridCell{.x = 101, .y = 99});
    }
}

TEST_CASE("[0009-CA-08] the path of a walk of the server goes to its end, or there is none") {
    const GridCell target{.x = 105, .y = 100};
    WalkGround field = MakeGround();
    CHECK(StepsOf(FindWholePath(field, kStart, target).cells) == "33333");
    WalkGround ground = MakeGround({}, {target});
    const Path refused = FindWholePath(ground, kStart, target);
    CHECK(refused.outcome == PathOutcome::TargetBlocked);
    CHECK(refused.cells.empty());
}

TEST_CASE("[0009-CA-08] the path through people goes over them, and not over the walls") {
    const GridCell target{.x = 104, .y = 100};
    WalkGround ground = MakeGround({}, {{.x = 102, .y = 100}, target});
    CHECK(StepsOf(FindWholePathThroughPeople(ground, kStart, target).cells) == "3333");
    WalkGround walled =
        MakeGround({{.left = 102, .right = 102, .top = 98, .bottom = 102}}, {{.x = 101, .y = 99}});
    CHECK(StepsOf(FindWholePathThroughPeople(walled, kStart, target).cells) == "122454");
    WalkGround blocked = MakeGround({{.left = 104, .right = 104, .top = 100, .bottom = 100}});
    CHECK(FindWholePathThroughPeople(blocked, kStart, target).outcome == PathOutcome::TargetBlocked);
}
