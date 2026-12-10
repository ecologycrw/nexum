// The palette of bones (CA-11 of slice 4): the three rows of placement × pose that the vertex stage reads, as
// the stage takes them (Engine/Render/Private/Shaders/Model.vert.hlsl).
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Animation/BonePalette.hpp"
#include "Nexum/Core/Math.hpp"

namespace {

using nexum::animation::PaletteBone;
using nexum::animation::WritePalette;
using nexum::core::Mat4;
using nexum::core::Quat;
using nexum::core::Vec3;

constexpr float kTolerance = 0.00001F;

void CheckRows(const PaletteBone& bone, const std::array<float, 12>& expected) {
    for (std::size_t value = 0; value < expected.size(); ++value) {
        CAPTURE(value);
        CHECK(std::abs(bone.rows[value] - expected[value]) < kTolerance);
    }
}

// What the vertex stage does with a point: each row dotted with (point, 1).
[[nodiscard]] Vec3 PlacedByRows(const PaletteBone& bone, const Vec3& point) {
    const auto row = [&bone, &point](std::size_t first) {
        return (bone.rows[first] * point.x) + (bone.rows[first + 1] * point.y) +
               (bone.rows[first + 2] * point.z) + bone.rows[first + 3];
    };
    return Vec3{row(0), row(4), row(8)};
}

} // namespace

TEST_CASE("[0004-CA-11] the palette keeps the three rows of placement × pose, row after row") {
    // The model is 100 units ahead in X. Bone 0 is moved to (10, 20, 1); bone 1 is turned 90 degrees around Z
    // and moved to (1, 2, 3).
    const Mat4 placement = nexum::core::MakeTransform(Vec3{100.0F, 0.0F, 0.0F}, Quat{});
    const Quat quarterTurn{0.0F, 0.0F, 0.7071068F, 0.7071068F};
    const std::vector<Mat4> pose = {nexum::core::MakeTransform(Vec3{10.0F, 20.0F, 1.0F}, Quat{}),
                                    nexum::core::MakeTransform(Vec3{1.0F, 2.0F, 3.0F}, quarterTurn)};
    std::vector<PaletteBone> palette(pose.size());
    WritePalette(pose, placement, palette);

    CheckRows(palette[0], {1.0F, 0.0F, 0.0F, 110.0F, 0.0F, 1.0F, 0.0F, 20.0F, 0.0F, 0.0F, 1.0F, 1.0F});
    CheckRows(palette[1], {0.0F, -1.0F, 0.0F, 101.0F, 1.0F, 0.0F, 0.0F, 2.0F, 0.0F, 0.0F, 1.0F, 3.0F});

    const Vec3 point{4.0F, 5.0F, 6.0F};
    for (std::size_t bone = 0; bone < pose.size(); ++bone) {
        CAPTURE(bone);
        const Vec3 expected = nexum::core::TransformPoint(placement * pose[bone], point);
        const Vec3 actual = PlacedByRows(palette[bone], point);
        CHECK(std::abs(actual.x - expected.x) < kTolerance);
        CHECK(std::abs(actual.y - expected.y) < kTolerance);
        CHECK(std::abs(actual.z - expected.z) < kTolerance);
    }
}

TEST_CASE("a bone of the palette has the 48 bytes of the three rows of the vertex stage") {
    CHECK(sizeof(PaletteBone) == 48);
    CHECK(sizeof(std::array<PaletteBone, 2>) == 96);
}
