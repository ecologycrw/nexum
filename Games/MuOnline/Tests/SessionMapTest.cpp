// The map of the session in the map tool (CA-14 of slice 8), with nothing of ImGui and without the GPU: the
// map that opens when the character enters the world or goes to another one, the view that keeps the
// character in its middle, what stops it, and an object that a panel shows. The world is fed with events that
// are written here, and the maps are read from a cache in memory (MapTestCache.hpp). The frames are the ones
// of the tool, without the panels: the tests give the area that the panel of the map would give.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "MapTestCache.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using mu::assets::AttributeGridNumbers;
using mu::maptool::AskedMapState;
using mu::maptool::SessionMap;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using world_events::Hero;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr AttributeGridNumbers kLorencia{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
// A state of a map of the folder 12, and the base grid of the same folder.
constexpr AttributeGridNumbers kState{.folder = 12, .grid = 121};
constexpr AttributeGridNumbers kBase{.folder = 12, .grid = 12};

[[nodiscard]] map_test_cache::CacheFile EmptyMap(AttributeGridNumbers map) {
    return map_test_cache::GridFile(map, 256, 256, std::vector<std::uint8_t>(std::size_t{256} * 256));
}

[[nodiscard]] world::HeroLoaded HeroOn(std::uint16_t map, world::Cell cell) {
    world::HeroLoaded hero = Hero();
    hero.map = map;
    hero.position = cell;
    return hero;
}

struct Tool {
    map_test_cache::OpenCache cache{
        {EmptyMap(kLorencia), EmptyMap(kSecond), EmptyMap(kState), EmptyMap(kBase)}};
    nexum::test_support::MemoryLogSink worldSink;
    nexum::debug::Logger worldLog{worldSink};
    world::WorldView world{worldLog};
    mu::maptool::MapOpening opening{*cache.workers, &cache.vfs, cache.log};
    mu::maptool::MapView view;
    mu::maptool::ObjectPlaces places{world};
    SessionMap session{places, opening, view};

    void Apply(std::initializer_list<world::WorldEvent> events) {
        for (const world::WorldEvent& event : events) {
            world.Apply(event);
        }
    }

    // A frame: the session, and then the panel of the map, which gives its area.
    void Frame() {
        static_cast<void>(cache.workers->Poll());
        session.FollowWorld();
        view.Follow(opening.Asked());
        view.SetArea({.corner = {100.0F, 50.0F}, .size = {600.0F, 500.0F}});
        session.PlaceView();
    }

    // Frames until no map is being read.
    void Settle() {
        Frame();
        cache.PollUntil([this] { return opening.Asked().state != AskedMapState::Reading; });
        Frame();
    }

    void OpenFromTheList(AttributeGridNumbers map) {
        opening.Open(map);
        Settle();
    }

    [[nodiscard]] AttributeGridNumbers Shown() const {
        REQUIRE(opening.Asked().state == AskedMapState::Open);
        return opening.Asked().numbers;
    }

    // The cell in the middle of the area.
    [[nodiscard]] GridCell Middle() const {
        const std::optional<GridCell> cell = view.CellAt(Vec2{400.5F, 299.5F});
        REQUIRE(cell.has_value());
        return *cell;
    }
};

} // namespace

TEST_CASE("[0008-CA-14] nothing opens before the character enters the world, and then its map opens by "
          "itself, near, with it in the middle") {
    Tool tool;
    tool.Frame();
    CHECK(tool.opening.Asked().state == AskedMapState::None);
    CHECK_FALSE(tool.session.ShowsObjects());
    // Objects without the data of the character say nothing of the map.
    tool.Apply({Player(kHero, "test0Dk", {145, 123})});
    tool.Frame();
    CHECK(tool.opening.Asked().state == AskedMapState::None);

    tool.Apply({Hero()});
    tool.Settle();
    CHECK(tool.Shown() == kLorencia);
    CHECK(tool.session.ShowsObjects());
    CHECK(tool.session.FollowsHero());
    CHECK(tool.view.PixelsPerCell() == 16.0F);
    CHECK(tool.Middle() == GridCell{.x = 145, .y = 123});
    // It is opened once.
    CHECK(tool.opening.Asked().opening == 1);
    tool.Settle();
    CHECK(tool.opening.Asked().opening == 1);
}

