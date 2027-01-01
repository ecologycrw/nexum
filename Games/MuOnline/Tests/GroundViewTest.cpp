// The camera of the map tool over the ground in 3D (Mu/MapTool/GroundView.hpp, CA-20 of slice 10), without
// ImGui and without the GPU: where it starts in a map, the 8 distances of the wheel, the drag, and what it
// sees when the ground is only in a part of the target. The expected places come from the numbers of the plan
// of the slice ("Comportamento: a câmera"), worked out here, and from the camera of the kit in an image of
// the size of the area, which has the tests of the examples (GroundCameraTest.cpp).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <optional>
#include <vector>

#include "GroundOfTests.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace {

using ground_of_tests::MapOfTests;
using mu::maptool::GroundSight;
using mu::maptool::GroundView;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::HeightGrid;
using nexum::render::ClipRect;
using nexum::render::TargetSize;

constexpr TargetSize kTarget{.width = 1280, .height = 768};
constexpr ClipRect kWhole{.x = 0, .y = 0, .width = 1280, .height = 768};
// Between the panels of the tool, neither in the middle of the target nor of its shape.
constexpr ClipRect kArea{.x = 264, .y = 47, .width = 706, .height = 689};
constexpr float kHeight = 165.0F;

[[nodiscard]] HeightGrid LevelMap() {
    return MapOfTests(kHeight).Read();
}

[[nodiscard]] GroundSight SightOf(GroundView& view, const HeightGrid& heights, ClipRect area = kWhole,
                                  float alpha = 1.0F) {
    view.StartFrame(kTarget, alpha);
    CHECK_FALSE(view.Sight().has_value());
    view.See(heights, area);
    REQUIRE(view.Sight().has_value());
    return *view.Sight();
}

// The point of the world that the camera of a sight looks at, and its distance, from the place of its eye: by
// the plan, it is D along +X -Y at 45 degrees from the point, and D - 150 above it. At the ground of
// `height`, the eye gives both.
struct Target {
    double x = 0.0;
    double y = 0.0;
    double distance = 0.0;
};

[[nodiscard]] Target TargetOf(const GroundSight& sight, double height = kHeight) {
    const DVec3 eye = sight.camera.Eye();
    const double distance = eye.z - height + 150.0;
    const double aside = distance / std::sqrt(2.0);
    return {.x = eye.x - aside, .y = eye.y + aside, .distance = distance};
}

// Where a point of the world is in the target, in pixels.
[[nodiscard]] Vec2 PlaceOf(const GroundSight& sight, const DVec3& point) {
    const DVec3 clip = nexum::core::ProjectPoint(sight.viewProjection, point);
    return {static_cast<float>((clip.x + 1.0) / 2.0 * kTarget.width),
            static_cast<float>((1.0 - clip.y) / 2.0 * kTarget.height)};
}

[[nodiscard]] bool Near(double one, double other, double room) {
    return std::abs(one - other) <= room;
}

} // namespace

