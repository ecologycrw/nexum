#include <cmath>
#include <numbers>
#include <sstream>
#include <string>
#include <type_traits>

#include <doctest/doctest.h>

#include "Nexum/Core/Math.hpp"

using nexum::core::AngleBetween;
using nexum::core::Cross;
using nexum::core::DMat4;
using nexum::core::Dot;
using nexum::core::DQuat;
using nexum::core::DVec3;
using nexum::core::Inverse;
using nexum::core::Length;
using nexum::core::LookAt;
using nexum::core::MakeTransform;
using nexum::core::Mat4;
using nexum::core::Normalize;
using nexum::core::Orthographic;
using nexum::core::Perspective;
using nexum::core::ProjectPoint;
using nexum::core::Quat;
using nexum::core::RotationFromEuler;
using nexum::core::TransformDirection;
using nexum::core::TransformPoint;
using nexum::core::Vec2;
using nexum::core::Vec3;

namespace {

constexpr double kTolerance = 1e-12;
constexpr double kQuarterTurn = std::numbers::pi / 2.0;

const DVec3 kAxisX{1.0, 0.0, 0.0};
const DVec3 kAxisY{0.0, 1.0, 0.0};
const DVec3 kAxisZ{0.0, 0.0, 1.0};

[[nodiscard]] std::string TextOf(const DVec3& vector) {
    std::ostringstream text;
    text.precision(17);
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

// Whether each component differs from the expected one by less than the tolerance.
[[nodiscard]] bool IsNear(const DVec3& actual, const DVec3& expected) {
    return std::abs(actual.x - expected.x) < kTolerance && std::abs(actual.y - expected.y) < kTolerance &&
           std::abs(actual.z - expected.z) < kTolerance;
}

} // namespace

// A macro, and not a function, so that a failure names the line of the test.
#define NEXUM_TEST_CHECK_NEAR(actual, expected) CHECK_MESSAGE(IsNear((actual), (expected)), TextOf(actual))

TEST_CASE("[0003-CA-08] a double becomes a float, and a float a double, only where the code says so") {
    static_assert(!std::is_convertible_v<DVec3, Vec3> && std::is_constructible_v<Vec3, DVec3>);
    static_assert(!std::is_convertible_v<Vec3, DVec3> && std::is_constructible_v<DVec3, Vec3>);
    static_assert(!std::is_convertible_v<DQuat, Quat> && std::is_constructible_v<Quat, DQuat>);
    static_assert(!std::is_convertible_v<DMat4, Mat4> && std::is_constructible_v<Mat4, DMat4>);

    const Vec3 rounded{DVec3{0.1, 0.2, 0.3}};

    CHECK(rounded.x == 0.1F);
    CHECK(rounded.y == 0.2F);
    CHECK(rounded.z == 0.3F);
}

TEST_CASE("[0003-CA-08] the math types made without values are zero or the identity") {
    CHECK(Vec2{} == Vec2{0.0F, 0.0F});
    CHECK(Vec3{} == Vec3{0.0F, 0.0F, 0.0F});
    CHECK(DMat4{} == DMat4{1.0});

    const Quat identity{};
    CHECK(identity.x == 0.0F);
    CHECK(identity.y == 0.0F);
    CHECK(identity.z == 0.0F);
    CHECK(identity.w == 1.0F);
}

TEST_CASE("[0003-CA-08] a quaternion is written x, y, z and w, the order it is stored in") {
    const Quat written{1.0F, 2.0F, 3.0F, 4.0F};
    CHECK(written.x == 1.0F);
    CHECK(written.y == 2.0F);
    CHECK(written.z == 3.0F);
    CHECK(written.w == 4.0F);

    // A quarter turn around Z written by hand: (0, 0, sin 45°, cos 45°) turns X into Y.
    const double halfAngle = kQuarterTurn / 2.0;
    const DQuat quarterTurnZ{0.0, 0.0, std::sin(halfAngle), std::cos(halfAngle)};
    NEXUM_TEST_CHECK_NEAR(quarterTurnZ * kAxisX, kAxisY);
}

TEST_CASE("[0003-CA-08] each Euler angle turns right-handed around its axis") {
    NEXUM_TEST_CHECK_NEAR(RotationFromEuler(DVec3{kQuarterTurn, 0.0, 0.0}) * kAxisY, kAxisZ);
    NEXUM_TEST_CHECK_NEAR(RotationFromEuler(DVec3{0.0, kQuarterTurn, 0.0}) * kAxisZ, kAxisX);
    NEXUM_TEST_CHECK_NEAR(RotationFromEuler(DVec3{0.0, 0.0, kQuarterTurn}) * kAxisX, kAxisY);
    NEXUM_TEST_CHECK_NEAR(RotationFromEuler(DVec3{}) * kAxisX, kAxisX);
}

TEST_CASE("[0003-CA-08] the Euler angles turn first around X, then Y, then Z (Rz x Ry x Rx)") {
    // Y turns into Z around X, and then Z into X around Y. In the other order, Y would stay Y around Y and
    // then turn into Z around X.
    NEXUM_TEST_CHECK_NEAR(RotationFromEuler(DVec3{kQuarterTurn, kQuarterTurn, 0.0}) * kAxisY, kAxisX);

    // Any three angles: the product of the three matrices, computed apart in Python. In the order Rx x Ry x
    // Rz, the result would be (-3.579947003594867, -0.834885661496326, -0.697814720165730).
    const DQuat rotation = RotationFromEuler(DVec3{0.3, -1.1, 2.5});
    NEXUM_TEST_CHECK_NEAR((rotation * DVec3{1.0, 2.0, 3.0}),
                          (DVec3{1.491983703023279, -2.392858167726844, 2.459311777521482}));
}

TEST_CASE("[0003-CA-08] a transform turns first and then moves (T x R)") {
    const DMat4 transform =
        MakeTransform(DVec3{10.0, 0.0, 0.0}, RotationFromEuler(DVec3{0.0, 0.0, kQuarterTurn}));

    // Moving first would give (0, 11, 0).
    NEXUM_TEST_CHECK_NEAR(TransformPoint(transform, kAxisX), (DVec3{10.0, 1.0, 0.0}));
    NEXUM_TEST_CHECK_NEAR(TransformDirection(transform, kAxisX), kAxisY);
}

TEST_CASE("[0003-CA-08] the matrix of a child is the matrix of the parent times its own") {
    const DMat4 parent =
        MakeTransform(DVec3{0.0, 0.0, 5.0}, RotationFromEuler(DVec3{0.0, 0.0, kQuarterTurn}));
    const DMat4 child = MakeTransform(DVec3{1.0, 0.0, 0.0}, DQuat{});

    // The origin of the child is 1 along the X of the parent, which points to Y.
    NEXUM_TEST_CHECK_NEAR(TransformPoint(parent * child, DVec3{}), (DVec3{0.0, 1.0, 5.0}));
}

TEST_CASE("[0003-CA-08] the inverse undoes a transform and a rotation") {
    const DQuat rotation = RotationFromEuler(DVec3{0.3, -1.1, 2.5});
    const DMat4 transform = MakeTransform(DVec3{1.0, 2.0, 3.0}, rotation);
    const DVec3 point{-4.0, 0.5, 7.0};

    NEXUM_TEST_CHECK_NEAR(TransformPoint(Inverse(transform), TransformPoint(transform, point)), point);
    NEXUM_TEST_CHECK_NEAR(Inverse(rotation) * (rotation * point), point);
}

TEST_CASE("[0003-CA-08] the vector operations are right-handed and keep the direction") {
    NEXUM_TEST_CHECK_NEAR(Cross(kAxisX, kAxisY), kAxisZ);
    CHECK(Dot(DVec3{1.0, 2.0, 3.0}, DVec3{4.0, -5.0, 6.0}) == doctest::Approx(12.0));
    CHECK(Length(DVec3{3.0, 4.0, 12.0}) == doctest::Approx(13.0));
    NEXUM_TEST_CHECK_NEAR(Normalize(DVec3{0.0, -3.0, 4.0}), (DVec3{0.0, -0.6, 0.8}));
}

TEST_CASE("[0003-CA-08] the angle between two directions stays precise when it is small") {
    CHECK(AngleBetween(kAxisX, kAxisY) == doctest::Approx(kQuarterTurn));
    CHECK(AngleBetween(kAxisX, -kAxisX) == doctest::Approx(std::numbers::pi));
    CHECK(AngleBetween(DVec3{2.0, 0.0, 0.0}, DVec3{0.0, 0.0, 3.0}) == doctest::Approx(kQuarterTurn));
    CHECK(AngleBetween(kAxisX, kAxisX) == 0.0);
    CHECK(AngleBetween(DVec3{}, kAxisX) == 0.0);

    // At 1e-7 radians, the arc cosine of the dot product misses by about 1 %, because the cosine is 1 -
    // 5e-15.
    constexpr double kSmall = 1e-7;
    CHECK(AngleBetween(kAxisX, DVec3{std::cos(kSmall), std::sin(kSmall), 0.0}) ==
          doctest::Approx(kSmall).epsilon(1e-9));
}

TEST_CASE("a view puts the eye at the origin, looking down -Z, with its up on +Y") {
    // Looking along +Y with Z up, the right of the screen is +X.
    const DVec3 eye{1.0, 2.0, 3.0};
    const DMat4 view = LookAt(eye, DVec3{1.0, 12.0, 3.0}, kAxisZ);

    NEXUM_TEST_CHECK_NEAR(TransformPoint(view, eye), (DVec3{}));
    NEXUM_TEST_CHECK_NEAR(TransformPoint(view, DVec3{1.0, 12.0, 3.0}), (DVec3{0.0, 0.0, -10.0}));
    NEXUM_TEST_CHECK_NEAR(TransformPoint(view, eye + kAxisZ), kAxisY);
    NEXUM_TEST_CHECK_NEAR(TransformPoint(view, eye + kAxisX), kAxisX);
}

TEST_CASE("an orthographic projection takes the box of the view to the clip space of the GPU") {
    const DMat4 projection = Orthographic(-2.0, 6.0, -1.0, 3.0, 1.0, 11.0);

    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{-2.0, -1.0, -1.0}), (DVec3{-1.0, -1.0, 0.0}));
    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{6.0, 3.0, -11.0}), (DVec3{1.0, 1.0, 1.0}));
    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{2.0, 1.0, -6.0}), (DVec3{0.0, 0.0, 0.5}));
}

TEST_CASE(
    "a perspective projection takes the near distance to 0, the far one to 1, and the angle to the edges") {
    // A quarter turn high and twice as wide: at the distance 10, the top edge is 10 above the axis and the
    // right edge 20 to its right. The depth there is far / (far - near) x (1 - near / 10).
    const DMat4 projection = Perspective(kQuarterTurn, 2.0, 1.0, 101.0);

    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{0.0, 0.0, -1.0}), (DVec3{0.0, 0.0, 0.0}));
    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{0.0, 0.0, -101.0}), (DVec3{0.0, 0.0, 1.0}));
    NEXUM_TEST_CHECK_NEAR(ProjectPoint(projection, DVec3{20.0, 10.0, -10.0}),
                          (DVec3{1.0, 1.0, 101.0 / 100.0 * 0.9}));
}
