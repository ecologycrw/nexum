// The displayed pose (CA-11 of slice 4). The expected values come from the plan of slice 4 ("Suficiência das
// descrições", "A pose mostrada"), calculated from the description of the knowledge center, and from the
// knowledge center itself (the spec of the animations, "Vetores", the rotations). The cases that are in
// neither were calculated from the same description, and say so. The rules that the game gives (ClipRules)
// get numbers of their own here: the vectors of the knowledge center that need the numbers of the game are
// tested in the module of the game.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Animation/ClipRules.hpp"
#include "Nexum/Animation/DisplayedPose.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "TestModels.hpp"

namespace {

using nexum::animation::AdvanceCursor;
using nexum::animation::ClipCursor;
using nexum::animation::ClipEnd;
using nexum::animation::ClipRules;
using nexum::animation::ClipTiming;
using nexum::animation::CursorBetweenTicks;
using nexum::animation::DisplayedPose;
using nexum::animation::Skeleton;
using nexum::animation::tests::Bone;
using nexum::assets::ModelBone;
using nexum::assets::ModelClip;
using nexum::core::Mat4;
using nexum::core::Quat;
using nexum::core::Vec3;

constexpr float kTolerance = 0.00001F;
constexpr std::uint16_t kPlanKeys = 4;

// 90 degrees around Z, and the same rotation written with the other sign.
const Quat kQuarterTurn{0.0F, 0.0F, 0.7071068F, 0.7071068F};
const Quat kQuarterTurnOtherSign{0.0F, 0.0F, -0.7071068F, -0.7071068F};

[[nodiscard]] std::string TextOf(const Vec3& vector) {
    std::ostringstream text;
    text.precision(9);
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

[[nodiscard]] bool IsNear(const Vec3& actual, const Vec3& expected) {
    return std::abs(actual.x - expected.x) < kTolerance && std::abs(actual.y - expected.y) < kTolerance &&
           std::abs(actual.z - expected.z) < kTolerance;
}

[[nodiscard]] Vec3 TranslationOf(const Mat4& matrix) {
    return nexum::core::TransformPoint(matrix, Vec3{0.0F, 0.0F, 0.0F});
}

void CheckTranslation(const Mat4& bone, const Vec3& expected) {
    INFO("got ", TextOf(TranslationOf(bone)), ", expected ", TextOf(expected));
    CHECK(IsNear(TranslationOf(bone), expected));
}

// The rotation of the matrix is that of `expected`: the three axes turn the same way.
void CheckRotation(const Mat4& bone, const Quat& expected) {
    const Mat4 turned = nexum::core::MakeTransform(Vec3{0.0F, 0.0F, 0.0F}, expected);
    for (const Vec3& axis : {Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}}) {
        const Vec3 actual = nexum::core::TransformDirection(bone, axis);
        const Vec3 wanted = nexum::core::TransformDirection(turned, axis);
        INFO("axis ", TextOf(axis), ": got ", TextOf(actual), ", expected ", TextOf(wanted));
        CHECK(IsNear(actual, wanted));
    }
}

// The clip of the examples of the plan: N = 4 keys of two bones, bone 1 the child of bone 0. Bone 0 is at
// (10k, 20k, k) at key k, without rotation; bone 1 is at the origin of bone 0, with the rotations given.
[[nodiscard]] ModelClip PlanClip(bool lockRootXY, const std::array<Quat, kPlanKeys>& rotationsOfBone1 = {}) {
    ModelClip clip;
    clip.lockRootXY = lockRootXY;
    clip.keyCount = kPlanKeys;
    for (std::uint16_t key = 0; key < kPlanKeys; ++key) {
        const auto k = static_cast<float>(key);
        clip.positions.push_back(Vec3{10.0F * k, 20.0F * k, k});
        clip.rotations.push_back(Quat{});
    }
    for (const Quat& rotation : rotationsOfBone1) {
        clip.positions.push_back(Vec3{0.0F, 0.0F, 0.0F});
        clip.rotations.push_back(rotation);
    }
    clip.eulerAngles.resize(clip.positions.size());
    return clip;
}

[[nodiscard]] std::vector<ModelBone> PlanBones() {
    return {Bone(-1, false), Bone(0, false)};
}

// The pose at the cursor, in a pose that starts with every matrix at zero, so a bone that the pose does not
// place stays visibly wrong.
[[nodiscard]] std::vector<Mat4> PoseAt(const std::vector<ModelBone>& bones, const ModelClip& clip,
                                       const ClipCursor& cursor, const ClipRules& rules = ClipRules{}) {
    std::vector<Mat4> pose(bones.size(), Mat4{0.0F});
    DisplayedPose(Skeleton(bones), clip, cursor, rules, pose);
    return pose;
}

// Rules that only keep the rotation of the first key: when the components differ by `sameRotation` or less,
// or the blended sum has a squared length of `shortestBlend` or less.
[[nodiscard]] ClipRules BlendRules(float sameRotation, float shortestBlend) {
    return ClipRules{.stopBeforeEnd = 0.0F,
                     .frameAtZeroJumpsToEnd = false,
                     .sameRotation = sameRotation,
                     .shortestBlend = shortestBlend};
}

// Rules in which a frame at 0 jumps to N − 1.
[[nodiscard]] ClipRules JumpRules() {
    return ClipRules{
        .stopBeforeEnd = 0.0F, .frameAtZeroJumpsToEnd = true, .sameRotation = 0.0F, .shortestBlend = 0.0F};
}

[[nodiscard]] ClipTiming TimingOf(const ModelClip& clip, ClipEnd end, const ClipRules& rules = ClipRules{}) {
    return ClipTiming{clip.keyCount, clip.lockRootXY, end, 0.0F, rules};
}

// The cursor after `ticks` ticks at `speed`, from the start of the clip.
[[nodiscard]] ClipCursor AfterTicks(const ClipTiming& timing, float speed, int ticks) {
    ClipCursor cursor;
    for (int tick = 0; tick < ticks; ++tick) {
        AdvanceCursor(cursor, speed, timing);
    }
    return cursor;
}

} // namespace