TEST_CASE("[0008-CA-14] a map that was open already goes near the character when it enters the world, also "
          "after a drag of before the session") {
    Tool tool;
    tool.OpenFromTheList(kLorencia);
    CHECK(tool.view.PixelsPerCell() < 2.0F);
    tool.session.SetFollowsHero(false);
    tool.Apply({Hero()});
    tool.Settle();
    CHECK(tool.opening.Asked().opening == 1);
    CHECK(tool.session.FollowsHero());
    CHECK(tool.view.PixelsPerCell() == 16.0F);
    CHECK(tool.Middle() == GridCell{.x = 145, .y = 123});
}

TEST_CASE("[0008-CA-14] the view follows the character to where it walks and is corrected, keeps the zoom, "
          "and stays when it no longer follows") {
    Tool tool;
    tool.Apply({Hero(), Player(kHero, "test0Dk", {145, 123})});
    tool.Settle();
    tool.view.SetPixelsPerCell(8.0F);
    tool.Apply({world::ObjectStartedWalking{.id = kHero, .source = {145, 123}, .target = {150, 130}}});
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 150, .y = 130});
    CHECK(tool.view.PixelsPerCell() == 8.0F);
    tool.Apply({world::PositionCorrected{.id = kHero, .position = {147, 125}}});
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 147, .y = 125});

    tool.session.SetFollowsHero(false);
    tool.Apply({world::PositionCorrected{.id = kHero, .position = {100, 100}}});
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 147, .y = 125});
    tool.session.SetFollowsHero(true);
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 100, .y = 100});
}

TEST_CASE("[0008-CA-14] another map of the character opens in place of the one before, with it in the "
          "middle, whether the view follows it or not, and always the base grid of the folder") {
    Tool tool;
    tool.Apply({Hero()});
    tool.Settle();
    tool.session.SetFollowsHero(false);
    tool.Apply({HeroOn(1, {20, 30})});
    tool.Settle();
    CHECK(tool.Shown() == kSecond);
    CHECK(tool.Middle() == GridCell{.x = 20, .y = 30});
    CHECK(tool.view.PixelsPerCell() == 16.0F);
    CHECK_FALSE(tool.session.FollowsHero());

    // The map 17 shares the folder 12 with others.
    tool.OpenFromTheList(kState);
    tool.Apply({HeroOn(17, {40, 50})});
    tool.Settle();
    CHECK(tool.Shown() == kBase);
    CHECK(tool.Middle() == GridCell{.x = 40, .y = 50});
}

TEST_CASE("[0008-CA-14] a map of another folder from the list stays open and stops the following, a state of "
          "the map of the character does not, and to follow again brings the map back") {
    Tool tool;
    tool.Apply({HeroOn(17, {40, 50})});
    tool.Settle();
    tool.OpenFromTheList(kState);
    CHECK(tool.Shown() == kState);
    CHECK(tool.session.ShowsObjects());
    CHECK(tool.session.FollowsHero());
    CHECK(tool.Middle() == GridCell{.x = 40, .y = 50});
    CHECK(tool.view.PixelsPerCell() == 16.0F);

    tool.OpenFromTheList(kLorencia);
    CHECK(tool.Shown() == kLorencia);
    CHECK_FALSE(tool.session.ShowsObjects());
    CHECK_FALSE(tool.session.FollowsHero());
    // The map is seen whole, as any other one of the list.
    CHECK(tool.view.PixelsPerCell() < 2.0F);

    tool.session.SetFollowsHero(true);
    tool.Settle();
    CHECK(tool.Shown() == kBase);
    CHECK(tool.session.FollowsHero());
    CHECK(tool.Middle() == GridCell{.x = 40, .y = 50});
    CHECK(tool.view.PixelsPerCell() == 16.0F);
}

