// The camera of a frame, its zoom and the point under the mouse ask for no memory (INV-13). It helps CA-13 of
// slice 10, which the other tests of the camera prove (AerialCameraTest.cpp). The control case, which shows
// that the counter sees what is asked for, is the one of GroundRayAllocationTest.cpp, in the same program.
#include <doctest/doctest.h>

#include <array>
#include <optional>

#include "AllocationCounter.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::DVec3;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::AerialCameraRules;
using nexum::gridrpg::CameraZoom;
using nexum::gridrpg::ZoomRules;

constexpr AerialCameraRules kCamera{.tiltDegrees = 30.0,
                                    .turnDegrees = 10.0,
                                    .heightPerDistance = 1.5,
                                    .heightAdded = 0.0,
                                    .referenceFieldOfViewXDegrees = 60.0,
                                    .referenceAspect = 1.0,
                                    .nearDistance = 1.0,
                                    .farDistance = 100.0};
static_assert(kCamera.AreComplete());
constexpr std::array kDistances{10.0, 20.0};
constexpr ZoomRules kZoom{.distances = kDistances, .firstLevel = 0, .partPerTick = 0.5};
static_assert(kZoom.AreComplete());

} // namespace

TEST_CASE("a frame of the camera, with its zoom and the point under the mouse, asks for no memory") {
    double distance = 0.0;
    double drawn = 0.0;
    std::optional<DVec3> seen;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        CameraZoom zoom(kZoom);
        zoom.Step(1);
        zoom.Advance();
        distance = zoom.DistanceAt(0.5F);
        const AerialCamera camera(kCamera, {1.0, 2.0, 3.0}, distance);
        drawn = (camera.Projection({.width = 64, .height = 32}) * camera.View())[3][3];
        seen = camera.PointSeenAt({10.0F, 20.0F}, {.width = 64, .height = 32}, 50.0);
        tally = counter.Tally();
    }
    CHECK(distance == 12.5);
    CHECK(drawn > 0.0);
    CHECK(seen.has_value());
    CHECK_MESSAGE(tally.requests == 0, tally.bytes, " bytes asked");
}
