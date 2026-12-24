// INV-13: the panel that shows a map (Mu/MapTool/MapPanel.hpp) asks for no memory in a frame in which neither
// the map nor the layers changed, still or with the wheel, a drag, a click and the pointer over the cells,
// with the Inspector of the cell that is chosen or of an object of each kind (CellInspector.hpp and
// ObjectInspector.hpp), with the panels of the list of the maps and of the layers beside it (MapsPanel.hpp
// and LayersPanel.hpp), and with the marks of the objects of a session and their panel (ObjectMarks.hpp and
// AroundPanel.hpp), also in use. It serves CA-16 of slice 8, whose own test measures the whole map tool, with
// a replay.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/Appearance.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Math.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"
#include "WorldEvents.hpp"

namespace {

using map_shell::MapShell;
using nexum::core::Vec2;
using nexum::platform::EventKind;

constexpr mu::assets::AttributeGridNumbers kMap{.folder = 1, .grid = 1};
constexpr int kRounds = 100;

// Fourteen frames of a developer who looks at the map: a click on a cell, the wheel nearer, a drag, and the
// wheel farther.
void UseTheMap(MapShell& tool, Vec2 place) {
    tool.Click(place);
    tool.TurnWheel(place, 6.0F);
    tool.Drag(place, Vec2{place.x + 50.0F, place.y + 30.0F});
    tool.TurnWheel(place, -6.0F);
    tool.Frames(2);
}

// Ten frames of the panels at the left: the list of the maps to its end and back to its start, a click on the
// line of the map that is open, which is not read again, and the pointer over each of three keys.
void UseTheLists(MapShell& tool) {
    const std::optional<Vec2> line = tool.maps->LineMiddle(0);
    REQUIRE(line.has_value());
    tool.TurnWheel(*line, -1000.0F);
    tool.TurnWheel(*line, 1000.0F);
    tool.Click(*line);
    for (const std::size_t key : {std::size_t{0}, mu::maptool::LayersPanel::kGroundLine,
                                  mu::maptool::LayersPanel::kOnlyClientWalksLine}) {
        const auto middles = tool.layers->Middles(key);
        REQUIRE(middles.has_value());
        tool.PointAt(middles->key);
    }
}

// The objects of each kind for the Inspector: the character of the session, with items, a player whose name
// is not UTF-8, a monster whose name is in the data and one whose name is not.
constexpr std::array<mu::world::ObjectId, 4> kObjects{
    {world_events::kHero, {0x0201}, world_events::kMonster, {0x0022}}};

void PutTheObjects(MapShell& tool) {
    mu::characters::Monster monster;
    monster.number = 14;
    // Longer than the text that a string keeps without asking for memory.
    monster.name = "a monster of the test with a long name";
    tool.characters->monsters.push_back(std::move(monster));
    mu::world::ObjectEntered hero = world_events::Player(kObjects[0], "test0Dk", {145, 123});
    hero.appearance.worn.fill({.present = true, .group = 7, .number = 5, .glow = 3, .excellent = true});
    hero.appearance.pet = {.present = true, .group = 13, .number = 37};
    hero.appearance.fenrir = mu::characters::FenrirVariant::Blue;
    mu::world::ObjectEntered walking = world_events::Player(kObjects[1], "Jo\xE3o", {140, 120});
    walking.target = {142, 121};
    tool.Apply({world_events::Hero(), hero, walking, world_events::Monster(kObjects[2], 14, {135, 124}),
                world_events::Monster(kObjects[3], 257, {130, 128})});
}

// Four frames of the Inspector, one for each object.
void LookAtTheObjects(MapShell& tool) {
    for (const mu::world::ObjectId object : kObjects) {
        tool.choice->ChooseObject(object);
        tool.Frame();
    }
}

// More objects than the panel has lines for, some of them on their way, and one outside the map.
void PutTheCrowd(MapShell& tool) {
    constexpr int kCrowd = 200;
    for (int index = 0; index < kCrowd; ++index) {
        const mu::world::ObjectId id{static_cast<std::uint16_t>(0x1000 + index)};
        const mu::world::Cell cell{static_cast<std::uint8_t>(130 + (index % 30)),
                                   static_cast<std::uint8_t>(110 + (index / 30))};
        mu::world::ObjectEntered object = index % 4 == 0
                                              ? world_events::Player(id, "another", cell)
                                              : world_events::Monster(id, index % 2 == 0 ? 14 : 257, cell);
        object.target.x = static_cast<std::uint8_t>(cell.x + (index % 3));
        object.rotation = static_cast<std::uint8_t>(index % 9);
        tool.Apply({object});
    }
    tool.Apply({mu::world::TerrainChanged{.start = {1, 1}, .end = {2, 2}, .attributes = 4}});
}

// Eighteen frames of the panel of the objects and of their marks: the list to its end and back to its start,
// a click on the line of an object, which goes to the middle of the map, one on its mark there, and one on
// the key that follows the character again.
void UseTheSession(MapShell& tool) {
    constexpr mu::world::ObjectId kChosen{0x0201};
    const std::optional<Vec2> line = tool.around->LineMiddle(kChosen);
    REQUIRE(line.has_value());
    tool.TurnWheel(*line, -1000.0F);
    tool.TurnWheel(*line, 1000.0F);
    tool.Click(*line);
    tool.Frame();
    tool.Click(tool.view.MiddleOf({.x = 142, .y = 121}));
    tool.Frames(2);
    const std::optional<Vec2> key = tool.around->FollowKeyMiddle();
    REQUIRE(key.has_value());
    tool.Click(*key);
    tool.Frames(2);
}

[[nodiscard]] map_test_cache::CacheFile LargeMap() {
    std::vector<std::uint8_t> cells(std::size_t{256} * 256);
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
        cells[cell] = static_cast<std::uint8_t>(cell % 128);
    }
    return map_test_cache::GridFile(kMap, 256, 256, std::move(cells));
}

