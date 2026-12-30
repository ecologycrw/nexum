// The camera of the kit (CA-13 of slice 10): where the eye is, where a point of the world is seen, and the
// point under a place of the image. The expected numbers were worked out by hand. The numbers of the camera
// are of the tests alone, because with the ones of a game, a number of it that stayed in the kit would pass
// (INV-03). Its angles are the ones of triangles with sides of 3, 4 and 5, so its axes are short decimals.
#include <doctest/doctest.h>

#include <cmath>
#include <limits>
#include <optional>

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"

namespace {

using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::AerialCameraRules;
using nexum::gridrpg::ImageSize;

constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

// The sine and the cosine of the tilt are 0.6 and 0.8, and the ones of the turn, 0.8 and 0.6. The tangent of
// half the horizontal angle is 0.75, in an image 1.5 times wider than tall, so at the depth of 100 the camera
// sees 50 up and 50 down.
constexpr AerialCameraRules kRules{.tiltDegrees = 36.86989764584402,
                                   .turnDegrees = 53.13010235415598,
                                   .heightPerDistance = 0.5,
                                   .heightAdded = 10.0,
                                   .referenceFieldOfViewXDegrees = 73.73979529168804,
                                   .referenceAspect = 1.5,
                                   .nearDistance = 2.0,
                                   .farDistance = 500.0};
static_assert(kRules.AreComplete());

// The axes of the eye in the world, by the angles above: the tilt first, and then the turn around Z.
constexpr DVec3 kRight{0.6, 0.8, 0.0};
constexpr DVec3 kUp{-0.64, 0.48, 0.6};
constexpr DVec3 kAhead{-0.48, 0.36, -0.8};

// Far from the origin, where the steps of a float are of 0.002.
constexpr DVec3 kTarget{20'000.0, 30'000.0, 50.0};
constexpr double kDistance = 100.0;
constexpr DVec3 kEye{20'080.0, 29'940.0, 110.0};

constexpr ImageSize kImage{.width = 800, .height = 400};

// The steps of a double at 30,000 are of 4e-12, and a few dozen of them, one for each operation, are less
// than 2e-10 units. One unit is at most 350 pixels wide here, at the depth of 2, so the rounding of any
// processor is below 1e-7. The one of a float, 0.002 units, is 0.008 pixels at the depth of 100, far above
// the margin.
constexpr double kMargin = 1e-6;

[[nodiscard]] bool IsNear(double one, double other) {
    return std::abs(one - other) <= kMargin;
}

void CheckPoint(const DVec3& point, const DVec3& expected) {
    CAPTURE(point.x);
    CAPTURE(point.y);
    CAPTURE(point.z);
    CHECK(IsNear(point.x, expected.x));
    CHECK(IsNear(point.y, expected.y));
    CHECK(IsNear(point.z, expected.z));
}

[[nodiscard]] AerialCamera CameraOfTests() {
    return {kRules, kTarget, kDistance};
}

// Where the drawing puts a point of the world: x and y in pixels from the top left corner, and z from 0 at
// the near distance to 1 at the far one. This is what the GPU does with the two matrices.
[[nodiscard]] DVec3 PlaceDrawn(const AerialCamera& camera, const DVec3& point, ImageSize image) {
    const DVec3 clip = nexum::core::ProjectPoint(camera.Projection(image) * camera.View(), point);
    return {(1.0 + clip.x) * 0.5 * image.width, (1.0 - clip.y) * 0.5 * image.height, clip.z};
}

void CheckDrawnAt(const DVec3& point, ImageSize image, double x, double y) {
    const DVec3 place = PlaceDrawn(CameraOfTests(), point, image);
    CAPTURE(place.x);
    CAPTURE(place.y);
    CHECK(IsNear(place.x, x));
    CHECK(IsNear(place.y, y));
}

[[nodiscard]] bool HasOnlyFiniteNumbers(const DMat4& matrix) {
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            if (!std::isfinite(matrix[column][row])) {
                return false;
            }
        }
    }
    return true;
}

// The rules of the tests with one number changed.
template <typename Change>
[[nodiscard]] constexpr bool AreCompleteWith(Change change) {
    AerialCameraRules rules = kRules;
    change(rules);
    return rules.AreComplete();
}

static_assert(!AerialCameraRules{}.AreComplete());
static_assert(AreCompleteWith([](AerialCameraRules& rules) { rules.tiltDegrees = 0.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.tiltDegrees = -1.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.tiltDegrees = 90.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.tiltDegrees = kNan; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.turnDegrees = kInfinity; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.heightPerDistance = kNan; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.heightAdded = -kInfinity; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.referenceFieldOfViewXDegrees = 0.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.referenceFieldOfViewXDegrees = 180.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.referenceAspect = 0.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.referenceAspect = kInfinity; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.nearDistance = 0.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.farDistance = 2.0; }));
static_assert(!AreCompleteWith([](AerialCameraRules& rules) { rules.farDistance = kInfinity; }));

} // namespace