TEST_CASE(
    "[0004-CA-11] the pose shows the frame minus one key, from the start of the clip and over its end") {
    const ModelClip clip = PlanClip(false);
    const ClipTiming timing = TimingOf(clip, ClipEnd::Repeat);
    SUBCASE("the first tick, before the frame leaves key 0, shows key 0") {
        const ClipCursor cursor = AfterTicks(timing, 0.5F, 1);
        CHECK(cursor == ClipCursor{0.5F, 0});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{0.0F, 0.0F, 0.0F});
    }
    SUBCASE("the third tick, at frame 1.5, shows the sample at 0.5") {
        const ClipCursor cursor = AfterTicks(timing, 0.5F, 3);
        CHECK(cursor == ClipCursor{1.5F, 0});
        const std::vector<Mat4> pose = PoseAt(PlanBones(), clip, cursor);
        CheckTranslation(pose[0], Vec3{5.0F, 10.0F, 0.5F});
        CheckTranslation(pose[1], Vec3{5.0F, 10.0F, 0.5F});
    }
    SUBCASE("after the clip goes back, frame 0.5 blends key 3 with key 0") {
        const ClipCursor cursor = AfterTicks(timing, 0.5F, 9);
        CHECK(cursor == ClipCursor{0.5F, 3});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{15.0F, 30.0F, 1.5F});
    }
}

TEST_CASE("[0004-CA-11] with the lock, bone 0 keeps the X and Y of key 0 and blends its Z") {
    const ModelClip clip = PlanClip(true);
    const ClipTiming timing = TimingOf(clip, ClipEnd::Repeat);
    SUBCASE("frame 2.5, in a period of 3") {
        const ClipCursor cursor = AfterTicks(timing, 0.5F, 5);
        CHECK(cursor == ClipCursor{2.5F, 1});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{0.0F, 0.0F, 1.5F});
    }
    SUBCASE("after the clip goes back, frame 0.5 blends key 2 with key 0") {
        const ClipCursor cursor = AfterTicks(timing, 0.5F, 7);
        CHECK(cursor == ClipCursor{0.5F, 2});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{0.0F, 0.0F, 1.0F});
    }
}

TEST_CASE("[0004-CA-11] the rotations blend by NLERP, by the shorter way") {
    // Bone 1 turns from the identity at key 0 to 90 degrees around Z at key 1; frame 1.25 blends them at
    // 0.25. NLERP gives 21.60 degrees, where a slerp would give 22.5.
    const Quat expected{0.0F, 0.0F, 0.187365F, 0.982290F};
    const ClipCursor cursor{1.25F, 0};
    SUBCASE("key 1 written with the positive sign") {
        const ModelClip clip = PlanClip(false, {Quat{}, kQuarterTurn, Quat{}, Quat{}});
        CheckRotation(PoseAt(PlanBones(), clip, cursor)[1], expected);
    }
    SUBCASE("key 1 written with the other sign: the sign turns before the blend") {
        const ModelClip clip = PlanClip(false, {Quat{}, kQuarterTurnOtherSign, Quat{}, Quat{}});
        CheckRotation(PoseAt(PlanBones(), clip, cursor)[1], expected);
    }
}

