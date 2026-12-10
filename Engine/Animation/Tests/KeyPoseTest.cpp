// The pose of one key (CA-09 of slice 4), which came from the importer with its tests (CA-07 and CA-13 of
// slice 3, TD-0043). The expected values come from the knowledge center (the spec of the models of the
// original, "Vetores": the pose of three bones, with the five probable errors of the pose, and the vertex and
// the normal in different bones, with the three wrong normals) and from the plan of slice 3 (the normal
// written for the bone of the vertex, calculated from the description). The values of the knowledge center
// were also calculated apart, in Python, from the description alone.
#include <cmath>
#include <cstddef>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "TestModels.hpp"

namespace {

using nexum::animation::ClipKey;
using nexum::animation::PlacedNormal;
using nexum::animation::PlacedPosition;
using nexum::animation::PoseOfKey;
using nexum::animation::ReferenceKey;
using nexum::animation::ReferencePose;
using nexum::animation::Skeleton;
using nexum::animation::tests::Bone;
using nexum::animation::tests::Checked;
using nexum::animation::tests::Clip;
using nexum::animation::tests::Key;
using nexum::animation::tests::Radians;
using nexum::animation::tests::ThreeBones;
using nexum::animation::tests::Vertex;
using nexum::assets::Model;
using nexum::assets::ModelClip;
using nexum::assets::ModelVertex;
using nexum::core::DMat4;
using nexum::core::DQuat;
using nexum::core::DVec3;
using nexum::core::Quat;
using nexum::core::Vec3;

// The tolerance of the knowledge center for the pose, per value.
constexpr double kTolerance = 0.0001;

[[nodiscard]] std::string TextOf(const DVec3& vector) {
    std::ostringstream text;
    text.precision(9);
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

[[nodiscard]] bool IsNear(const DVec3& actual, const DVec3& expected) {
    return std::abs(actual.x - expected.x) < kTolerance && std::abs(actual.y - expected.y) < kTolerance &&
           std::abs(actual.z - expected.z) < kTolerance;
}

[[nodiscard]] DVec3 TranslationOf(const DMat4& matrix) {
    return nexum::core::TransformPoint(matrix, DVec3{0.0, 0.0, 0.0});
}

// The pose of the key of the clip, in a pose that starts with every matrix at zero, so a bone that the pose
// does not place stays visibly wrong.
[[nodiscard]] std::vector<DMat4> PoseOf(const Model& model, ClipKey at) {
    std::vector<DMat4> pose(model.bones.size(), DMat4{0.0});
    PoseOfKey(Skeleton(model.bones), model.clips[at.clip], at.key, pose);
    return pose;
}

[[nodiscard]] std::vector<DMat4> ReferencePoseOf(const Model& model) {
    std::vector<DMat4> pose(model.bones.size(), DMat4{0.0});
    ReferencePose(Skeleton(model.bones), model.clips, pose);
    return pose;
}

// The three bones with each rotation made from the Euler angles by `make`, to reproduce an error.
template <typename MakeRotation>
[[nodiscard]] Model ThreeBonesTurnedBy(MakeRotation make) {
    Model model = ThreeBones();
    ModelClip& clip = model.clips[0];
    for (std::size_t bone = 0; bone < clip.rotations.size(); ++bone) {
        clip.rotations[bone] = Quat{make(DVec3{clip.eulerAngles[bone]})};
    }
    return model;
}

} // namespace

// A macro, and not a function, so that a failure names the line of the test.
#define NEXUM_TEST_CHECK_NEAR(actual, expected) CHECK_MESSAGE(IsNear((actual), (expected)), TextOf(actual))
#define NEXUM_TEST_CHECK_FAR(actual, expected)                                                               \
    CHECK_FALSE_MESSAGE(IsNear((actual), (expected)), TextOf(actual))

TEST_CASE(
    "[0004-CA-09] [0003-CA-07] the pose of three bones takes the bones and the vertices to the places of the "
    "knowledge center") {
    const std::vector<DMat4> pose = PoseOf(ThreeBones(), ClipKey{0, 0});

    REQUIRE(pose.size() == 3);
    // The last column of each matrix in the space of the model.
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[0]), (DVec3{10.0, 20.0, 30.0}));
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[1]), (DVec3{13.422628, 20.107703, 33.045328}));
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[2]), (DVec3{12.724669, 21.862637, 29.933566}));
    const Vec3 anyNormal{0.0F, 0.0F, 1.0F};
    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, Vertex(Vec3{1.0F, 0.0F, 0.0F}, 0, anyNormal, 0)),
                          (DVec3{10.808307, 20.441580, 30.389418}));
    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, Vertex(Vec3{0.0F, 2.0F, 0.0F}, 1, anyNormal, 1)),
                          (DVec3{12.003963, 20.922404, 31.894827}));
    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, anyNormal, 2)),
                          (DVec3{13.548101, 24.365706, 32.589994}));
}

