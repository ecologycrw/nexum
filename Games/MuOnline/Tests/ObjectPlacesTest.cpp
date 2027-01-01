// Where each object of the session is now, for the map tool (CA-15 of slice 9), with nothing of ImGui and
// without the GPU: the places come from the walks of the online client, with events that are written here
// (WalkingWorld.hpp), and are compared, tick by tick and at parts of a tick, with the ones that the numbers
// of the plan give. Then the marks that follow them, and the places without a client, where nobody walks from
// cell to cell. What the panels draw and write of them is in MapWalkTest.cpp.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

#include "WalkTestMap.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using mu::maptool::MapView;
using mu::maptool::ObjectMark;
using mu::maptool::ObjectMarks;
using mu::maptool::ObjectPlace;
using mu::maptool::ObjectPlaces;
using mu::online::OrderOutcome;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using walking_world::After;
using walking_world::MiddleAt;
using walking_world::Moment;
using walking_world::SamePoint;
using walking_world::WalkingWorld;
using walking_world::Way;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr world::ObjectId kOther{0x0201};
// The parts of a tick that the tests look at.
constexpr std::array<float, 4> kParts{0.0F, 0.25F, 0.5F, 0.75F};

// The example of the plan: another player walks from (133, 104) to (134, 101).
constexpr world::Cell kStart{133, 104};
constexpr world::Cell kEnd{134, 101};
[[nodiscard]] Way WayOfThePlan() {
    return {.cells = {{.x = 133, .y = 104}, {.x = 133, .y = 103}, {.x = 133, .y = 102}, {.x = 134, .y = 101}},
            .directions = {1, 1, 2}};
}

// The walk of an object, with the direction 6, which none of its steps has: the server says the one before
// the walk.
[[nodiscard]] world::ObjectStartedWalking Walk(world::ObjectId id, world::Cell from, world::Cell to) {
    return {.id = id, .source = from, .target = to, .rotation = 6};
}

[[nodiscard]] world::HeroLoaded HeroAt(world::Cell cell) {
    world::HeroLoaded hero = world_events::Hero();
    hero.position = cell;
    return hero;
}

[[nodiscard]] ObjectPlace PlaceOf(const ObjectPlaces& places, world::ObjectId id) {
    const std::optional<ObjectPlace> place = places.PlaceOf(id);
    REQUIRE(place.has_value());
    return *place;
}

// Checks the place of whoever is in the tick `tick` of a way, at each part of the tick.
void CheckPlace(ObjectPlaces& places, world::ObjectId id, const Way& way, int tick) {
    const Moment now = After(way, tick);
    for (const float part : kParts) {
        CAPTURE(part);
        places.SetAlpha(part);
        const ObjectPlace place = PlaceOf(places, id);
        CHECK(place.cell == now.cell);
        CHECK(SamePoint(place.middle, MiddleAt(way, tick, part)));
        CHECK(place.goal == (now.walks ? std::optional(way.cells.back()) : std::nullopt));
        CHECK(place.direction == now.direction);
    }
}

// Checks that somebody stands on a cell, exactly in its middle at every part of a tick.
void CheckStands(ObjectPlaces& places, world::ObjectId id, GridCell cell) {
    const Vec2 middle{static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F};
    int away = 0;
    for (int part = 0; part < 100; ++part) {
        places.SetAlpha(static_cast<float>(part) / 100.0F);
        away += PlaceOf(places, id).middle == middle ? 0 : 1;
    }
    CHECK(away == 0);
    const ObjectPlace place = PlaceOf(places, id);
    CHECK(place.cell == cell);
    CHECK_FALSE(place.goal.has_value());
}

// The view of an open map of 256 by 256 cells, at 16 pixels for each one, with the cell (130, 100) in the
// middle, the place (400, 300).
[[nodiscard]] MapView ViewOfTheMap() {
    mu::maptool::AskedMap asked;
    asked.state = mu::maptool::AskedMapState::Open;
    asked.opening = 1;
    asked.grid = walk_test_map::MakeGrid();
    MapView view;
    view.Follow(asked);
    view.SetArea({.corner = {100.0F, 50.0F}, .size = {600.0F, 500.0F}});
    view.SetPixelsPerCell(16.0F);
    view.CenterOn(GridCell{.x = 130, .y = 100});
    return view;
}

} // namespace

TEST_CASE("[0009-CA-15] whoever walks is between the two cells of each step, at every part of a tick, turned "
          "to where the step goes, and stands where the server said") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kOther, "test1Dk", kStart)});
    world.GiveTheMap();
    ObjectPlaces places(world.client.View(), &world.client);
    CheckStands(places, kOther, {.x = 133, .y = 104});

    const Way way = WayOfThePlan();
    for (int tick = 1; tick <= 40; ++tick) {
        CAPTURE(tick);
        if (tick == 1) {
            world.Tick({Walk(kOther, kStart, kEnd)});
        } else {
            world.Tick();
        }
        CheckPlace(places, kOther, way, tick);
        // The steps end in the ticks 9, 17 and 29.
        CHECK(PlaceOf(places, kOther).goal.has_value() == (tick < 29));
        // The two first steps go straight down, and the drawing never moves to the side.
        CHECK((PlaceOf(places, kOther).middle.x == 133.5F) == (tick < 17));
    }
    CheckStands(places, kOther, {.x = 134, .y = 101});
    CHECK(PlaceOf(places, kOther).direction == std::uint8_t{2});
}