TEST_CASE("[0004-CA-11] the blend of the rotations gives the vectors of the knowledge center") {
    // The vectors that do not depend on the rules of the game, with the neutral rules.
    struct RotationCase {
        Quat first;
        Quat second;
        ClipCursor cursor;
        Quat expected;
    };
    const RotationCase rows[] = {
        {Quat{0.0F, 0.0F, 0.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0011F, 0.9999994F}, ClipCursor{1.5F, 0},
         Quat{0.0F, 0.0F, 0.00055F, 1.0F}},
        {Quat{0.0F, 0.0F, 0.0F, 1.0F}, kQuarterTurn, ClipCursor{1.25F, 0},
         Quat{0.0F, 0.0F, 0.187366F, 0.982290F}},
        // The test of the same rotation misses the other sign, but NLERP turns it and gets the same one.
        {Quat{0.0F, 0.0F, 0.0F, 1.0F}, Quat{0.0F, 0.0F, 0.0F, -1.0F}, ClipCursor{1.5F, 0},
         Quat{0.0F, 0.0F, 0.0F, 1.0F}},
    };
    for (std::size_t row = 0; row < std::size(rows); ++row) {
        CAPTURE(row);
        const ModelClip clip = PlanClip(false, {rows[row].first, rows[row].second, Quat{}, Quat{}});
        CheckRotation(PoseAt(PlanBones(), clip, rows[row].cursor)[1], rows[row].expected);
    }
}

TEST_CASE(
    "[0004-CA-11] the rules of the game keep the rotation of the first key, and the neutral rules blend") {
    // Calculated from the description: from the identity at key 0 to 90 degrees around Z at key 1, at 0.25, Z
    // differs by 0.7071 and W by 0.2929, and the blended sum has a squared length of 0.8902.
    const ModelClip clip = PlanClip(false, {Quat{}, kQuarterTurn, Quat{}, Quat{}});
    const ClipCursor cursor{1.25F, 0};
    const Quat blended{0.0F, 0.0F, 0.187366F, 0.982290F};
    CheckRotation(PoseAt(PlanBones(), clip, cursor)[1], blended);
    SUBCASE("each component differs by the rule or less: the first stays") {
        CheckRotation(PoseAt(PlanBones(), clip, cursor, BlendRules(0.71F, 0.0F))[1], Quat{});
        CheckRotation(PoseAt(PlanBones(), clip, cursor, BlendRules(0.7F, 0.0F))[1], blended);
    }
    SUBCASE("the blended sum is as short as the rule or shorter: the first stays") {
        CheckRotation(PoseAt(PlanBones(), clip, cursor, BlendRules(0.0F, 0.9F))[1], Quat{});
        CheckRotation(PoseAt(PlanBones(), clip, cursor, BlendRules(0.0F, 0.89F))[1], blended);
    }
}

TEST_CASE("[0004-CA-11] a frame that jumped two keys or more shows a sample at the frame minus one") {
    // Calculated from the description.
    const ModelClip clip = PlanClip(false);
    const ClipTiming timing = TimingOf(clip, ClipEnd::Repeat);
    SUBCASE("from key 0 to frame 2.5, the sample at 1.5, and not key 0 blended with key 2") {
        const ClipCursor cursor = AfterTicks(timing, 2.5F, 1);
        CHECK(cursor == ClipCursor{2.5F, 0});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{15.0F, 30.0F, 1.5F});
    }
    SUBCASE("from frame 2.5 over the end to frame 1.0, the sample at 0.0") {
        const ClipCursor cursor = AfterTicks(timing, 2.5F, 2);
        CHECK(cursor == ClipCursor{1.0F, 2});
        CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{0.0F, 0.0F, 0.0F});
    }
}

TEST_CASE(
    "[0004-CA-11] with the lock, the samples have the period N - 1 also in a clip that stops at the end") {
    // Calculated from the description: from frame 1.75 to 3.5, the frame jumped two keys, and the sample at
    // 2.5 blends key 2 with key 0, the next one in the period of 3, and not with key 3.
    const ModelClip clip = PlanClip(true);
    const ClipCursor cursor = AfterTicks(TimingOf(clip, ClipEnd::StopAtEnd), 1.75F, 2);
    CHECK(cursor == ClipCursor{3.5F, 1});
    CheckTranslation(PoseAt(PlanBones(), clip, cursor)[0], Vec3{0.0F, 0.0F, 1.0F});
}