TEST_CASE("[0010-CA-13] the eye is behind its target, at the distance and at the height that the game says") {
    // 0.8 and -0.6 of the distance along the ground, and half of it plus 10 up.
    CheckPoint(CameraOfTests().Eye(), kEye);
    CheckPoint(AerialCamera(kRules, kTarget, 40.0).Eye(), {20'032.0, 29'976.0, 80.0});
    // It goes with its target, by the same way.
    CheckPoint(AerialCamera(kRules, kTarget + DVec3{-3.0, 7.0, 1.5}, kDistance).Eye(),
               kEye + DVec3{-3.0, 7.0, 1.5});
}

TEST_CASE("[0010-CA-13] each point of the world is drawn on its side of the image") {
    // At the depth of 100, half the image is 100 wide and 50 tall.
    const DVec3 middle = kEye + (kAhead * 100.0);
    CheckDrawnAt(middle, kImage, 400.0, 200.0);
    // With a mirrored camera, the first two would change places; upside down, the next two.
    CheckDrawnAt(middle + (kRight * 25.0), kImage, 500.0, 200.0);
    CheckDrawnAt(middle - (kRight * 25.0), kImage, 300.0, 200.0);
    CheckDrawnAt(middle + (kUp * 10.0), kImage, 400.0, 160.0);
    CheckDrawnAt(middle - (kUp * 10.0), kImage, 400.0, 240.0);
    // Twice as far, everything is half as large.
    CheckDrawnAt(kEye + (kAhead * 200.0) + (kRight * 25.0) + (kUp * 10.0), kImage, 450.0, 180.0);
}

TEST_CASE("[0010-CA-13] a wider image shows more on its sides and stretches nothing") {
    const DVec3 point = kEye + (kAhead * 100.0) + (kRight * 25.0) + (kUp * 10.0);
    // 100 pixels to the right of the middle and 40 above it, in every image of the same height: the one of
    // the reference, a square, a very wide one and one that is taller than wide.
    CheckDrawnAt(point, {.width = 600, .height = 400}, 400.0, 160.0);
    CheckDrawnAt(point, {.width = 400, .height = 400}, 300.0, 160.0);
    CheckDrawnAt(point, {.width = 1600, .height = 400}, 900.0, 160.0);
    CheckDrawnAt(point, {.width = 100, .height = 400}, 150.0, 160.0);
    // With twice the height, twice as large.
    CheckDrawnAt(point, {.width = 800, .height = 800}, 600.0, 320.0);
}

TEST_CASE("[0010-CA-13] the near and the far distances are the two ends of the depth") {
    const AerialCamera camera = CameraOfTests();
    const auto depthOf = [&](double distance) {
        // Also far from the middle of the image: the distance is measured straight ahead.
        const DVec3 point = kEye + (kAhead * distance) + (kRight * (distance * 0.9));
        return PlaceDrawn(camera, point, kImage).z;
    };
    CHECK(IsNear(depthOf(2.0), 0.0));
    CHECK(IsNear(depthOf(500.0), 1.0));
    CHECK(depthOf(1.9) < 0.0);
    CHECK(depthOf(510.0) > 1.0);
}

TEST_CASE("[0010-CA-13] a place of the image shows the point that is drawn there") {
    const AerialCamera camera = CameraOfTests();
    const std::optional<DVec3> middle = camera.PointSeenAt({400.0F, 200.0F}, kImage, 100.0);
    REQUIRE(middle.has_value());
    CheckPoint(*middle, kEye + (kAhead * 100.0));
    // 25 to the right and 10 up at the depth of 100, by hand: (15, 20, 0), (-6.4, 4.8, 6) and (-48, 36, -80).
    const std::optional<DVec3> point = camera.PointSeenAt({500.0F, 160.0F}, kImage, 100.0);
    REQUIRE(point.has_value());
    CheckPoint(*point, {20'040.6, 30'000.8, 36.0});
    // The depth is measured straight ahead, so twice of it is twice as far along the same line.
    const std::optional<DVec3> farther = camera.PointSeenAt({500.0F, 160.0F}, kImage, 200.0);
    REQUIRE(farther.has_value());
    CheckPoint(*farther, {20'001.2, 30'061.6, -38.0});

    // Every other place, in images of several shapes, at several depths.
    for (const ImageSize image : {kImage, ImageSize{.width = 300, .height = 700}, ImageSize{1, 1}}) {
        for (const float across : {0.0F, 0.25F, 0.5F, 0.875F}) {
            for (const float down : {0.0F, 0.375F, 0.5F, 0.75F}) {
                const Vec2 place{across * static_cast<float>(image.width),
                                 down * static_cast<float>(image.height)};
                for (const double depth : {2.0, 77.0, 500.0}) {
                    const std::optional<DVec3> seen = camera.PointSeenAt(place, image, depth);
                    REQUIRE(seen.has_value());
                    const DVec3 drawn = PlaceDrawn(camera, *seen, image);
                    CHECK(IsNear(drawn.x, place.x));
                    CHECK(IsNear(drawn.y, place.y));
                }
            }
        }
    }
}

