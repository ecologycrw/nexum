// The rules of the clips of the MU models (CA-10 and CA-11 of slice 4), with the vectors of the knowledge
// center: its spec of the animations (animacoes.md, "Vetores": the advance at 25 FPS, with the notice of the
// end at 0, and the rotations of the NLERP). The cases that are not there were calculated from the same
// description (sections 2 and 7), and say so. The engine applies the rules it gets
// (Engine/Animation/Tests/FrameAdvanceTest.cpp and DisplayedPoseTest.cpp); here they are the rules of MU.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Assets/ModelAnimation.hpp"
#include "Nexum/Animation/DisplayedPose.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace {

using mu::assets::kModelClipRules;
using nexum::animation::AdvanceFrame;
using nexum::animation::ClipCursor;
using nexum::animation::ClipEnd;
using nexum::animation::ClipTiming;
using nexum::animation::FrameAdvance;
using nexum::core::Mat4;
using nexum::core::Quat;
using nexum::core::Vec3;

// The frames are floats: 9.99 is the float nearest to it.
constexpr double kFrameTolerance = 0.00001;
constexpr float kAxisTolerance = 0.00001F;

struct AdvanceCase {
    float frame;
    float speed;
    std::uint16_t keyCount;
    ClipEnd end;
    bool lockRootXY;
    double expectedFrame;
    bool expectedFinished;
};

void CheckAdvance(const AdvanceCase& row) {
    const ClipTiming timing{.keyCount = row.keyCount,
                            .lockRootXY = row.lockRootXY,
                            .end = row.end,
                            .endNotice = 0.0F,
                            .rules = kModelClipRules};
    const FrameAdvance advanced = AdvanceFrame(row.frame, row.speed, timing);
    std::ostringstream text;
    text << "frame " << row.frame << ", speed " << row.speed << ", N = " << row.keyCount
         << (row.end == ClipEnd::Repeat ? ", repeats" : ", stops at the end")
         << (row.lockRootXY ? ", root locked" : "") << ": got " << advanced.frame
         << (advanced.finished ? ", finished" : ", goes on");
    INFO(text.str());
    CHECK(std::abs(static_cast<double>(advanced.frame) - row.expectedFrame) < kFrameTolerance);
    CHECK(advanced.finished == row.expectedFinished);
}

// The pose of a model of one bone whose clip turns from `first` at key 0 to `second` at key 1, at `cursor`.
[[nodiscard]] Mat4 PoseOfOneBone(const Quat& first, const Quat& second, const ClipCursor& cursor) {
    nexum::assets::ModelBone bone;
    bone.parent = -1;
    bone.empty = false;
    const std::vector<nexum::assets::ModelBone> bones{bone};
    nexum::assets::ModelClip clip;
    clip.keyCount = 4;
    clip.positions.assign(4, Vec3{0.0F, 0.0F, 0.0F});
    clip.rotations = {first, second, Quat{}, Quat{}};
    clip.eulerAngles.resize(4);
    std::vector<Mat4> pose(1, Mat4{0.0F});
    nexum::animation::DisplayedPose(nexum::animation::Skeleton(bones), clip, cursor, kModelClipRules, pose);
    return pose.front();
}

// The rotation of the matrix is that of `expected`: the three axes turn the same way.
void CheckRotation(const Mat4& bone, const Quat& expected) {
    const Mat4 turned = nexum::core::MakeTransform(Vec3{0.0F, 0.0F, 0.0F}, expected);
    for (const Vec3& axis : {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}) {
        const Vec3 actual = nexum::core::TransformDirection(bone, axis);
        const Vec3 wanted = nexum::core::TransformDirection(turned, axis);
        INFO("got (", actual.x, ", ", actual.y, ", ", actual.z, "), expected (", wanted.x, ", ", wanted.y,
             ", ", wanted.z, ")");
        CHECK(std::abs(actual.x - wanted.x) < kAxisTolerance);
        CHECK(std::abs(actual.y - wanted.y) < kAxisTolerance);
        CHECK(std::abs(actual.z - wanted.z) < kAxisTolerance);
    }
}

} // namespace

TEST_CASE("[0004-CA-10] the advance of the MU models gives the table of the knowledge center") {
    const AdvanceCase rows[] = {
        {9.75F, 0.5F, 10, ClipEnd::Repeat, false, 0.25, true},
        {8.75F, 0.5F, 10, ClipEnd::Repeat, true, 0.25, true},
        {9.75F, 0.5F, 10, ClipEnd::StopAtEnd, false, 9.99, true},
        {2.0F, 0.0F, 10, ClipEnd::Repeat, false, 2.0, false},
        {0.0F, 0.0F, 10, ClipEnd::Repeat, false, 9.0, false},
    };
    for (const AdvanceCase& row : rows) {
        CheckAdvance(row);
    }
}

TEST_CASE("[0004-CA-10] the stop at the end and the jump from frame 0 of the MU models") {
    // Calculated from the description (section 2).
    SUBCASE("a clip stopped at N − 0.01 stays there, and finishes again at each tick that would pass N") {
        CheckAdvance({9.99F, 0.0F, 10, ClipEnd::StopAtEnd, false, 9.99, false});
        CheckAdvance({9.99F, 0.5F, 10, ClipEnd::StopAtEnd, false, 9.99, true});
        CheckAdvance({9.75F, 0.5F, 10, ClipEnd::StopAtEnd, true, 9.99, true});
    }
    SUBCASE("a clip at 0 with a speed of 0 gets N − 1 more, in both ends") {
        CheckAdvance({0.0F, 0.0F, 10, ClipEnd::StopAtEnd, false, 9.0, false});
    }
    SUBCASE("with the lock, N − 1 is the period, and the clip goes back") {
        CheckAdvance({0.0F, 0.0F, 10, ClipEnd::Repeat, true, 0.0, true});
        CheckAdvance({0.0F, 0.0F, 2, ClipEnd::Repeat, true, 0.0, true});
    }
}

TEST_CASE(
    "[0004-CA-11] the blend of the rotations of the MU models gives the vectors of the knowledge center") {
    const ClipCursor half{1.5F, 0};
    SUBCASE("each component differs by 0.001 or less: the rotation of the key below stays") {
        CheckRotation(
            PoseOfOneBone(Quat{0.0F, 0.0F, 0.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0009F, 0.9999996F}, half),
            Quat{0.0F, 0.0F, 0.0F, 1.0F});
        // Calculated from the description: the rotation that stays is that of the previous key, the first.
        CheckRotation(
            PoseOfOneBone(Quat{0.0F, 0.0F, 0.0009F, 0.9999996F}, Quat{0.0F, 0.0F, 0.0F, 1.0F}, half),
            Quat{0.0F, 0.0F, 0.0009F, 0.9999996F});
    }
    SUBCASE("Z differs by 0.0011: NLERP") {
        CheckRotation(
            PoseOfOneBone(Quat{0.0F, 0.0F, 0.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0011F, 0.9999994F}, half),
            Quat{0.0F, 0.0F, 0.00055F, 1.0F});
    }
}
