// INV-13: the panel that shows a map (Mu/MapTool/MapPanel.hpp) asks for no memory in a frame in which neither
// the map nor the layers changed, still or with the wheel, a drag and the pointer over the cells. It serves
// CA-16 of slice 8, whose own test measures the whole map tool, with a replay.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/Assets/CacheNames.hpp"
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

} // namespace

TEST_CASE("after its first frames, the panel of the map asks for no memory in 1100 frames") {
    std::vector<std::uint8_t> cells(std::size_t{256} * 256);
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
        cells[cell] = static_cast<std::uint8_t>(cell % 128);
    }
    MapShell tool({map_test_cache::GridFile(kMap, 256, 256, std::move(cells))});
    tool.Open(kMap);
    const Vec2 place{300.0F, 200.0F};
    // The letters of every text and the lists of ImGui, at their largest.
    for (int round = 0; round < kRounds; ++round) {
        UseTheMap(tool, place);
    }

    frame_allocations::AllocationTally tally;
    {
        const frame_allocations::AllocationCounter counter;
        for (int round = 0; round < kRounds; ++round) {
            UseTheMap(tool, place);
        }
        tally = counter.Tally();
    }
    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes)\n",
                  origins);
}
