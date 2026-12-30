// The camera of the MU over the ground, with the numbers of Mu/Ground/GroundNumbers.hpp, against the examples
// of the knowledge center (docs/specs/formatos/chao-do-mapa-map.md, section 10): where the eye is, the five
// points on the screen, the zoom and the four clicks. The calculation itself is proved in the kit, with other
// numbers (Kit/GridRpg/Tests/AerialCameraTest.cpp, CameraZoomTest.cpp and GroundRayTest.cpp).
//
// The margins: the knowledge center writes its numbers with one or two decimals, so each expected number is
// right up to half of its last one. The examples were worked out again from the description alone, with 30
// digits, and each one rounds to what the knowledge center writes. The nearest to the limit is the 12,126.25
// of the last click, which is 12,126.2545. The rounding of the doubles is thousands of times smaller.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <numbers>
#include <optional>

#include "GroundOfTests.hpp"
#include "Mu/Ground/CameraTarget.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"

namespace {

using ground_of_tests::MapOfTests;
using ground_of_tests::MiddleOf;
using mu::ground::CameraTargetAt;
using mu::ground::kCameraRules;
using mu::ground::kMouseReach;
using mu::ground::kZoomRules;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::CameraZoom;
using nexum::gridrpg::FindGround;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GroundHit;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::ImageSize;

// Half of the last decimal.
constexpr double kOneDecimal = 0.05;
constexpr double kTwoDecimals = 0.005;
constexpr double kFiveDecimals = 0.000'005;

// The window of the examples, and the middle of the cell (166, 127), where the character is.
constexpr ImageSize kWindow{.width = 1280, .height = 768};
constexpr DVec3 kHero{16'650.0, 12'750.0, 165.0};
constexpr double kFirstDistance = 1'300.0;

void CheckNear(double number, double expected, double margin) {
    CAPTURE(number);
    CAPTURE(expected);
    CHECK(std::abs(number - expected) <= margin);
}

void CheckPoint(const DVec3& point, const DVec3& expected, double margin) {
    CheckNear(point.x, expected.x, margin);
    CheckNear(point.y, expected.y, margin);
    CheckNear(point.z, expected.z, margin);
}

// Where the drawing puts a point of the world, in pixels from the top left corner, and its depth, from 0 at
// the near distance to 1 at the far one.
[[nodiscard]] DVec3 PlaceDrawn(const AerialCamera& camera, const DVec3& point, ImageSize window) {
    const DVec3 clip = nexum::core::ProjectPoint(camera.Projection(window) * camera.View(), point);
    return {(1.0 + clip.x) * 0.5 * window.width, (1.0 - clip.y) * 0.5 * window.height, clip.z};
}

// The ground under the mouse, as the map tool will ask for it.
[[nodiscard]] std::optional<GroundHit> GroundUnder(Vec2 mouse, const AerialCamera& camera,
                                                   const HeightGrid& heights) {
    const std::optional<DVec3> farthest = camera.PointSeenAt(mouse, kWindow, kMouseReach);
    if (!farthest) {
        return std::nullopt;
    }
    return FindGround(heights, {.start = camera.Eye(), .end = *farthest});
}

void CheckClick(Vec2 mouse, const AerialCamera& camera, const HeightGrid& heights, GridCell cell,
                const DVec3& point) {
    const std::optional<GroundHit> hit = GroundUnder(mouse, camera, heights);
    REQUIRE(hit.has_value());
    CHECK(hit->cell == cell);
    CheckPoint(hit->point, point, kTwoDecimals);
    // Always on the first triangle of the cell, as the knowledge center says.
    const double alongX = (hit->point.x / 100.0) - cell.x;
    const double alongY = (hit->point.y / 100.0) - cell.y;
    CHECK(alongX > alongY);
}

} // namespace

