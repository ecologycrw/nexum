// INV-13: the panel that shows a map (Mu/MapTool/MapPanel.hpp) asks for no memory in a frame in which neither
// the map nor the layers changed, still or with the wheel, a drag and the pointer over the cells, alone or
// with the panels of the list of the maps and of the layers beside it (MapsPanel.hpp and LayersPanel.hpp),
// also in use. It serves CA-16 of slice 8, whose own test measures the whole map tool, with a replay.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Math.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"

namespace {

using map_shell::MapShell;
using nexum::core::Vec2;
using nexum::platform::EventKind;

constexpr mu::assets::AttributeGridNumbers kMap{.folder = 1, .grid = 1};
constexpr int kRounds = 100;

// Eleven frames of a developer who looks at the map: the wheel nearer, a drag, and the wheel farther.
void UseTheMap(MapShell& tool, Vec2 place) {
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

TEST_CASE("after its first frames, the panel of the map asks for no memory in 1100 frames") {
    MapShell tool({LargeMap()});
    tool.Open(kMap);
    CheckAsksForNoMemory([&tool] { UseTheMap(tool, Vec2{300.0F, 200.0F}); });
}

TEST_CASE("after their first frames, the panels of the map, of the list and of the layers ask for no memory "
          "in 2100 frames") {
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
