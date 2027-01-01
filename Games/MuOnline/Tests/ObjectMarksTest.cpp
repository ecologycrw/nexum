// The marks of the objects of the world over the map (CA-14 of slice 8), with nothing of ImGui and without
// the GPU: which objects have one, of which kind and in which cell, with events that are written here; the
// cells and the directions that came from outside and are not good (INV-12); too many objects; and the
// object at a place of the screen. Only the case of the object that walks has a client, without the map, so
// it goes at once where the server walks it; the marks that go from cell to cell are in ObjectPlacesTest.cpp.
// What the panel draws of them is in MapMarksTest.cpp.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using mu::maptool::MapView;
using mu::maptool::MarkKind;
using mu::maptool::ObjectMark;
using mu::maptool::ObjectMarks;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using world_events::Hero;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr world::ObjectId kOther{0x0201};

// The view of a map whose middle, the cell (128, 128) on a map of 256 by 256, is at the place (400, 300), at
// 8 pixels for each cell.
[[nodiscard]] MapView ViewOf(std::uint16_t columns, std::uint16_t rows) {
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(
        columns, rows, std::vector<std::uint8_t>(std::size_t{columns} * rows));
    REQUIRE(grid.has_value());
    mu::maptool::AskedMap asked;
    asked.state = mu::maptool::AskedMapState::Open;
    asked.opening = 1;
    asked.grid = std::move(*grid);
    MapView view;
    view.Follow(asked);
    view.SetArea({.corner = {100.0F, 50.0F}, .size = {600.0F, 500.0F}});
    view.SetPixelsPerCell(8.0F);
    view.CenterOn(GridCell{.x = 128, .y = 128});
    return view;
}

struct World {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    world::WorldView view{log};
    mu::maptool::ObjectPlaces places{view};

    void Apply(std::initializer_list<world::WorldEvent> events) {
        for (const world::WorldEvent& event : events) {
            view.Apply(event);
        }
    }
};

// The mark of an object, which it must have.
[[nodiscard]] ObjectMark MarkOf(const ObjectMarks& marks, world::ObjectId id) {
    for (const ObjectMark& mark : marks.Marks()) {
        if (mark.id == id) {
            return mark;
        }
    }
    FAIL("no mark of the object ", id.value);
    return {};
}

} // namespace

TEST_CASE("[0008-CA-14] each object has the mark of its kind in its cell, those of the players over those of "
          "the monsters and the one of the character over all") {
    const MapView view = ViewOf(256, 256);
    World world;
    ObjectMarks marks;
    marks.Follow(world.places, view.Size());
    CHECK(marks.Marks().empty());

    // Before the data of the character, nobody knows which player it is.
    world.Apply({Monster(kMonster, 14, {135, 124}), Player(kHero, "test0Dk", {145, 123}),
                 Player(kOther, "test1Dk", {140, 120})});
    marks.Follow(world.places, view.Size());
    CHECK(MarkOf(marks, kHero).kind == MarkKind::OtherPlayer);

    world.Apply({Hero()});
    marks.Follow(world.places, view.Size());
    REQUIRE(marks.Marks().size() == 3);
    CHECK(marks.Marks()[0].id == kHero);
    CHECK(marks.Marks()[0].kind == MarkKind::Hero);
    CHECK(marks.Marks()[0].cell == GridCell{.x = 145, .y = 123});
    CHECK(marks.Marks()[1].id == kOther);
    CHECK(marks.Marks()[1].kind == MarkKind::OtherPlayer);
    CHECK(marks.Marks()[1].cell == GridCell{.x = 140, .y = 120});
    CHECK(marks.Marks()[2].id == kMonster);
    CHECK(marks.Marks()[2].kind == MarkKind::NpcOrMonster);
    CHECK(marks.Marks()[2].cell == GridCell{.x = 135, .y = 124});
    CHECK(marks.Marks()[2].facing == world::CellStep{.x = 1, .y = 0});

    marks.Clear();
    CHECK(marks.Marks().empty());
}

TEST_CASE("[0008-CA-14] an object that walks has its mark where it goes, a corrected one is where the server "
          "said, and one that leaves has none") {
    const MapView view = ViewOf(256, 256);
    walking_world::WalkingWorld world;
    const mu::maptool::ObjectPlaces places(world.client.View(), &world.client);
    ObjectMarks marks;
    world.Tick({Monster(kMonster, 14, {135, 124})});
    marks.Follow(places, view.Size());
    CHECK(MarkOf(marks, kMonster).cell == GridCell{.x = 135, .y = 124});

    world.Tick({world::ObjectStartedWalking{
        .id = kMonster, .source = {135, 124}, .target = {137, 125}, .rotation = 6}});
    marks.Follow(places, view.Size());
    CHECK(MarkOf(marks, kMonster).cell == GridCell{.x = 137, .y = 125});
    CHECK(MarkOf(marks, kMonster).middle == Vec2{137.5F, 125.5F});
    // Turned to where the server said, because nobody knows the steps.
    CHECK(MarkOf(marks, kMonster).facing == world::CellStep{.x = -1, .y = 1});

    world.Tick({world::PositionCorrected{.id = kMonster, .position = {136, 124}}});
    marks.Follow(places, view.Size());
    CHECK(MarkOf(marks, kMonster).cell == GridCell{.x = 136, .y = 124});

    world.Tick({world::ObjectLeft{.id = kMonster}});
    marks.Follow(places, view.Size());
    CHECK(marks.Marks().empty());
}

