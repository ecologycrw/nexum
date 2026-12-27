// The walks of the others in view (Mu/Rules/WalksInView.hpp; CA-15 of slice 9): each one goes from the cell
// where the server said that the walk starts to the one where it ends, step by step, in the pace of the hero.
//
// The expected paths and ticks are the example of the plan of the slice ("A resposta do servidor"), and
// others worked out from the same descriptions by a script apart from this code. WalkTestMap.hpp says how a
// path is written.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Rules/ClickPath.hpp"
#include "Mu/Rules/WalkNumbers.hpp"
#include "Mu/Rules/WalksInView.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "WalkTestMap.hpp"

namespace {

using mu::rules::WalkGround;
using mu::rules::WalksInView;
using mu::world::ObjectId;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::GridWalk;
using nexum::gridrpg::WalkPosition;
using walk_test_map::Area;
using walk_test_map::MakeGround;
using walk_test_map::StepsOf;

constexpr ObjectId kPlayer{0x0301};
constexpr ObjectId kMonster{0x0021};
constexpr ObjectId kOther{0x0022};
constexpr GridCell kStart{.x = 100, .y = 100};
// Room for more people than any of these tests has, but the one that passes it.
constexpr std::size_t kRoom = 8;

[[nodiscard]] const GridWalk& WalkOf(const WalksInView& walks, ObjectId id) {
    const GridWalk* const walk = walks.WalkOf(id);
    REQUIRE(walk != nullptr);
    return *walk;
}

[[nodiscard]] GridCell CellOf(const WalksInView& walks, ObjectId id) {
    return WalkOf(walks, id).Cell();
}

[[nodiscard]] bool Stands(const WalksInView& walks, ObjectId id) {
    return !WalkOf(walks, id).IsWalking();
}

void WalkFor(WalksInView& walks, int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
        walks.Advance();
    }
}

// The end of a tick: where everybody is, on the people of the map.
void MarkEverybody(WalksInView& walks, WalkGround& ground) {
    ground.people.Clear();
    walks.MarkOn(ground.people);
}

// What was seen of somebody until they stand: each step, and the tick in which it ended, from 1 on. A cell
// that is not beside the one before gives a "?".
struct Way {
    std::string steps;
    std::vector<int> ends;
    GridCell last;
};

[[nodiscard]] Way WalkToTheEnd(WalksInView& walks, ObjectId id) {
    constexpr int kMostTicks = 1'000;
    std::vector<GridCell> cells{CellOf(walks, id)};
    std::vector<int> ends;
    GridCell left = WalkOf(walks, id).Position().from;
    for (int tick = 1; WalkOf(walks, id).IsWalking(); ++tick) {
        REQUIRE(tick < kMostTicks);
        walks.Advance();
        const WalkPosition& position = WalkOf(walks, id).Position();
        if (position.from != left) {
            left = position.from;
            ends.push_back(tick);
        }
        if (position.to != cells.back()) {
            cells.push_back(position.to);
        }
    }
    return {.steps = StepsOf(cells), .ends = ends, .last = cells.back()};
}

// One person alone on the ground, whom the server walks from kStart to a cell.
[[nodiscard]] Way WayOnGround(WalkGround& ground, GridCell target) {
    WalksInView walks(kRoom);
    walks.Obey(kPlayer, {.from = kStart, .to = target}, &ground);
    return WalkToTheEnd(walks, kPlayer);
}

// A ring one cell wide between the rows 100 and `bottom`, with someone at (102, 100): from kStart to
// (104, 100) there are 4 steps through them, and the way around by the other side.
[[nodiscard]] WalkGround Ring(std::int32_t bottom) {
    WalkGround ground = MakeGround({{.left = 98, .right = 106, .top = 98, .bottom = bottom + 2},
                                    {.left = 100, .right = 104, .top = 100, .bottom = bottom, .value = 0},
                                    {.left = 101, .right = 103, .top = 101, .bottom = bottom - 1}});
    ground.people.Mark({.x = 102, .y = 100});
    return ground;
}

} // namespace

