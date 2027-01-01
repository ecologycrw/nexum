// Another rule for the light on the slopes of a map, and the colors of its corners, ask for no memory
// (INV-13). It helps CA-14 of slice 10, which the other tests of the light prove (LightGridTest.cpp). The
// control case, which shows that the counter sees what is asked for, is the one of
// GroundRayAllocationTest.cpp, in the same program.
#include <doctest/doctest.h>

#include <array>
#include <optional>
#include <vector>

#include "AllocationCounter.hpp"
#include "GroundMaps.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::Rgba8;
using nexum::gridrpg::CornerColor;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::LightGrid;
using nexum::gridrpg::SlopeRule;

constexpr GridSize kLarge{.columns = 200, .rows = 200};
// Level ground keeps half of its light.
constexpr SlopeRule kHalf{.toSun = {0.3, 0.1, 0.375}, .added = 0.125};
static_assert(kHalf.IsComplete());

} // namespace

TEST_CASE("another rule for the slopes and the colors of the corners ask for no memory") {
    const HeightGrid heights = ground_test::GridOf(ground_test::LevelMap(kLarge, 3.0F));
    auto light = LightGrid::FromColors(
        heights, std::vector<Rgba8>(kLarge.CellCount(), {.r = 200, .g = 100, .b = 50, .a = 255}),
        std::nullopt);
    REQUIRE(light.has_value());
    std::array<Rgba8, 2> colors{};
    AllocationTally tally;
    {
        const AllocationCounter counter;
        light->UseSlopes(heights, kHalf);
        colors[0] = CornerColor(light->Base().back());
        light->UseSlopes(heights, std::nullopt);
        colors[1] = CornerColor(light->Base().back());
        tally = counter.Tally();
    }
    CHECK(colors[0] == Rgba8{.r = 100, .g = 50, .b = 25, .a = 255});
    CHECK(colors[1] == Rgba8{.r = 200, .g = 100, .b = 50, .a = 255});
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
}