// Uses the tools for some rounds, in which the letters of every text and the lists of ImGui reach their
// largest, and then for as many rounds more, which ask for no memory.
void CheckAsksForNoMemory(const std::function<void()>& use) {
    for (int round = 0; round < kRounds; ++round) {
        use();
    }
    frame_allocations::AllocationTally tally;
    {
        const frame_allocations::AllocationCounter counter;
        for (int round = 0; round < kRounds; ++round) {
            use();
        }
        tally = counter.Tally();
    }
    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes)\n",
                  origins);
}

} // namespace

TEST_CASE("after their first frames, the panel of the map and the Inspector of a cell and of an object ask "
          "for no memory in 1800 frames") {
    MapShell tool({LargeMap()});
    PutTheObjects(tool);
    tool.WaitForTheSession();
    // The whole map, as one of the list opens, where the clicks fall on a cell far from the marks, which have
    // a test of their own.
    tool.session.SetFollowsHero(false);
    tool.view.SetPixelsPerCell(0.0F);
    CheckAsksForNoMemory([&tool] {
        UseTheMap(tool, Vec2{300.0F, 200.0F});
        LookAtTheObjects(tool);
    });
    // The clicks chose a cell, and the objects are all in view.
    tool.Click(Vec2{300.0F, 200.0F});
    CHECK(tool.choice->Cell(tool.opening.Asked()).has_value());
    CHECK(tool.world.Objects().size() == kObjects.size());
}

TEST_CASE("after their first frames, the panels of the map, of the list and of the layers ask for no memory "
          "in 2400 frames") {
    // As many maps as the knowledge center measured in a client, so the list does not fit in its panel.
    constexpr std::uint32_t kMaps = 60;
    std::vector<std::pair<nexum::assets::CacheResultKind, std::string>> maps;
    for (std::uint32_t number = 1; number <= kMaps; ++number) {
        maps.emplace_back(nexum::assets::CacheResultKind::CellField,
                          map_test_cache::PathOf({.folder = number, .grid = number}));
    }
    MapShell tool({map_test_cache::IndexFile(maps), LargeMap()}, map_shell::ListOfMaps::OfTheCache);
    tool.WaitForTheList();
    tool.Open(kMap);
    const std::uint64_t opening = tool.opening.Asked().opening;
    CheckAsksForNoMemory([&tool] {
        UseTheMap(tool, Vec2{900.0F, 400.0F});
        UseTheLists(tool);
    });
    // The same map all along, with the same layers.
    CHECK(tool.opening.Asked().state == mu::maptool::AskedMapState::Open);
    CHECK(tool.opening.Asked().opening == opening);
    CHECK(tool.view.Layers() == mu::maptool::LayersOn{});
}

TEST_CASE("after their first frames, the marks of the objects of a session and their panel ask for no memory "
          "in 1800 frames") {
    map_shell::ServerOfTest server;
    MapShell tool({LargeMap()}, {.server = &server});
    PutTheObjects(tool);
    PutTheCrowd(tool);
    tool.WaitForTheSession();
    REQUIRE(tool.opening.Asked().state == mu::maptool::AskedMapState::Open);
    CheckAsksForNoMemory([&tool] { UseTheSession(tool); });
    // The clicks chose the object, and the view follows the character again.
    CHECK(tool.choice->Object() == mu::world::ObjectId{0x0201});
    CHECK(tool.session.FollowsHero());
    CHECK(tool.around->LinesDrawn() < tool.world.Objects().size());
}