TEST_CASE("[0009-CA-15] another player goes through the cells of the plan, tick by tick") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    CHECK(walks.WalkOf(kPlayer) == nullptr);
    walks.Obey(kPlayer, {.from = {.x = 133, .y = 104}, .to = {.x = 134, .y = 101}}, &field);
    // Nobody moves before the tick.
    CHECK(CellOf(walks, kPlayer) == GridCell{.x = 133, .y = 104});
    CHECK_FALSE(WalkOf(walks, kPlayer).Direction().has_value());

    constexpr GridStep kUp{.x = 0, .y = -1};
    constexpr GridStep kCorner{.x = 1, .y = -1};
    for (int tick = 1; tick <= 60; ++tick) {
        CAPTURE(tick);
        walks.Advance();
        const GridWalk& walk = WalkOf(walks, kPlayer);
        // The three steps end in the ticks 9, 17 and 29, and the cell changes when each one begins.
        WalkPosition expected{.from = {.x = 134, .y = 101}, .to = {.x = 134, .y = 101}};
        const auto walked = static_cast<std::uint32_t>(12'000 * tick);
        if (tick < 9) {
            expected = {.from = {.x = 133, .y = 104},
                        .to = {.x = 133, .y = 103},
                        .walked = walked,
                        .length = 100'000};
        } else if (tick < 17) {
            expected = {.from = {.x = 133, .y = 103},
                        .to = {.x = 133, .y = 102},
                        .walked = walked - 100'000,
                        .length = 100'000};
        } else if (tick < 29) {
            expected = {.from = {.x = 133, .y = 102},
                        .to = {.x = 134, .y = 101},
                        .walked = walked - 200'000,
                        .length = 141'421};
        }
        REQUIRE(walk.Position() == expected);
        REQUIRE(walk.Direction() == (tick < 17 ? kUp : kCorner));
        REQUIRE(walk.IsWalking() == (tick < 29));
    }
}

TEST_CASE("[0009-CA-15] each one in view walks their own way, until they leave") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    walks.Obey(kPlayer, {.from = kStart, .to = {.x = 104, .y = 101}}, &field);
    walks.Obey(kMonster, {.from = {.x = 145, .y = 123}, .to = {.x = 144, .y = 126}}, &field);
    walks.Place(kOther, {.x = 50, .y = 60});
    WalkFor(walks, 10);
    CHECK(CellOf(walks, kPlayer) == GridCell{.x = 102, .y = 100});
    CHECK(CellOf(walks, kMonster) == GridCell{.x = 144, .y = 124});
    CHECK(CellOf(walks, kOther) == GridCell{.x = 50, .y = 60});

    // Somebody who is not here leaves nothing behind.
    walks.Leave(ObjectId{0x7777});
    walks.Leave(kPlayer);
    CHECK(walks.WalkOf(kPlayer) == nullptr);
    // The others go on from where they were: the corner of the monster ends in the tick 12.
    const Way monster = WalkToTheEnd(walks, kMonster);
    CHECK(monster.steps == "55");
    CHECK(monster.ends == std::vector{2, 11, 19});
    CHECK(monster.last == GridCell{.x = 144, .y = 126});
    CHECK(CellOf(walks, kOther) == GridCell{.x = 50, .y = 60});

    // Whoever comes back is where the server says, without anything of the walk of before.
    walks.Place(kPlayer, {.x = 70, .y = 70});
    CHECK(CellOf(walks, kPlayer) == GridCell{.x = 70, .y = 70});
    CHECK(Stands(walks, kPlayer));
    walks.Leave(kOther);
    walks.Leave(kPlayer);
    walks.Leave(kMonster);
    for (const ObjectId id : {kPlayer, kMonster, kOther}) {
        CHECK(walks.WalkOf(id) == nullptr);
    }
    walks.Advance();
}

TEST_CASE("[0009-CA-15] past the room, whoever comes walks too") {
    WalkGround field = MakeGround();
    WalksInView walks(1);
    for (const ObjectId id : {kPlayer, kMonster, kOther}) {
        walks.Obey(id, {.from = {.x = 100, .y = id.value % 200}, .to = {.x = 103, .y = id.value % 200}},
                   &field);
    }
    for (const ObjectId id : {kPlayer, kMonster, kOther}) {
        CAPTURE(id.value);
        CHECK(CellOf(walks, id) == GridCell{.x = 100, .y = id.value % 200});
    }
    WalkFor(walks, 25);
    for (const ObjectId id : {kPlayer, kMonster, kOther}) {
        CAPTURE(id.value);
        CHECK(CellOf(walks, id) == GridCell{.x = 103, .y = id.value % 200});
        CHECK(Stands(walks, id));
    }
}

TEST_CASE("[0009-CA-15] a walk told in the middle of another one starts where the server says") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    walks.Obey(kPlayer, {.from = kStart, .to = {.x = 100, .y = 110}}, &field);
    WalkFor(walks, 10);
    const WalkPosition before = WalkOf(walks, kPlayer).Position();
    REQUIRE(before == WalkPosition{.from = {.x = 100, .y = 101},
                                   .to = {.x = 100, .y = 102},
                                   .walked = 20'000,
                                   .length = 100'000});
    SUBCASE("on the cell where they are, they end the step first") {
        walks.Obey(kPlayer, {.from = {.x = 100, .y = 102}, .to = {.x = 103, .y = 102}}, &field);
        CHECK(WalkOf(walks, kPlayer).Position() == before);
        const Way way = WalkToTheEnd(walks, kPlayer);
        CHECK(way.steps == "333");
        // 80,000 are left of the step, and then 3 of 100,000.
        CHECK(way.ends == std::vector{7, 15, 24, 32});
        CHECK(way.last == GridCell{.x = 103, .y = 102});
    }
    SUBCASE("on a cell of the way ahead, they skip to the step that goes to it") {
        walks.Obey(kPlayer, {.from = {.x = 100, .y = 104}, .to = {.x = 102, .y = 104}}, &field);
        CHECK(WalkOf(walks, kPlayer).Position() ==
              WalkPosition{
                  .from = {.x = 100, .y = 103}, .to = {.x = 100, .y = 104}, .walked = 0, .length = 100'000});
        CHECK(WalkToTheEnd(walks, kPlayer).steps == "33");
    }
    SUBCASE("on a cell that they already left, they are back on it") {
        walks.Obey(kPlayer, {.from = {.x = 100, .y = 101}, .to = {.x = 100, .y = 104}}, &field);
        CHECK(CellOf(walks, kPlayer) == GridCell{.x = 100, .y = 101});
        const Way way = WalkToTheEnd(walks, kPlayer);
        CHECK(way.steps == "555");
        CHECK(way.ends == std::vector{9, 17, 25});
    }
    SUBCASE("on a cell far from the way") {
        walks.Obey(kPlayer, {.from = {.x = 90, .y = 90}, .to = {.x = 92, .y = 90}}, &field);
        CHECK(CellOf(walks, kPlayer) == GridCell{.x = 90, .y = 90});
        CHECK(WalkToTheEnd(walks, kPlayer).steps == "33");
    }
}

TEST_CASE("[0009-CA-15] whoever the server puts on a cell stands there at once") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    walks.Obey(kPlayer, {.from = kStart, .to = {.x = 100, .y = 110}}, &field);
    WalkFor(walks, 10);
    GridCell cell{.x = 98, .y = 100};
    SUBCASE("on another cell") {
        walks.Place(kPlayer, cell);
    }
    SUBCASE("on the cell where their step ends") {
        cell = {.x = 100, .y = 102};
        walks.Place(kPlayer, cell);
    }
    SUBCASE("by a walk that starts and ends on the same cell") {
        walks.Obey(kPlayer, {.from = cell, .to = cell}, &field);
    }
    for (int tick = 0; tick < 20; ++tick) {
        CHECK(WalkOf(walks, kPlayer).Position() == WalkPosition{.from = cell, .to = cell});
        CHECK(Stands(walks, kPlayer));
        walks.Advance();
    }
}

TEST_CASE("[0009-CA-15] a walk goes around the walls and the people, and through them when there is no other "
          "way") {
    const GridCell target{.x = 104, .y = 100};
    WalkGround field = MakeGround();
    CHECK(WayOnGround(field, target).steps == "3333");
    WalkGround walled = MakeGround({{.left = 102, .right = 102, .top = 98, .bottom = 102}});
    CHECK(WayOnGround(walled, target).steps == "122454");
    WalkGround occupied = MakeGround({}, {{.x = 102, .y = 100}});
    CHECK(WayOnGround(occupied, target).steps == "2334");

    // The server does not ask who is on a cell: they still arrive, step by step.
    WalkGround taken = MakeGround({}, {target});
    const Way toSomeone = WayOnGround(taken, target);
    CHECK(toSomeone.steps == "3333");
    CHECK(toSomeone.ends == std::vector{9, 17, 25, 34});
    CHECK(toSomeone.last == target);
    // The way around of 32 steps is short enough, and the one of 34 is not.
    WalkGround shortRing = Ring(115);
    CHECK(WayOnGround(shortRing, target).steps == "55555555555555433211111111111111");
    WalkGround longRing = Ring(116);
    CHECK(WayOnGround(longRing, target).steps == "3333");
}

TEST_CASE("[0009-CA-15] nobody is in their own way, and whoever is on the same cell is") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    // The client has them a cell ahead of where the server starts the next walk.
    const GridCell ahead{.x = 100, .y = 102};
    walks.Place(kPlayer, ahead);
    std::string steps = "5555";
    SUBCASE("alone") {}
    SUBCASE("with someone else on the cell") {
        walks.Place(kMonster, ahead);
        steps = "6554";
    }
    SUBCASE("with someone else who left it") {
        walks.Place(kMonster, ahead);
        MarkEverybody(walks, field);
        walks.Leave(kMonster);
    }
    MarkEverybody(walks, field);
    walks.Obey(kPlayer, {.from = {.x = 100, .y = 101}, .to = {.x = 100, .y = 105}}, &field);
    // Their mark is where it was until the end of the tick, for whoever looks for a way after them.
    CHECK(field.people.IsOccupied(ahead));
    CHECK(WalkToTheEnd(walks, kPlayer).steps == steps);
}

TEST_CASE("[0009-CA-15] whoever takes the place of someone who left does not take their mark") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    const GridCell cell{.x = 102, .y = 100};
    walks.Place(kPlayer, cell);
    walks.Place(kMonster, cell);
    MarkEverybody(walks, field);
    walks.Leave(kMonster);
    MarkEverybody(walks, field);
    // Only the player is on the cell, and the newcomer goes around them.
    walks.Obey(kOther, {.from = kStart, .to = {.x = 104, .y = 100}}, &field);
    CHECK(WalkToTheEnd(walks, kOther).steps == "2334");
}

TEST_CASE("[0009-CA-15] whoever takes the place of someone who left in the middle of a way starts anew") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    walks.Obey(kPlayer, {.from = kStart, .to = {.x = 100, .y = 110}}, &field);
    WalkFor(walks, 5);
    walks.Leave(kPlayer);
    // The new one starts on a cell of that way, but never walked it.
    const GridCell cell{.x = 100, .y = 104};
    walks.Obey(kMonster, {.from = cell, .to = {.x = 100, .y = 106}}, &field);
    CHECK(WalkOf(walks, kMonster).Position() == WalkPosition{.from = cell, .to = cell});
    CHECK_FALSE(WalkOf(walks, kMonster).Direction().has_value());
    CHECK(WalkToTheEnd(walks, kMonster).ends == std::vector{9, 17});
}

TEST_CASE("[0009-CA-15] the mark of each one is on the cell where they are now") {
    WalkGround field = MakeGround();
    WalksInView walks(kRoom);
    const GridCell target{.x = 104, .y = 100};
    walks.Obey(kPlayer, {.from = kStart, .to = target}, &field);
    walks.Place(kMonster, {.x = 50, .y = 60});
    const auto marked = [&field] {
        std::vector<GridCell> cells;
        for (std::int32_t y = 0; y < 256; ++y) {
            for (std::int32_t x = 0; x < 256; ++x) {
                if (field.people.IsOccupied({.x = x, .y = y})) {
                    cells.push_back({.x = x, .y = y});
                }
            }
        }
        return cells;
    };
    const GridCell monster{.x = 50, .y = 60};
    MarkEverybody(walks, field);
    CHECK(marked() == std::vector{monster, kStart});
    // The first step ends in the tick 9, and the cell is already the one where the second ends.
    WalkFor(walks, 9);
    MarkEverybody(walks, field);
    CHECK(marked() == std::vector{monster, GridCell{.x = 102, .y = 100}});
    WalkFor(walks, 40);
    walks.Leave(kMonster);
    MarkEverybody(walks, field);
    CHECK(marked() == std::vector{target});
}

TEST_CASE("[0009-CA-15] without a way that the client can tell, they are on the last cell at once") {
    struct Told {
        std::string_view what;
        GridCell from;
        GridCell to;
        std::vector<Area> areas{};
        bool hasMap = true;
    };
    const std::vector<Told> told{
        {.what = "without the map", .from = kStart, .to = {.x = 100, .y = 104}, .hasMap = false},
        {.what = "to a cell outside the map", .from = kStart, .to = {.x = 120, .y = 100}},
        {.what = "from a cell outside the map", .from = {.x = 100, .y = 110}, .to = {.x = 100, .y = 104}},
        {.what = "to a wall",
         .from = kStart,
         .to = {.x = 100, .y = 104},
         .areas = {{.left = 100, .right = 100, .top = 104, .bottom = 104}}},
        {.what = "to a closed cell",
         .from = kStart,
         .to = {.x = 100, .y = 104},
         .areas = {{.left = 99, .right = 101, .top = 103, .bottom = 105},
                   {.left = 100, .right = 100, .top = 104, .bottom = 104, .value = 0}}},
        {.what = "to a cell 33 steps away", .from = {.x = 100, .y = 10}, .to = {.x = 100, .y = 43}},
    };
    for (const Told& one : told) {
        CAPTURE(one.what);
        const nexum::gridrpg::GridSize size{.columns = 120, .rows = 110};
        std::vector<std::uint8_t> values(size.CellCount());
        for (const Area& area : one.areas) {
            for (std::int32_t y = area.top; y <= area.bottom; ++y) {
                for (std::int32_t x = area.left; x <= area.right; ++x) {
                    values.at(size.PlaceOf({.x = x, .y = y})) = area.value;
                }
            }
        }
        WalkGround ground = walk_test_map::GroundOf(size, values);
        WalksInView walks(kRoom);
        // On a walk before, so that something would be left of it.
        walks.Obey(kPlayer, {.from = kStart, .to = {.x = 95, .y = 100}}, &ground);
        WalkFor(walks, 3);
        REQUIRE_FALSE(Stands(walks, kPlayer));
        walks.Obey(kPlayer, {.from = one.from, .to = one.to}, one.hasMap ? &ground : nullptr);
        CHECK(WalkOf(walks, kPlayer).Position() == WalkPosition{.from = one.to, .to = one.to});
        WalkFor(walks, 3);
        CHECK(CellOf(walks, kPlayer) == one.to);
        CHECK(Stands(walks, kPlayer));
    }

    // One step less, and they walk all of it.
    WalkGround field = MakeGround();
    const Way way = WayOnGround(field, {.x = 100, .y = 132});
    CHECK(way.steps == std::string(32, '5'));
    REQUIRE(way.ends.size() == 32);
    CHECK(way.ends.back() == 267);
}

TEST_CASE("[0009-CA-15] the way of somebody else has room for twice the steps of a walk of the server") {
    // 16 steps at a time on the server, and the cell where the way starts.
    CHECK(mu::rules::kMostPathCellsOfOthers == 33);
}
