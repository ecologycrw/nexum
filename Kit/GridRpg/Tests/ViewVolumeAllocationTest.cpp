// The choice of the parts of the ground that a camera sees, made at every frame, asks for no memory (INV-13).
// It helps CA-18 of slice 10, which the other tests of the parts prove (ViewVolumeTest.cpp). The control
// case, which shows that the counter sees what is asked for, is the one of GroundRayAllocationTest.cpp, in
// the same program.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "AllocationCounter.hpp"
#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::MakeGroundParts;
using nexum::gridrpg::ViewVolume;

constexpr GridSize kLarge{.columns = 200, .rows = 200};

} // namespace

TEST_CASE("the choice of the parts of the ground that a camera sees asks for no memory") {
    const std::vector<CellSurface> surfaces(kLarge.CellCount(), CellSurface{.hasGround = true});
    const std::vector<std::uint8_t> alphas(kLarge.CellCount());
    const std::array steps{Vec2{1.0F, 1.0F}};
    const auto parts = MakeGroundParts(ground_test::GridOf(ground_test::LevelMap(kLarge)),
                                       {.surfaces = surfaces, .topAlphas = alphas, .textureSteps = steps});
    REQUIRE(parts.has_value());
    REQUIRE(parts->size() == std::size_t{13} * 13);
    // Straight down over the first corner of the map, 400 to each side: 4 x 4 parts of 128, the last ones
    // only by an edge of 16.
    const DMat4 camera =
        nexum::core::Orthographic(-400.0, 400.0, -400.0, 400.0, 1.0, 100.0) *
        nexum::core::LookAt(DVec3{0.0, 0.0, 50.0}, DVec3{0.0, 0.0, 0.0}, DVec3{0.0, 1.0, 0.0});
    std::size_t seen = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        const ViewVolume volume(camera);
        for (const GroundPart& part : *parts) {
            if (volume.MaySee(part.box)) {
                ++seen;
            }
        }
        tally = counter.Tally();
    }
    CHECK(seen == 16);
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
}