TEST_CASE("[0010-CA-13] a camera without a tilt looks straight down, with +Y up on the image") {
    AerialCameraRules rules = kRules;
    rules.tiltDegrees = 0.0;
    rules.turnDegrees = 0.0;
    const AerialCamera camera(rules, kTarget, 0.0);
    CheckPoint(camera.Eye(), kTarget + DVec3{0.0, 0.0, 10.0});
    // At the depth of 10, half the image is 10 wide and 5 tall.
    const DVec3 middle = PlaceDrawn(camera, kTarget, kImage);
    CHECK(IsNear(middle.x, 400.0));
    CHECK(IsNear(middle.y, 200.0));
    const DVec3 corner = PlaceDrawn(camera, kTarget + DVec3{5.0, 1.0, 0.0}, kImage);
    CHECK(IsNear(corner.x, 600.0));
    CHECK(IsNear(corner.y, 160.0));
}

TEST_CASE("[0010-CA-13] nothing is seen at a place outside the image, nor at a depth behind the eye") {
    const AerialCamera camera = CameraOfTests();
    const auto isSeen = [&](float x, float y, ImageSize image = kImage, double depth = 100.0) {
        return camera.PointSeenAt({x, y}, image, depth).has_value();
    };
    constexpr float kFloatNan = std::numeric_limits<float>::quiet_NaN();
    constexpr float kFloatInfinity = std::numeric_limits<float>::infinity();
    // The four corners of the image are inside it.
    CHECK(isSeen(0.0F, 0.0F));
    CHECK(isSeen(799.9F, 0.0F));
    CHECK(isSeen(0.0F, 399.9F));
    CHECK(isSeen(799.9F, 399.9F));
    // One step outside each side is not, and neither is what is not a place.
    CHECK_FALSE(isSeen(-0.1F, 200.0F));
    CHECK_FALSE(isSeen(800.0F, 200.0F));
    CHECK_FALSE(isSeen(400.0F, -0.1F));
    CHECK_FALSE(isSeen(400.0F, 400.0F));
    CHECK_FALSE(isSeen(kFloatNan, 200.0F));
    CHECK_FALSE(isSeen(400.0F, kFloatNan));
    CHECK_FALSE(isSeen(kFloatInfinity, 200.0F));
    CHECK_FALSE(isSeen(400.0F, -kFloatInfinity));
    // An image without any pixel, as the one of a window made as small as it gets.
    CHECK_FALSE(isSeen(0.0F, 0.0F, {.width = 0, .height = 0}));
    CHECK_FALSE(isSeen(0.0F, 0.0F, {.width = 800, .height = 0}));
    CHECK_FALSE(isSeen(0.0F, 0.0F, {.width = 0, .height = 400}));
    // The depths.
    CHECK(isSeen(400.0F, 200.0F, kImage, 0.001));
    CHECK_FALSE(isSeen(400.0F, 200.0F, kImage, 0.0));
    CHECK_FALSE(isSeen(400.0F, 200.0F, kImage, -1.0));
    CHECK_FALSE(isSeen(400.0F, 200.0F, kImage, kNan));
    CHECK_FALSE(isSeen(400.0F, 200.0F, kImage, kInfinity));
}

TEST_CASE("[0010-CA-13] the image without any pixel has the projection of a square") {
    const AerialCamera camera = CameraOfTests();
    const DMat4 square = camera.Projection({.width = 7, .height = 7});
    CHECK(HasOnlyFiniteNumbers(square));
    CHECK(camera.Projection({.width = 0, .height = 0}) == square);
    CHECK(camera.Projection({.width = 800, .height = 0}) == square);
    CHECK(camera.Projection({.width = 0, .height = 400}) == square);
    // The same question sees the difference of another shape.
    CHECK_FALSE(camera.Projection(kImage) == square);
}

TEST_CASE("[0010-CA-13] a number of the target or of the distance that is not finite counts as 0") {
    // At the distance 0, the eye is 10 above its target.
    CheckPoint(AerialCamera(kRules, {kNan, 5.0, 6.0}, 0.0).Eye(), {0.0, 5.0, 16.0});
    CheckPoint(AerialCamera(kRules, {4.0, kInfinity, 6.0}, 0.0).Eye(), {4.0, 0.0, 16.0});
    CheckPoint(AerialCamera(kRules, {4.0, 5.0, -kInfinity}, 0.0).Eye(), {4.0, 5.0, 10.0});
    CheckPoint(AerialCamera(kRules, {4.0, 5.0, 6.0}, kNan).Eye(), {4.0, 5.0, 16.0});
    CheckPoint(AerialCamera(kRules, {4.0, 5.0, 6.0}, kInfinity).Eye(), {4.0, 5.0, 16.0});
    // A finite number that no float can hold too, and the largest one that a float holds stays.
    CheckPoint(AerialCamera(kRules, {1e39, 5.0, 6.0}, 0.0).Eye(), {0.0, 5.0, 16.0});
    constexpr double kLargest = std::numeric_limits<float>::max();
    const AerialCamera farthest(kRules, {kLargest, -kLargest, kLargest}, kLargest);
    CHECK(farthest.Eye().x > kLargest);
    CHECK(HasOnlyFiniteNumbers(farthest.View()));
    CHECK(HasOnlyFiniteNumbers(farthest.Projection(kImage)));
}