TEST_CASE("[0008-CA-14] an object that is shown goes to the middle and stays there, and only the character "
          "goes on being followed") {
    Tool tool;
    tool.Apply({Hero(), Player(kHero, "test0Dk", {145, 123}), Monster(kMonster, 14, {135, 124})});
    tool.Settle();
    tool.session.ShowObject(kHero);
    tool.Frame();
    CHECK(tool.session.FollowsHero());

    tool.session.ShowObject(kMonster);
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 135, .y = 124});
    CHECK_FALSE(tool.session.FollowsHero());
    tool.Apply({world::PositionCorrected{.id = kMonster, .position = {130, 120}}});
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 135, .y = 124});

    // From another map, that of the character comes back, near the object.
    tool.OpenFromTheList(kSecond);
    tool.session.ShowObject(kMonster);
    tool.Settle();
    CHECK(tool.Shown() == kLorencia);
    CHECK(tool.Middle() == GridCell{.x = 130, .y = 120});
    CHECK(tool.view.PixelsPerCell() == 16.0F);

    // One that left in the meantime moves nothing.
    tool.session.ShowObject(kMonster);
    tool.Apply({world::ObjectLeft{.id = kMonster}});
    tool.Frame();
    CHECK(tool.Middle() == GridCell{.x = 130, .y = 120});
}

TEST_CASE("[0008-CA-14] a number of a map that does not exist only asks for a grid that is not there") {
    Tool tool;
    tool.Apply({HeroOn(65535, {255, 255})});
    tool.Settle();
    CHECK(tool.opening.Asked().state == AskedMapState::Refused);
    CHECK(tool.opening.Asked().numbers == AttributeGridNumbers{.folder = 65536, .grid = 65536});
    CHECK(tool.session.ShowsObjects());
}

// It serves CA-12 of slice 9, whose proof is the walk in the window (MapSessionTest.cpp).
TEST_CASE("the grid of the character is the one of its map, only while that one is open") {
    Tool tool;
    const auto isTheOpenOne = [&tool] {
        const auto& grid = tool.opening.Asked().grid;
        return grid.has_value() && tool.session.GridOfHero() == &*grid;
    };
    // Nobody is in the world, also with the map open.
    CHECK(tool.session.GridOfHero() == nullptr);
    tool.OpenFromTheList(kLorencia);
    CHECK(tool.session.GridOfHero() == nullptr);
    tool.Apply({Hero()});
    CHECK(isTheOpenOne());
    tool.Settle();

    // Another map, which is there, and then is being read again.
    tool.OpenFromTheList(kSecond);
    CHECK(tool.session.GridOfHero() == nullptr);
    CHECK_FALSE(tool.session.ShowsMapOfHero());
    tool.opening.Open(kLorencia);
    REQUIRE(tool.opening.Asked().state == AskedMapState::Reading);
    CHECK(tool.session.ShowsMapOfHero());
    CHECK(tool.session.GridOfHero() == nullptr);
    tool.Settle();
    CHECK(isTheOpenOne());

    // The character goes to another map, and the one of before is still open.
    tool.Apply({HeroOn(11, {40, 50})});
    CHECK(tool.session.GridOfHero() == nullptr);
    tool.Settle();
    CHECK(tool.Shown() == kBase);
    CHECK(isTheOpenOne());

    // A state of its map has other cells.
    CHECK(tool.session.ShowsMapOfHero());
    tool.OpenFromTheList(kState);
    CHECK(tool.session.ShowsObjects());
    CHECK_FALSE(tool.session.ShowsMapOfHero());
    CHECK(tool.session.GridOfHero() == nullptr);
}
