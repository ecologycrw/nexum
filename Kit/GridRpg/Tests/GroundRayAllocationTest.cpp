// The height of a point and the search for the ground under a ray ask for memory only when the grid is
// created (INV-13). It helps CA-15 of slice 10, which the other tests of the ground prove
// (GroundRayTest.cpp).
#include <doctest/doctest.h>

#include <cstddef>
#include <optional>

#include "AllocationCounter.hpp"
#include "GroundMaps.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using ground_test::GridOf;
using ground_test::kSide;
using ground_test::LevelMap;
using ground_test::Map;
using nexum::gridrpg::FindGround;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundHit;
using nexum::gridrpg::HeightGrid;

constexpr GridSize kLarge{.columns = 200, .rows = 200};

} // namespace

TEST_CASE("the height of a point and a ray over the whole map ask for no memory") {
    const HeightGrid grid = GridOf(LevelMap(kLarge, 3.0F));
    const double farSide = (kLarge.columns - 1.5) * kSide;
    float inside = 0.0F;
    float outside = 0.0F;
    std::optional<GroundHit> hit;
    std::optional<GroundHit> none;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        inside = grid.HeightAt({12.0F, 12.0F});
        outside = grid.HeightAt({-1.0F, 12.0F});
        hit = FindGround(grid, {.start = {2.0, 6.0, 9.0}, .end = {farSide, farSide, 3.0}});
        none = FindGround(grid, {.start = {2.0, 6.0, 9.0}, .end = {farSide, farSide, 4.0}});
        tally = counter.Tally();
    }
    CHECK(inside == 3.0F);
    CHECK(outside == ground_test::kBefore);
    REQUIRE(hit.has_value());
    CHECK(hit->cell.x == kLarge.columns - 2);
    CHECK_FALSE(none.has_value());
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
}

// The control case: the counter sees what the grid asks for when it is created.
TEST_CASE("the memory of the heights is asked for when their grid is created") {
    const Map map = LevelMap(kLarge);
    AllocationTally tally;
    {
        const AllocationCounter counter;
        const HeightGrid grid = GridOf(map);
        tally = counter.Tally();
    }
    CHECK(tally.bytes >= kLarge.CellCount() * sizeof(float));
}