TEST_CASE(
    "[0004-CA-09] [0003-CA-07] each of the five errors of the pose that the knowledge center lists takes the "
    "vertex of the grandchild elsewhere") {
    namespace core = nexum::core;
    const ModelVertex vertex = Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, Vec3{0.0F, 0.0F, 1.0F}, 2);
    const DVec3 right{13.548101, 24.365706, 32.589994};
    const auto placeInPose = [&vertex](const Model& model) {
        return PlacedPosition(PoseOf(model, ClipKey{0, 0}), vertex);
    };

    // Rx × Ry × Rz instead of Rz × Ry × Rx.
    const DVec3 xyz = placeInPose(ThreeBonesTurnedBy([](const DVec3& angles) {
        return core::RotationFromEuler(DVec3{angles.x, 0.0, 0.0}) *
               core::RotationFromEuler(DVec3{0.0, angles.y, 0.0}) *
               core::RotationFromEuler(DVec3{0.0, 0.0, angles.z});
    }));
    NEXUM_TEST_CHECK_NEAR(xyz, (DVec3{12.515149, 24.658547, 31.479418}));
    NEXUM_TEST_CHECK_FAR(xyz, right);

    // The rotation transposed: rows and columns swapped, which is the inverse rotation.
    const DVec3 transposed = placeInPose(ThreeBonesTurnedBy(
        [](const DVec3& angles) { return core::Inverse(core::RotationFromEuler(angles)); }));
    NEXUM_TEST_CHECK_NEAR(transposed, (DVec3{19.434994, 20.459799, 30.511096}));
    NEXUM_TEST_CHECK_FAR(transposed, right);

    // Radians taken as degrees.
    const DVec3 degrees = placeInPose(ThreeBonesTurnedBy(
        [](const DVec3& angles) { return core::RotationFromEuler(angles * (std::numbers::pi / 180.0)); }));
    NEXUM_TEST_CHECK_NEAR(degrees, (DVec3{15.437646, 24.017107, 33.013281}));
    NEXUM_TEST_CHECK_FAR(degrees, right);

    // The local matrices of the right model, to multiply them in the wrong ways.
    const ModelClip clip = ThreeBones().clips[0];
    std::vector<DMat4> turnThenMove;
    std::vector<DMat4> moveThenTurn;
    for (std::size_t bone = 0; bone < 3; ++bone) {
        const DVec3 position{clip.positions[bone]};
        const DQuat rotation{clip.rotations[bone]};
        turnThenMove.push_back(core::MakeTransform(position, rotation));
        moveThenTurn.push_back(core::MakeTransform(DVec3{0.0, 0.0, 0.0}, rotation) *
                               core::MakeTransform(position, DQuat{}));
    }
    const DVec3 local{vertex.position};

    // Grandchild × child × root instead of root × child × grandchild.
    const DVec3 reversed = core::TransformPoint(turnThenMove[2] * turnThenMove[1] * turnThenMove[0], local);
    NEXUM_TEST_CHECK_NEAR(reversed, (DVec3{23.462045, 13.314613, 27.993579}));
    NEXUM_TEST_CHECK_FAR(reversed, right);

    // R × T: the position is also turned.
    const DVec3 turnedPosition =
        core::TransformPoint(moveThenTurn[0] * moveThenTurn[1] * moveThenTurn[2], local);
    NEXUM_TEST_CHECK_NEAR(turnedPosition, (DVec3{-9.347121, 15.149583, 40.111181}));
    NEXUM_TEST_CHECK_FAR(turnedPosition, right);
}

TEST_CASE(
    "[0004-CA-09] [0003-CA-07] the normal turns with its own bone, which may differ from the bone of the "
    "vertex") {
    const std::vector<DMat4> pose = PoseOf(ThreeBones(), ClipKey{0, 0});
    // The vertex in the grandchild and the normal in the child.
    const ModelVertex vertex = Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, Vec3{0.0F, 0.0F, 1.0F}, 1);

    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, vertex), (DVec3{13.548101, 24.365706, 32.589994}));
    const DVec3 normal = PlacedNormal(pose, vertex);
    NEXUM_TEST_CHECK_NEAR(normal, (DVec3{-0.642600, -0.038324, 0.765242}));

    // Written for the bone of the vertex, as the glTF of the importer does with the reference pose:
    // transpose(Rv) × Rn × n, and taken back by the bone of the vertex, it is exact at that key.
    const DVec3 forTheVertex = nexum::core::TransformDirection(nexum::core::Inverse(pose[2]), normal);
    NEXUM_TEST_CHECK_NEAR(forTheVertex, (DVec3{-0.783327, 0.445916, 0.433080}));
    NEXUM_TEST_CHECK_NEAR(nexum::core::TransformDirection(pose[2], forTheVertex), normal);

    // Nothing is normalized: a normal of length 2 stays so.
    const ModelVertex longNormal = Vertex(Vec3{0.0F, 0.0F, 0.0F}, 0, Vec3{0.0F, 0.0F, 2.0F}, 1);
    CHECK(nexum::core::Length(PlacedNormal(pose, longNormal)) == doctest::Approx(2.0).epsilon(1e-6));
}