TEST_CASE("[0010-CA-20] without a session, the camera starts over the middle of the map, or over the cell of "
          "--at, at 1,300") {
    const HeightGrid heights = LevelMap();
    GroundView middle;
    const Target seen = TargetOf(SightOf(middle, heights));
    CHECK(Near(seen.distance, 1'300.0, 0.001));
    CHECK(Near(seen.x, 12'800.0, 0.01));
    CHECK(Near(seen.y, 12'800.0, 0.01));

    GroundView over(nexum::gridrpg::GridCell{.x = 166, .y = 127});
    const GroundSight sight = SightOf(over, heights);
    // The first example of the camera in the plan: the character in the middle of the cell (166, 127).
    CHECK(Near(sight.camera.Eye().x, 17'569.24, 0.005));
    CHECK(Near(sight.camera.Eye().y, 11'830.76, 0.005));
    CHECK(Near(sight.camera.Eye().z, 1'315.0, 0.005));

    // The nearest cell of a map, for one that it does not have, and again in the next map, wherever the
    // camera was taken.
    GroundView outside(nexum::gridrpg::GridCell{.x = 400, .y = 3});
    for (int map = 0; map < 2; ++map) {
        const Target edge = TargetOf(SightOf(outside, heights));
        CHECK(Near(edge.x, 25'550.0, 0.01));
        CHECK(Near(edge.y, 350.0, 0.01));
        outside.LookAt(Vec2{20.0F, 30.0F});
        CHECK(Near(TargetOf(SightOf(outside, heights)).x, 2'000.0, 0.01));
        outside.StartAgain();
    }
}

TEST_CASE(
    "[0010-CA-20] the wheel takes the camera through the 8 distances, a third of the way in each tick") {
    const HeightGrid heights = LevelMap();
    GroundView view;
    const auto settle = [&view] {
        for (int tick = 0; tick < 60; ++tick) {
            view.Tick();
        }
    };
    const auto distance = [&] { return TargetOf(SightOf(view, heights)).distance; };

    // One step towards the person: the numbers of the plan, tick by tick, and between two of them.
    view.TurnWheel(-1.0F);
    CHECK(Near(distance(), 1'300.0, 0.001));
    for (const double after : {1'333.33, 1'355.56, 1'370.37, 1'380.25}) {
        view.Tick();
        CHECK(Near(distance(), after, 0.005));
    }
    CHECK(Near(TargetOf(SightOf(view, heights, kWhole, 0.5F)).distance, (1'370.37 + 1'380.25) / 2.0, 0.01));
    settle();
    CHECK(Near(distance(), 1'400.0, 0.001));

    // All of them, from the farthest to the nearest, which no turn passes.
    view.TurnWheel(-20.0F);
    settle();
    for (int level = 7; level >= 0; --level) {
        CHECK(Near(distance(), 1'000.0 + (100.0 * level), 0.001));
        view.TurnWheel(1.0F);
        settle();
    }
    CHECK(Near(distance(), 1'000.0, 0.001));

    // The parts of a step of a touchpad add up, and nothing goes by half.
    view.TurnWheel(-0.4F);
    settle();
    CHECK(Near(distance(), 1'000.0, 0.001));
    view.TurnWheel(-0.7F);
    settle();
    CHECK(Near(distance(), 1'100.0, 0.001));
}

TEST_CASE(
    "[0010-CA-20] a drag takes the ground with the pointer, at every distance and in every place of the "
    "area, and never past the edge of the map") {
    const HeightGrid heights = LevelMap();
    for (const float steps : {3.0F, 0.0F, -4.0F}) {
        CAPTURE(steps);
        GroundView view;
        view.TurnWheel(steps);
        for (int tick = 0; tick < 60; ++tick) {
            view.Tick();
        }
        const std::array<std::array<Vec2, 2>, 4> drags{{{Vec2{600.0F, 400.0F}, Vec2{700.0F, 300.0F}},
                                                        {Vec2{300.0F, 700.0F}, Vec2{900.0F, 60.0F}},
                                                        {Vec2{900.0F, 60.0F}, Vec2{300.0F, 700.0F}},
                                                        {Vec2{610.5F, 390.5F}, Vec2{611.5F, 390.5F}}}};
        for (const auto& [from, to] : drags) {
            CAPTURE(from.x);
            const GroundSight before = SightOf(view, heights, kArea);
            // The point of the level ground under the pointer when it went down: along the line from the eye
            // through a point that the camera of the area sees there.
            const Vec2 inArea = from - Vec2{264.0F, 47.0F};
            const auto far = before.camera.PointSeenAt(inArea, {.width = 706, .height = 689}, 4'000.0);
            REQUIRE(far.has_value());
            const DVec3 eye = before.camera.Eye();
            const DVec3 point = eye + ((*far - eye) * ((eye.z - kHeight) / (eye.z - far->z)));
            CHECK(Near(PlaceOf(before, point).x, from.x, 0.01));
            CHECK(Near(PlaceOf(before, point).y, from.y, 0.01));

            view.Drag(kArea, from, to);
            const GroundSight after = SightOf(view, heights, kArea);
            CHECK(Near(PlaceOf(after, point).x, to.x, 0.05));
            CHECK(Near(PlaceOf(after, point).y, to.y, 0.05));
        }
    }

    // A long drag stops over the last cells, and the same one back leaves the edge at once.
    GroundView view;
    static_cast<void>(SightOf(view, heights, kArea));
    for (int drag = 0; drag < 60; ++drag) {
        view.Drag(kArea, Vec2{300.0F, 400.0F}, Vec2{900.0F, 400.0F});
        static_cast<void>(SightOf(view, heights, kArea));
    }
    const Target edge = TargetOf(SightOf(view, heights, kArea));
    CHECK((Near(edge.x, 50.0, 0.01) && Near(edge.y, 50.0, 0.01)));
    view.Drag(kArea, Vec2{900.0F, 400.0F}, Vec2{300.0F, 400.0F});
    CHECK(TargetOf(SightOf(view, heights, kArea)).x > 200.0);
}

TEST_CASE(
    "[0010-CA-20] the ground fills the area that the panels leave, as a whole image of its size would") {
    const HeightGrid heights = LevelMap();
    GroundView view(nexum::gridrpg::GridCell{.x = 40, .y = 200});
    const GroundSight sight = SightOf(view, heights, kArea);
    CHECK(sight.area == kArea);
    const nexum::gridrpg::ImageSize image{.width = 706, .height = 689};
    for (const Vec2 place :
         {Vec2{0.5F, 0.5F}, Vec2{353.0F, 344.5F}, Vec2{705.5F, 688.5F}, Vec2{100.0F, 600.0F}}) {
        for (const double depth : {900.0, 1'700.0, 3'000.0}) {
            const auto point = sight.camera.PointSeenAt(place, image, depth);
            REQUIRE(point.has_value());
            CHECK(Near(PlaceOf(sight, *point).x, place.x + 264.0F, 0.01));
            CHECK(Near(PlaceOf(sight, *point).y, place.y + 47.0F, 0.01));
        }
    }
    // In the whole target, the example of the plan: the corner (166, 128) of the cell (166, 127), whose
    // middle the camera looks at, is in the middle of the picture, at (640, 347.1).
    GroundView example(nexum::gridrpg::GridCell{.x = 166, .y = 127});
    const Vec2 corner = PlaceOf(SightOf(example, heights), DVec3{16'600.0, 12'800.0, kHeight});
    CHECK(Near(corner.x, 640.0, 0.05));
    CHECK(Near(corner.y, 347.1, 0.05));
}

TEST_CASE(
    "[0010-CA-20] the camera goes up and down with the ground, and over a cell of the special height it "
    "is at 1,201") {
    MapOfTests map(kHeight);
    for (std::int32_t y = 100; y < 110; ++y) {
        for (std::int32_t x = 100; x < 110; ++x) {
            map.SetHeight({.x = x, .y = y}, 465.0F);
        }
    }
    map.SetAttribute({.x = 50, .y = 60}, mu::world::kSpecialHeight);
    const HeightGrid heights = map.Read();
    GroundView view;
    view.LookAt(Vec2{104.5F, 104.5F});
    // At 1,300, the eye is 1,150 above what the camera follows.
    CHECK(Near(SightOf(view, heights).camera.Eye().z, 465.0 + 1'150.0, 0.001));
    // Half way up the slope, between the corners 99 and 100.
    view.LookAt(Vec2{99.5F, 104.5F});
    CHECK(Near(SightOf(view, heights).camera.Eye().z, 315.0 + 1'150.0, 0.001));
    view.LookAt(Vec2{50.5F, 60.5F});
    CHECK(Near(SightOf(view, heights).camera.Eye().z, 1'201.0 + 1'150.0, 0.001));
}