TEST_CASE("[0010-CA-13] the camera is where the one of the original is, for the character") {
    const AerialCamera camera(kCameraRules, kHero, kFirstDistance);
    CheckPoint(camera.Eye(), {17'569.24, 11'830.76, 1'315.0}, kTwoDecimals);
    // "Distância até o herói", in a straight line.
    CheckNear(nexum::core::Length(camera.Eye() - kHero), 1'735.7, kOneDecimal);
    // "Direção do olhar": what is in the middle of the window, 1 ahead of the eye.
    const std::optional<DVec3> ahead = camera.PointSeenAt({640.0F, 384.0F}, kWindow, 1.0);
    REQUIRE(ahead.has_value());
    CheckPoint(*ahead - camera.Eye(), {-0.52959, 0.52959, -0.66262}, kFiveDecimals);
}

TEST_CASE("[0010-CA-13] the five points of the knowledge center are on the pixels that it gives") {
    struct Example {
        DVec3 point;
        double x;
        double y;
    };
    // A mirrored camera changes the two points on the sides; one that looks from the other side, the two
    // above and below.
    constexpr std::array<Example, 5> kExamples{
        {{.point = {16'650.0, 12'750.0, 165.0}, .x = 640.0, .y = 383.9},
         {.point = {16'700.0, 12'700.0, 165.0}, .x = 640.0, .y = 423.1},
         {.point = {16'700.0, 12'800.0, 165.0}, .x = 697.3, .y = 383.9},
         {.point = {16'600.0, 12'800.0, 165.0}, .x = 640.0, .y = 347.1},
         {.point = {16'600.0, 12'700.0, 165.0}, .x = 582.7, .y = 383.9}}};
    const AerialCamera camera(kCameraRules, kHero, kFirstDistance);
    for (const Example& example : kExamples) {
        const DVec3 place = PlaceDrawn(camera, example.point, kWindow);
        CheckNear(place.x, example.x, kOneDecimal);
        CheckNear(place.y, example.y, kOneDecimal);
    }
}

TEST_CASE("[0010-CA-13] the vertical angle is the same in every window, and a wider one shows more") {
    struct Example {
        ImageSize window;
        double horizontal;
    };
    // From the plan of slice 10 ("A câmera"): 30.54° from top to bottom, whatever the window.
    constexpr std::array<Example, 3> kExamples{
        {{.window = {.width = 1024, .height = 768}, .horizontal = 40.0},
         {.window = {.width = 1280, .height = 768}, .horizontal = 48.93},
         {.window = {.width = 1920, .height = 1080}, .horizontal = 51.77}}};
    const AerialCamera camera(kCameraRules, kHero, kFirstDistance);
    // Twice the angle at the eye between what is in the middle of the window and what is at a place of it.
    const auto twiceTheAngle = [&](ImageSize window, Vec2 place) {
        const Vec2 middle{static_cast<float>(window.width) / 2.0F, static_cast<float>(window.height) / 2.0F};
        const std::optional<DVec3> ahead = camera.PointSeenAt(middle, window, 1'000.0);
        const std::optional<DVec3> side = camera.PointSeenAt(place, window, 1'000.0);
        REQUIRE(ahead.has_value());
        REQUIRE(side.has_value());
        return 2.0 * nexum::core::AngleBetween(*ahead - camera.Eye(), *side - camera.Eye()) * 180.0 /
               std::numbers::pi;
    };
    for (const Example& example : kExamples) {
        const float middleX = static_cast<float>(example.window.width) / 2.0F;
        const float middleY = static_cast<float>(example.window.height) / 2.0F;
        CheckNear(twiceTheAngle(example.window, {middleX, 0.0F}), 30.54, kTwoDecimals);
        CheckNear(twiceTheAngle(example.window, {0.0F, middleY}), example.horizontal, kTwoDecimals);
    }
}

TEST_CASE("[0010-CA-13] the camera of the MU draws from 20 to 4,200 ahead of it") {
    const AerialCamera camera(kCameraRules, kHero, kFirstDistance);
    const auto depthDrawn = [&](double depth) {
        const std::optional<DVec3> point = camera.PointSeenAt({100.0F, 700.0F}, kWindow, depth);
        REQUIRE(point.has_value());
        return PlaceDrawn(camera, *point, kWindow).z;
    };
    // On the two sides of each plane, one unit away from it.
    CHECK(depthDrawn(19.0) < 0.0);
    CHECK(depthDrawn(21.0) > 0.0);
    CHECK(depthDrawn(4'199.0) < 1.0);
    CHECK(depthDrawn(4'201.0) > 1.0);
}

TEST_CASE("[0010-CA-13] the zoom has the 8 distances of the original and starts at 1,300") {
    CameraZoom zoom(kZoomRules);
    CHECK(zoom.DistanceAt(1.0F) == 1'300.0);
    // To the nearest one, and then to each one after it. After 70 ticks, less than a billionth of a unit is
    // missing: 300 × (2/3)^70.
    zoom.Step(-100);
    for (const double distance : mu::ground::kZoomDistances) {
        for (int tick = 0; tick < 70; ++tick) {
            zoom.Advance();
        }
        CheckNear(zoom.DistanceAt(1.0F), distance, 1e-9);
        zoom.Step(1);
    }
    // There is no other after the last one.
    zoom.Advance();
    CheckNear(zoom.DistanceAt(1.0F), 1'700.0, 1e-9);
    CHECK(mu::ground::kZoomDistances ==
          std::array{1'000.0, 1'100.0, 1'200.0, 1'300.0, 1'400.0, 1'500.0, 1'600.0, 1'700.0});
}

TEST_CASE("[0010-CA-13] the zoom of the MU goes a third of what is missing at each tick") {
    CameraZoom zoom(kZoomRules);
    zoom.Step(1);
    for (const double distance : {1'333.33, 1'355.56, 1'370.37, 1'380.25}) {
        zoom.Advance();
        CheckNear(zoom.DistanceAt(1.0F), distance, kTwoDecimals);
    }
}

TEST_CASE("[0010-CA-13] only at the distance 1,300 the middle of the window is on the feet") {
    // How far from the feet the middle of the window falls, along the ground, in whole units ("ponto
    // olhado"). The angles never change, so it slides away with the zoom. The knowledge center says also on
    // which side it falls, with the two sides changed from what its own position gives: a question for it, in
    // the plan of slice 10. The test only asks that the two ends are on different sides.
    struct Example {
        double distance;
        double fromTheFeet;
    };
    constexpr std::array<Example, 8> kExamples{{{.distance = 1'000.0, .fromTheFeet = 39.0},
                                                {.distance = 1'100.0, .fromTheFeet = 26.0},
                                                {.distance = 1'200.0, .fromTheFeet = 13.0},
                                                {.distance = 1'300.0, .fromTheFeet = 0.0},
                                                {.distance = 1'400.0, .fromTheFeet = 13.0},
                                                {.distance = 1'500.0, .fromTheFeet = 26.0},
                                                {.distance = 1'600.0, .fromTheFeet = 39.0},
                                                {.distance = 1'700.0, .fromTheFeet = 52.0}}};
    const HeightGrid heights = MapOfTests(165.0F).Read();
    // Away from the camera when it is positive.
    const auto fromTheFeet = [&](double distance) {
        const AerialCamera camera(kCameraRules, kHero, distance);
        const std::optional<GroundHit> hit = GroundUnder({640.0F, 384.0F}, camera, heights);
        REQUIRE(hit.has_value());
        const DVec3 away = hit->point - kHero;
        return (away.y - away.x) / std::numbers::sqrt2;
    };
    for (const Example& example : kExamples) {
        CheckNear(std::abs(fromTheFeet(example.distance)), example.fromTheFeet, 0.5);
    }
    CHECK(fromTheFeet(1'000.0) * fromTheFeet(1'700.0) < 0.0);
}

TEST_CASE("[0010-CA-13] the camera follows the feet, and the height 1,201 in a cell of the special height") {
    constexpr GridCell kTwistedCell{.x = 184, .y = 121};
    constexpr GridCell kSpecialCell{.x = 40, .y = 50};
    MapOfTests map(165.0F);
    map.SetCell(kTwistedCell, 219.0F, 223.5F, 208.5F, 202.5F);
    map.SetAttribute(kSpecialCell, mu::world::kSpecialHeight);
    const HeightGrid heights = map.Read();
    CHECK(CameraTargetAt(heights, MiddleOf({.x = 166, .y = 127})) == kHero);
    CHECK(CameraTargetAt(heights, MiddleOf(kTwistedCell)) == DVec3{18'450.0, 12'150.0, 213.375});
    CHECK(CameraTargetAt(heights, MiddleOf(kSpecialCell)) == DVec3{4'050.0, 5'050.0, 1'201.0});
    // After the map the height is the special one, but there is no cell there.
    CHECK(CameraTargetAt(heights, {25'700.0F, 50.0F}) == DVec3{25'700.0, 50.0, 1'200.0});
}

TEST_CASE("[0010-CA-15] the first three clicks of the knowledge center find their cell and their point") {
    // The character is on a level cell at 165, and the ground of the other two clicks is at 22.5. The rest of
    // the map is of the test: the examples only say the height of what is clicked.
    constexpr GridCell kCell{.x = 166, .y = 127};
    MapOfTests map(22.5F);
    map.SetCell(kCell, 165.0F, 165.0F, 165.0F, 165.0F);
    const HeightGrid heights = map.Read();
    const AerialCamera camera(kCameraRules, CameraTargetAt(heights, MiddleOf(kCell)), kFirstDistance);
    CheckClick({640.0F, 384.0F}, camera, heights, kCell, {16'650.11, 12'749.89, 165.0});
    CheckClick({100.0F, 600.0F}, camera, heights, {.x = 163, .y = 121}, {16'357.41, 12'140.26, 22.5});
    CheckClick({1'200.0F, 300.0F}, camera, heights, {.x = 169, .y = 135}, {16'991.75, 13'585.89, 22.5});
}

TEST_CASE("[0010-CA-15] the fourth click finds its cell with the character at either of the two heights") {
    constexpr GridCell kCell{.x = 184, .y = 121};
    constexpr GridCell kClicked{.x = 177, .y = 121};
    MapOfTests map(165.0F);
    map.SetCell(kCell, 219.0F, 223.5F, 208.5F, 202.5F);
    const HeightGrid heights = map.Read();
    // The point of the knowledge center only comes out with the character at 219, the height of the corner of
    // the cell. Which of the two the original uses is a question for it, in the plan of slice 10.
    const AerialCamera atTheCorner(kCameraRules, {18'450.0, 12'150.0, 219.0}, kFirstDistance);
    CheckClick({300.0F, 200.0F}, atTheCorner, heights, kClicked, {17'744.90, 12'126.25, 165.0});
    // By the rule of the height of a point, the character is at 213.375.
    const AerialCamera atTheMix(kCameraRules, CameraTargetAt(heights, MiddleOf(kCell)), kFirstDistance);
    CheckClick({300.0F, 200.0F}, atTheMix, heights, kClicked, {17'752.49, 12'122.07, 165.0});
}

TEST_CASE("[0010-CA-15] the mouse finds the ground up to 3,000 straight ahead of the camera, not beyond") {
    // High and on one side of the window, the line of sight is 3,000 straight ahead of the camera when it
    // gets to the height of -384.2, worked out apart. When the line itself is 3,000 long, it is only at -251.
    constexpr Vec2 kMouse{1'200.0F, 100.0F};
    const AerialCamera camera(kCameraRules, {12'800.0, 12'800.0, 0.0}, kFirstDistance);
    CHECK(GroundUnder(kMouse, camera, MapOfTests(-384.0F).Read()).has_value());
    CHECK_FALSE(GroundUnder(kMouse, camera, MapOfTests(-385.0F).Read()).has_value());
}