TEST_CASE("[0009-CA-15] the character is where its own walk has it, ahead of the server, also before its "
          "object is in view") {
    WalkingWorld world;
    std::optional<std::uint8_t> before;
    // What the server says in the first tick of the walk.
    std::vector<world::WorldEvent> said;
    SUBCASE("with its object in view") {
        world::ObjectEntered hero = Player(kHero, "test0Dk", {100, 100});
        hero.rotation = 7;
        world.Tick({HeroAt({100, 100}), hero});
        before = std::uint8_t{7};
    }
    SUBCASE("before its object is in view, when no order goes yet and only the server has it walk") {
        world.Tick({HeroAt({100, 100})});
        REQUIRE(world.client.View().Find(kHero) == nullptr);
        said = {Walk(kHero, {100, 100}, {104, 101})};
    }
    world.GiveTheMap();
    ObjectPlaces places(world.client.View(), &world.client);
    CheckStands(places, kHero, {.x = 100, .y = 100});
    // Before any step, only the server may have said where it is turned to.
    CHECK(PlaceOf(places, kHero).direction == before);

    if (said.empty()) {
        REQUIRE(world.client.OrderWalk({.x = 104, .y = 101}) == OrderOutcome::Taken);
    }
    const Way way{.cells = {{.x = 100, .y = 100},
                            {.x = 101, .y = 100},
                            {.x = 102, .y = 100},
                            {.x = 103, .y = 100},
                            {.x = 104, .y = 101}},
                  .directions = {3, 3, 3, 4}};
    for (int tick = 1; tick <= 45; ++tick) {
        CAPTURE(tick);
        world.Tick(std::exchange(said, {}));
        CheckPlace(places, kHero, way, tick);
        // The server said nothing yet, or only the walk of an object that is not in view.
        CHECK(world.client.View().HeroState().position == world::Cell{100, 100});
    }
    CheckStands(places, kHero, {.x = 104, .y = 101});
}

TEST_CASE("[0009-CA-15] the character with an order goes to the cell of the order, beyond its last request, "
          "until it is there or the order ends") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kHero, "test0Dk", {100, 100})});
    // A wall around the second target.
    world.GiveTheMap(walk_test_map::MakeGrid({{.left = 109, .right = 111, .top = 119, .bottom = 121}}));
    const ObjectPlaces places(world.client.View(), &world.client);
    const auto goal = [&places] { return PlaceOf(places, kHero).goal; };
    constexpr GridCell kFar{.x = 100, .y = 120};
    REQUIRE(world.client.OrderWalk(kFar) == OrderOutcome::Taken);
    CHECK(goal() == kFar);
    // The first request ends on (100, 113), in the tick 109, where the character waits for the answer.
    world.Tick();
    REQUIRE(world.client.WalkOfHero()->Walk().CellsAhead().back() == GridCell{.x = 100, .y = 113});
    CHECK(goal() == kFar);
    world.Ticks(114);
    CHECK(PlaceOf(places, kHero).cell == GridCell{.x = 100, .y = 113});
    CHECK_FALSE(world.client.WalkOfHero()->Walk().IsWalking());
    CHECK(goal() == kFar);
    world.Tick({world::ObjectStartedWalking{
        .id = kHero, .source = {100, 100}, .target = {100, 113}, .rotation = 1}});
    // The server is on the last of the 13 steps 100 ticks after its answer, and the rest goes then.
    world.Ticks(99);
    CHECK(PlaceOf(places, kHero).cell == GridCell{.x = 100, .y = 113});
    CHECK(goal() == kFar);
    world.Ticks(71);
    // There, before the server answers the last request, whose order still lasts.
    CHECK(PlaceOf(places, kHero).cell == kFar);
    CHECK(world.client.WalkOfHero()->Target() == kFar);
    CHECK_FALSE(goal().has_value());

    // To a wall, the cell of the order is one where the character never is, and the order ends beside it.
    world.Tick({world::ObjectStartedWalking{
        .id = kHero, .source = {100, 113}, .target = {100, 120}, .rotation = 1}});
    // The answer was late, so the server is on the last of the 7 steps only 50 ticks after it.
    world.Ticks(50);
    constexpr GridCell kWall{.x = 110, .y = 120};
    REQUIRE(world.client.OrderWalk(kWall) == OrderOutcome::Taken);
    world.Tick();
    CHECK(goal() == kWall);
    world.Tick({world::ObjectStartedWalking{
        .id = kHero, .source = {100, 120}, .target = {108, 120}, .rotation = 1}});
    world.Ticks(80);
    CHECK(PlaceOf(places, kHero).cell == GridCell{.x = 108, .y = 120});
    CHECK_FALSE(goal().has_value());

    // A walk of the server without an order goes to its own end.
    world.Tick({world::ObjectStartedWalking{
        .id = kHero, .source = {108, 120}, .target = {108, 115}, .rotation = 1}});
    CHECK(goal() == GridCell{.x = 108, .y = 115});
}