TEST_CASE("[0004-CA-11] the lock leaves an empty bone 0 alone, and a clip of one key shows it") {
    // Calculated from the description.
    SUBCASE("bone 0 is empty: the root that has the keys is not locked") {
        const std::vector<ModelBone> bones = {Bone(-1, true), Bone(-1, false)};
        ModelClip clip = PlanClip(true);
        clip.positions.resize(kPlanKeys);
        clip.rotations.resize(kPlanKeys);
        clip.eulerAngles.resize(kPlanKeys);
        const std::vector<Mat4> pose = PoseAt(bones, clip, ClipCursor{1.5F, 0});
        CHECK(pose[0] == Mat4{1.0F});
        CheckTranslation(pose[1], Vec3{5.0F, 10.0F, 0.5F});
    }
    SUBCASE("a clip of one key shows that key, with or without the lock") {
        for (const bool lockRootXY : {false, true}) {
            CAPTURE(lockRootXY);
            ModelClip clip;
            clip.lockRootXY = lockRootXY;
            clip.keyCount = 1;
            clip.positions = {Vec3{3.0F, 4.0F, 5.0F}, Vec3{0.0F, 0.0F, 0.0F}};
            clip.rotations = {Quat{}, kQuarterTurn};
            clip.eulerAngles.resize(2);
            const ClipCursor cursor = AfterTicks(TimingOf(clip, ClipEnd::Repeat), 0.5F, 3);
            CHECK(cursor == ClipCursor{0.0F, 0});
            const std::vector<Mat4> pose = PoseAt(PlanBones(), clip, cursor);
            CheckTranslation(pose[0], Vec3{3.0F, 4.0F, 5.0F});
            CheckRotation(pose[1], kQuarterTurn);
        }
    }
}

TEST_CASE("[0004-CA-11] between two ticks, the frame moves by alpha of the speed, also over the end") {
    // The tick before is at frame 3.5 and the current one went back to 0.0: with alpha 0.5, the frame drawn
    // is 3.75, which shows the sample at 2.75.
    const ModelClip clip = PlanClip(false);
    const ClipTiming timing = TimingOf(clip, ClipEnd::Repeat);
    const ClipCursor before = AfterTicks(timing, 0.5F, 7);
    const ClipCursor current = AfterTicks(timing, 0.5F, 8);
    REQUIRE(before == ClipCursor{3.5F, 2});
    REQUIRE(current == ClipCursor{0.0F, 3});

    const ClipCursor drawn = CursorBetweenTicks(before, 0.5F, timing, 0.5F);
    CHECK(drawn == ClipCursor{3.75F, 2});
    CheckTranslation(PoseAt(PlanBones(), clip, drawn)[0], Vec3{27.5F, 55.0F, 2.75F});
    CHECK(CursorBetweenTicks(before, 0.5F, timing, 0.0F) == before);
    CHECK(CursorBetweenTicks(before, 0.5F, timing, 1.0F) == current);
}

TEST_CASE("[0004-CA-11] with alpha 0, the cursor drawn is the tick before, also at frame 0") {
    // With the rule of the jump, a frame moved by 0 from frame 0 gets N − 1 more, as in a tick at the speed
    // 0, but between two ticks alpha 0 is the tick before: at the start of the clip, and after the clip goes
    // back to frame 0 (a finding of the review of slice 4).
    const ModelClip clip = PlanClip(false);
    const ClipTiming timing = TimingOf(clip, ClipEnd::Repeat, JumpRules());
    REQUIRE(AfterTicks(timing, 0.0F, 1) == ClipCursor{3.0F, 0});
    const ClipCursor start{};
    CHECK(CursorBetweenTicks(start, 0.5F, timing, 0.0F) == start);
    const ClipCursor wentBack = AfterTicks(timing, 0.5F, 8);
    REQUIRE(wentBack == ClipCursor{0.0F, 3});
    CHECK(CursorBetweenTicks(wentBack, 0.5F, timing, 0.0F) == wentBack);
    CHECK(CursorBetweenTicks(wentBack, 0.5F, timing, 0.5F) == ClipCursor{0.25F, 3});
}