TEST_CASE("[0008-CA-14] the character has a mark before its object comes into view, and only one after it") {
    const MapView view = ViewOf(256, 256);
    World world;
    ObjectMarks marks;
    world.Apply({Hero()});
    marks.Follow(world.places, view.Size());
    REQUIRE(marks.Marks().size() == 1);
    CHECK(marks.Marks()[0].kind == MarkKind::Hero);
    CHECK(marks.Marks()[0].cell == GridCell{.x = 145, .y = 123});
    CHECK_FALSE(marks.Marks()[0].facing.has_value());
    REQUIRE(world.places.PlaceOf(kHero).has_value());
    CHECK(world.places.PlaceOf(kHero)->cell == GridCell{.x = 145, .y = 123});
    CHECK_FALSE(world.places.PlaceOf(kOther).has_value());

    world.Apply({Player(kHero, "test0Dk", {146, 123})});
    marks.Follow(world.places, view.Size());
    REQUIRE(marks.Marks().size() == 1);
    CHECK(marks.Marks()[0].cell == GridCell{.x = 146, .y = 123});
}

TEST_CASE("[0008-CA-14] a cell outside the map has no mark and is counted, whoever walks in from outside has "
          "the mark in the map, and a number that is no direction turns nobody") {
    const MapView view = ViewOf(140, 130);
    World world;
    ObjectMarks marks;
    world::ObjectEntered turned = Monster({0x0025}, 14, {10, 10});
    turned.rotation = 8;
    world::ObjectEntered entering = Monster({0x0026}, 14, {200, 10});
    entering.target = {139, 129};
    world.Apply({Monster({0x0021}, 14, {139, 129}), Monster({0x0022}, 14, {140, 0}),
                 Monster({0x0023}, 14, {0, 130}), Monster({0x0024}, 14, {255, 255}), turned, entering});
    marks.Follow(world.places, view.Size());
    CHECK(marks.Marks().size() == 3);
    CHECK(marks.OutsideTheMap() == 3);
    CHECK(marks.PastTheMost() == 0);
    CHECK_FALSE(MarkOf(marks, {0x0025}).facing.has_value());
    CHECK(MarkOf(marks, {0x0026}).cell == GridCell{.x = 139, .y = 129});

    // The count is of each time, and not of all of them together.
    marks.Follow(world.places, view.Size());
    CHECK(marks.OutsideTheMap() == 3);
}

TEST_CASE("[0008-CA-14] with more objects than there are marks, the character and the players keep theirs") {
    constexpr std::size_t kMonsters = 600;
    const MapView view = ViewOf(256, 256);
    World world;
    for (std::size_t monster = 0; monster < kMonsters; ++monster) {
        world.Apply({Monster(world::ObjectId{static_cast<std::uint16_t>(0x1000 + monster)}, 14, {10, 10})});
    }
    world.Apply({Player(kOther, "test1Dk", {140, 120}), Player(kHero, "test0Dk", {145, 123}), Hero()});
    ObjectMarks marks;
    marks.Follow(world.places, view.Size());
    CHECK(marks.Marks().size() == 512);
    CHECK(marks.PastTheMost() == 90);
    CHECK(marks.OutsideTheMap() == 0);
    CHECK(marks.Marks()[0].id == kHero);
    CHECK(marks.Marks()[1].id == kOther);
}

TEST_CASE(
    "[0008-CA-14] the object at a place is the one with the nearest mark, or, in the same cell, the one "
    "over the other") {
    const MapView view = ViewOf(256, 256);
    World world;
    // The character in the middle, at (400, 300); a monster 16 pixels to the right, and another player and a
    // monster in the same cell, 16 pixels above, as in the examples of the plan.
    world.Apply({Monster(kMonster, 14, {130, 128}), Monster({0x0022}, 14, {128, 130}),
                 Player(kOther, "test1Dk", {128, 130}), Player(kHero, "test0Dk", {128, 128}), Hero()});
    ObjectMarks marks;
    marks.Follow(world.places, view.Size());
    CHECK(marks.At(Vec2{400.5F, 300.5F}, view) == kHero);
    CHECK(marks.At(Vec2{416.5F, 300.5F}, view) == kMonster);
    CHECK(marks.At(Vec2{400.5F, 284.5F}, view) == kOther);
    // Between the two, each one takes the side nearer to it, though the character is over the monster.
    CHECK(marks.At(Vec2{407.0F, 300.0F}, view) == kHero);
    CHECK(marks.At(Vec2{409.0F, 300.0F}, view) == kMonster);
    // The mark of a monster goes 9 pixels from its middle, that of the character, 10, and that of another
    // player, 8.
    CHECK(marks.At(Vec2{424.5F, 300.0F}, view) == kMonster);
    CHECK_FALSE(marks.At(Vec2{425.5F, 300.0F}, view).has_value());
    CHECK(marks.At(Vec2{390.5F, 300.0F}, view) == kHero);
    CHECK_FALSE(marks.At(Vec2{389.5F, 300.0F}, view).has_value());
}