TEST_CASE(
    "[0004-CA-09] [0003-CA-07] each of the three errors of the normal that the knowledge center lists turns "
    "it elsewhere") {
    const std::vector<DMat4> pose = PoseOf(ThreeBones(), ClipKey{0, 0});
    const Vec3 normal{0.0F, 0.0F, 1.0F};
    const DVec3 right{-0.642600, -0.038324, 0.765242};

    // Turned by the grandchild, the bone of the vertex.
    const DVec3 byTheVertex = PlacedNormal(pose, Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, normal, 2));
    NEXUM_TEST_CHECK_NEAR(byTheVertex, (DVec3{0.403207, 0.100596, 0.909563}));
    NEXUM_TEST_CHECK_FAR(byTheVertex, right);

    // Turned by the root.
    const DVec3 byTheRoot = PlacedNormal(pose, Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, normal, 0));
    NEXUM_TEST_CHECK_NEAR(byTheRoot, (DVec3{-0.184803, -0.437702, 0.879923}));
    NEXUM_TEST_CHECK_FAR(byTheRoot, right);

    // With the translation of the child.
    const DVec3 moved = nexum::core::TransformPoint(pose[1], DVec3{normal});
    NEXUM_TEST_CHECK_NEAR(moved, (DVec3{12.780027, 20.069378, 33.810570}));
    NEXUM_TEST_CHECK_FAR(moved, right);
}

TEST_CASE(
    "[0004-CA-09] [0003-CA-07] an empty bone is the identity, also as a parent, and a parent after its child "
    "is placed first, in the same key") {
    Model model;
    // Bone 1 is empty and the parent of bone 2; bone 4 comes after its child, bone 3.
    model.bones = {Bone(-1, false), Bone(-1, true), Bone(1, false), Bone(4, false), Bone(-1, false)};
    // The keys of bones 0, 2, 3 and 4, at key 1 of the clip; key 0 leaves every bone at the origin. Bone 4
    // turns 90 degrees around Z, so +X becomes +Y.
    const Key still{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};
    model.clips = {Clip({{still, Key{Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {still, Key{Vec3{0.0F, 2.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {still, Key{Vec3{0.0F, 0.0F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {still, Key{Vec3{10.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, Radians(90.0)}}}})};
    const std::vector<DMat4> pose = PoseOf(Checked(std::move(model)), ClipKey{0, 1});

    REQUIRE(pose.size() == 5);
    CHECK(pose[1] == DMat4{1.0});
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[0]), (DVec3{1.0, 0.0, 0.0}));
    // Under the empty bone, the local matrix alone.
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[2]), (DVec3{0.0, 2.0, 0.0}));
    // Under bone 4 as it is at this key: moved to (10, 0, 0), and its child turned with it.
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[3]), (DVec3{10.0, 0.0, 3.0}));
    NEXUM_TEST_CHECK_NEAR(nexum::core::TransformDirection(pose[3], DVec3{1.0, 0.0, 0.0}),
                          (DVec3{0.0, 1.0, 0.0}));
}

TEST_CASE(
    "[0003-CA-13] the reference is the first key of the first clip with keys, or the identity without keys") {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    const Key moved{Vec3{5.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};

    SUBCASE("clip 0 has keys") {
        model.clips = {Clip({{moved, moved}, {moved, moved}})};
        CHECK(ReferenceKey(model.clips) == std::optional{ClipKey{0, 0}});
    }
    SUBCASE("clip 0 has none, and the next with keys gives the reference") {
        model.clips = {Clip({{}, {}}), Clip({{}, {}}), Clip({{moved}, {moved}})};
        CHECK(ReferenceKey(model.clips) == std::optional{ClipKey{2, 0}});
        const std::vector<DMat4> pose = ReferencePoseOf(Checked(model));
        REQUIRE(pose.size() == 2);
        NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[1]), (DVec3{10.0, 0.0, 0.0}));
    }
    SUBCASE("no clip has keys") {
        model.clips = {Clip({{}, {}})};
        CHECK(ReferenceKey(model.clips) == std::nullopt);
        CHECK(ReferencePoseOf(Checked(model)) == std::vector{DMat4{1.0}, DMat4{1.0}});
    }
    SUBCASE("no clip at all") {
        CHECK(ReferenceKey(model.clips) == std::nullopt);
        CHECK(ReferencePoseOf(Checked(model)) == std::vector{DMat4{1.0}, DMat4{1.0}});
    }
}