TEST_CASE("[0009-CA-15] whoever the server puts on a cell is there at once, without sliding, turned to where "
          "it said, and whoever leaves has no place") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kOther, "test1Dk", kStart)});
    world.GiveTheMap();
    ObjectPlaces places(world.client.View(), &world.client);
    world.Tick({Walk(kOther, kStart, kEnd)});
    world.Ticks(11);
    REQUIRE(PlaceOf(places, kOther).goal.has_value());
    REQUIRE(PlaceOf(places, kOther).direction == std::uint8_t{1});

    world.Tick({world::PositionCorrected{.id = kOther, .position = {120, 90}}});
    CheckStands(places, kOther, {.x = 120, .y = 90});
    CHECK(PlaceOf(places, kOther).direction == std::uint8_t{6});

    world.Tick({world::ObjectLeft{.id = kOther}});
    CHECK_FALSE(places.PlaceOf(kOther).has_value());
}

TEST_CASE(
    "[0009-CA-15] without the map of the character, whoever walks stands at once where the server walks "
    "them") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kOther, "test1Dk", kStart)});
    ObjectPlaces places(world.client.View(), &world.client);
    world.Tick({Walk(kOther, kStart, kEnd)});
    CheckStands(places, kOther, {.x = 134, .y = 101});
    CHECK(PlaceOf(places, kOther).direction == std::uint8_t{6});
}

TEST_CASE(
    "[0010-CA-08] without a client, whoever the server walks stands at once in the last cell, turned to "
    "where it said, also while the client has them on the way") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kOther, "test1Dk", kStart)});
    world.GiveTheMap();
    const ObjectPlaces places(world.client.View(), &world.client);
    ObjectPlaces alone(world.client.View());
    CheckStands(alone, kOther, {.x = 133, .y = 104});
    world.Tick({Walk(kOther, kStart, kEnd)});
    REQUIRE(PlaceOf(places, kOther).cell == GridCell{.x = 133, .y = 103});
    // The same view of the world, with nobody who walks in it.
    CheckStands(alone, kOther, {.x = 134, .y = 101});
    CHECK(PlaceOf(alone, kOther).direction == std::uint8_t{6});
}

TEST_CASE(
    "[0009-CA-15] the mark of whoever walks goes with them between the cells, and is what a click there "
    "finds") {
    WalkingWorld world;
    world.Tick({HeroAt({100, 100}), Player(kOther, "test1Dk", kStart), Monster(kMonster, 14, {130, 100})});
    world.GiveTheMap();
    ObjectPlaces places(world.client.View(), &world.client);
    const MapView view = ViewOfTheMap();
    ObjectMarks marks;
    const Way way = WayOfThePlan();
    for (int tick = 1; tick <= 35; ++tick) {
        CAPTURE(tick);
        if (tick == 1) {
            world.Tick({Walk(kOther, kStart, kEnd)});
        } else {
            world.Tick();
        }
        for (const float part : kParts) {
            CAPTURE(part);
            places.SetAlpha(part);
            marks.Follow(places, view.Size());
            // The character, the other player and the monster.
            REQUIRE(marks.Marks().size() == 3);
            const ObjectMark& mark = marks.Marks()[1];
            REQUIRE(mark.id == kOther);
            CHECK(mark.cell == After(way, tick).cell);
            CHECK(mark.facing ==
                  (tick < 17 ? world::CellStep{.x = 0, .y = -1} : world::CellStep{.x = 1, .y = -1}));
            // The middle of the cell (130, 100) is at (400, 300), and the mark goes 8 pixels from its own.
            const Vec2 middle = MiddleAt(way, tick, part);
            const Vec2 place{400.0F + ((middle.x - 130.5F) * 16.0F), 300.0F - ((middle.y - 100.5F) * 16.0F)};
            CHECK(marks.At(place + Vec2{7.9F, 0.0F}, view) == kOther);
            CHECK(marks.At(place - Vec2{7.9F, 0.0F}, view) == kOther);
            CHECK(marks.At(place + Vec2{0.0F, 7.9F}, view) == kOther);
            CHECK_FALSE(marks.At(place + Vec2{8.1F, 0.0F}, view).has_value());
            CHECK_FALSE(marks.At(place - Vec2{0.0F, 8.1F}, view).has_value());
        }
    }
}
