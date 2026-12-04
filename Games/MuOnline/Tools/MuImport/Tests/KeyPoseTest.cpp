// The pose of one key (CA-07 of slice 3). The expected values come from the knowledge center
// (docs/specs/formatos/modelos-bmd.md, "Vetores": the pose of three bones, with the five probable errors of
// the pose, the vertex and the normal in different bones, with the three wrong normals, and the front of the
// triangle of the synthetic model) and from the plan of the slice (the vertex (1, 0, 0) of the synthetic
// model at key 1 of action 0, and the normal written for the bone of the vertex, both calculated from the
// description). The values of the knowledge center were also calculated apart, in Python, from the
// description alone.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <numbers>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Output/KeyPose.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"

namespace {

using muimport::output::ApproximateNormalWarning;
using muimport::output::ClipKey;
using muimport::output::CountApproximateNormals;
using muimport::output::PlacedNormal;
using muimport::output::PlacedPosition;
using muimport::output::PoseOfKey;
using muimport::output::ReferenceKey;
using muimport::output::ReferencePose;
using nexum::assets::Model;
using nexum::assets::ModelBone;
using nexum::assets::ModelClip;
using nexum::assets::ModelMesh;
using nexum::assets::ModelVertex;
using nexum::core::DMat4;
using nexum::core::DQuat;
using nexum::core::DVec3;
using nexum::core::Quat;
using nexum::core::Vec2;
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

[[nodiscard]] ModelVertex Vertex(Vec3 position, std::uint16_t positionBone, Vec3 normal,
                                 std::uint16_t normalBone) {
    ModelVertex vertex;
    vertex.position = position;
    vertex.normal = normal;
    vertex.uv = Vec2{0.0F, 0.0F};
    vertex.positionBone = positionBone;
    vertex.normalBone = normalBone;
    return vertex;
}

// Models made through the conversion.

// The pose of three bones of the knowledge center, made from the Euler angles of its table by the conversion,
// as a file would give them: one action with one key.
[[nodiscard]] Model ThreeBones() {
    muimport::formats::SourceModel source;
    muimport::formats::SourceAction action;
    action.keyCount = 1;
    source.actions = {action};
    const auto bone = [](const char* name, std::int16_t parent, Vec3 position, Vec3 angles) {
        muimport::formats::SourceBone made;
        made.name = name;
        made.parent = parent;
        made.positions = {position};
        made.rotations = {angles};
        return made;
    };
    source.bones = {bone("raiz", -1, Vec3{10.0F, 20.0F, 30.0F}, Vec3{0.3F, -0.4F, 0.5F}),
                    bone("filho", 0, Vec3{4.0F, -1.0F, 2.0F}, Vec3{-0.6F, 0.2F, 0.7F}),
                    bone("neto", 1, Vec3{0.5F, 3.0F, -2.0F}, Vec3{0.8F, 0.9F, -0.1F})};
    return muimport::convert::ConvertModel(source, nexum::core::Sha256Of({})).model;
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

// The synthetic model of the knowledge center, through the reading and the conversion.
[[nodiscard]] Model Synthetic() {
    auto source = muimport::formats::ReadModelBody(muimport::tests::SyntheticModelBody());
    REQUIRE(source.has_value());
    return muimport::convert::ConvertModel(*source, nexum::core::Sha256Of({})).model;
}

// Models written by hand.

// A key of a bone: the position and the Euler angles, in radians. The quaternion is turned Rz × Ry × Rx in
// double and rounded to float, as the conversion does.
struct Key {
    Vec3 position;
    Vec3 angles;
};

[[nodiscard]] ModelBone Bone(std::int16_t parent, bool empty) {
    ModelBone bone;
    bone.parent = parent;
    bone.empty = empty;
    return bone;
}

// A clip with the keys of each bone that is not empty, in the order of the bones; every bone has as many
// keys.
[[nodiscard]] ModelClip Clip(const std::vector<std::vector<Key>>& keysOfBones) {
    ModelClip clip;
    if (!keysOfBones.empty()) {
        clip.keyCount = static_cast<std::uint16_t>(keysOfBones.front().size());
    }
    for (const std::vector<Key>& keys : keysOfBones) {
        for (const Key& key : keys) {
            clip.positions.push_back(key.position);
            clip.rotations.push_back(Quat{nexum::core::RotationFromEuler(DVec3{key.angles})});
            clip.eulerAngles.push_back(key.angles);
        }
    }
    return clip;
}

// The model of the engine accepts it, as the pose asks.
[[nodiscard]] Model Checked(Model model) {
    const auto bytes = nexum::assets::WriteModel(model);
    INFO((bytes ? std::string{} : bytes.error().message));
    REQUIRE(bytes.has_value());
    return model;
}

[[nodiscard]] float Radians(double degrees) {
    return static_cast<float>(degrees * std::numbers::pi / 180.0);
}

// A turn of `degrees` around X, at the origin.
[[nodiscard]] Key TurnAroundX(double degrees) {
    return Key{Vec3{0.0F, 0.0F, 0.0F}, Vec3{Radians(degrees), 0.0F, 0.0F}};
}

// The root (bone 0) and its child (bone 1), with the keys of each. Mesh 0 has three corners: two with the
// vertex in the child and the normal in the root, and one with both in the root. Mesh 1 has three corners
// with both in the child.
[[nodiscard]] Model RootAndChild(const std::vector<std::vector<Key>>& rootKeysOfClips,
                                 const std::vector<std::vector<Key>>& childKeysOfClips) {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    for (std::size_t clip = 0; clip < rootKeysOfClips.size(); ++clip) {
        model.clips.push_back(Clip({rootKeysOfClips[clip], childKeysOfClips[clip]}));
    }
    model.materials = {nexum::assets::ModelMaterial{}};
    const Vec3 up{0.0F, 0.0F, 1.0F};
    ModelMesh shared;
    shared.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 0), Vertex(Vec3{0.0F, 1.0F, 0.0F}, 0, up, 0)};
    shared.indices = {0, 1, 0};
    ModelMesh own;
    own.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 1)};
    own.indices = {0, 0, 0};
    model.meshes = {shared, own};
    return Checked(std::move(model));
}

[[nodiscard]] std::vector<Key> Still(std::size_t keys) {
    return std::vector<Key>(keys, TurnAroundX(0.0));
}

} // namespace

// A macro, and not a function, so that a failure names the line of the test.
#define NEXUM_TEST_CHECK_NEAR(actual, expected) CHECK_MESSAGE(IsNear((actual), (expected)), TextOf(actual))
#define NEXUM_TEST_CHECK_FAR(actual, expected)                                                               \
    CHECK_FALSE_MESSAGE(IsNear((actual), (expected)), TextOf(actual))

TEST_CASE("[0003-CA-07] the pose of three bones takes the bones and the vertices to the places of the "
          "knowledge center") {
    const std::vector<DMat4> pose = PoseOfKey(ThreeBones(), ClipKey{0, 0});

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

TEST_CASE("[0003-CA-07] each of the five errors of the pose that the knowledge center lists takes the vertex "
          "of the grandchild elsewhere") {
    namespace core = nexum::core;
    const ModelVertex vertex = Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, Vec3{0.0F, 0.0F, 1.0F}, 2);
    const DVec3 right{13.548101, 24.365706, 32.589994};
    const auto placeInPose = [&vertex](const Model& model) {
        return PlacedPosition(PoseOfKey(model, ClipKey{0, 0}), vertex);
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

TEST_CASE("[0003-CA-07] the normal turns with its own bone, which may differ from the bone of the vertex") {
    const std::vector<DMat4> pose = PoseOfKey(ThreeBones(), ClipKey{0, 0});
    // The vertex in the grandchild and the normal in the child.
    const ModelVertex vertex = Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, Vec3{0.0F, 0.0F, 1.0F}, 1);

    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, vertex), (DVec3{13.548101, 24.365706, 32.589994}));
    const DVec3 normal = PlacedNormal(pose, vertex);
    NEXUM_TEST_CHECK_NEAR(normal, (DVec3{-0.642600, -0.038324, 0.765242}));

    // Written for the bone of the vertex, as the glTF does with the reference pose: transpose(Rv) × Rn × n,
    // and taken back by the bone of the vertex, it is exact at that key.
    const DVec3 forTheVertex = nexum::core::TransformDirection(nexum::core::Inverse(pose[2]), normal);
    NEXUM_TEST_CHECK_NEAR(forTheVertex, (DVec3{-0.783327, 0.445916, 0.433080}));
    NEXUM_TEST_CHECK_NEAR(nexum::core::TransformDirection(pose[2], forTheVertex), normal);

    // Nothing is normalized: a normal of length 2 stays so.
    const ModelVertex longNormal = Vertex(Vec3{0.0F, 0.0F, 0.0F}, 0, Vec3{0.0F, 0.0F, 2.0F}, 1);
    CHECK(nexum::core::Length(PlacedNormal(pose, longNormal)) == doctest::Approx(2.0).epsilon(1e-6));
}

TEST_CASE("[0003-CA-07] each of the three errors of the normal that the knowledge center lists turns it "
          "elsewhere") {
    const std::vector<DMat4> pose = PoseOfKey(ThreeBones(), ClipKey{0, 0});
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
    "[0003-CA-07] the key 1 of action 0 takes the vertex (1, 0, 0) of the synthetic model to its place, "
    "and the dummy stays at the identity") {
    const Model model = Synthetic();
    const std::vector<DMat4> pose = PoseOfKey(model, ClipKey{0, 1});

    REQUIRE(pose.size() == 2);
    // The plan of the slice: (0.877583, 2.479426, 0).
    NEXUM_TEST_CHECK_NEAR(PlacedPosition(pose, model.meshes[0].vertices[1]),
                          (DVec3{0.877583, 2.479426, 0.0}));
    CHECK(pose[1] == DMat4{1.0});
}

TEST_CASE("[0003-CA-07] at key 0 of action 0, the triangle of the synthetic model shows its front to +Z") {
    const Model model = Synthetic();
    const std::vector<DMat4> pose = PoseOfKey(model, ClipKey{0, 0});
    const ModelMesh& mesh = model.meshes[0];
    REQUIRE(mesh.indices.size() == 3);

    const DVec3 first = PlacedPosition(pose, mesh.vertices[mesh.indices[0]]);
    const DVec3 second = PlacedPosition(pose, mesh.vertices[mesh.indices[1]]);
    const DVec3 third = PlacedPosition(pose, mesh.vertices[mesh.indices[2]]);

    // The corners turn counterclockwise seen from +Z, as the normal of the file says.
    NEXUM_TEST_CHECK_NEAR(nexum::core::Cross(second - first, third - first), (DVec3{0.0, 0.0, 1.0}));
}

TEST_CASE("[0003-CA-07] an empty bone is the identity, also as a parent, and a parent after its child is "
          "placed first, in the same key") {
    Model model;
    // Bone 1 is empty and the parent of bone 2; bone 4 comes after its child, bone 3.
    model.bones = {Bone(-1, false), Bone(-1, true), Bone(1, false), Bone(4, false), Bone(-1, false)};
    // The keys of bones 0, 2, 3 and 4. Bone 4 turns 90 degrees around Z, so +X becomes +Y.
    model.clips = {Clip({{Key{Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {Key{Vec3{0.0F, 2.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {Key{Vec3{0.0F, 0.0F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F}}},
                         {Key{Vec3{10.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, Radians(90.0)}}}})};
    const std::vector<DMat4> pose = PoseOfKey(Checked(std::move(model)), ClipKey{0, 0});

    REQUIRE(pose.size() == 5);
    CHECK(pose[1] == DMat4{1.0});
    // Under the empty bone, the local matrix alone.
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[2]), (DVec3{0.0, 2.0, 0.0}));
    // Under bone 4 as it is at this key: moved to (10, 0, 0), and its child turned with it.
    NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[3]), (DVec3{10.0, 0.0, 3.0}));
    NEXUM_TEST_CHECK_NEAR(nexum::core::TransformDirection(pose[3], DVec3{1.0, 0.0, 0.0}),
                          (DVec3{0.0, 1.0, 0.0}));
}

TEST_CASE("[0003-CA-07] the reference is the first key of the first clip with keys, or the identity without "
          "keys") {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    const Key moved{Vec3{5.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};

    SUBCASE("action 0 has keys") {
        model.clips = {Clip({{moved, moved}, {moved, moved}})};
        CHECK(ReferenceKey(model) == std::optional{ClipKey{0, 0}});
    }
    SUBCASE("action 0 has none, and the next with keys gives the reference") {
        model.clips = {Clip({{}, {}}), Clip({{}, {}}), Clip({{moved}, {moved}})};
        CHECK(ReferenceKey(model) == std::optional{ClipKey{2, 0}});
        const std::vector<DMat4> pose = ReferencePose(Checked(model));
        REQUIRE(pose.size() == 2);
        NEXUM_TEST_CHECK_NEAR(TranslationOf(pose[1]), (DVec3{10.0, 0.0, 0.0}));
    }
    SUBCASE("no clip has keys") {
        model.clips = {Clip({{}, {}})};
        CHECK(ReferenceKey(model) == std::nullopt);
        CHECK(ReferencePose(Checked(model)) == std::vector{DMat4{1.0}, DMat4{1.0}});
    }
    SUBCASE("no clip at all") {
        CHECK(ReferenceKey(model) == std::nullopt);
        CHECK(ReferencePose(Checked(model)) == std::vector{DMat4{1.0}, DMat4{1.0}});
    }
}

TEST_CASE("[0003-CA-07] a normal is approximate when the turn between its two bones changes more than 0.1 "
          "degree from the reference key") {
    // In each case, the root stays still and the child turns around X: the turn between the two bones is the
    // turn of the child. Mesh 0 has two corners with the two bones, and mesh 1 none.
    SUBCASE("up to 0.099 degree, in every key, the normals are exact") {
        const Model model =
            RootAndChild({Still(1), Still(2)}, {{TurnAroundX(0.0)}, {TurnAroundX(0.05), TurnAroundX(0.099)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("0.101 degree in a single key makes the two corners approximate") {
        const Model model =
            RootAndChild({Still(1), Still(2)}, {{TurnAroundX(0.0)}, {TurnAroundX(0.05), TurnAroundX(0.101)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
    SUBCASE("the change counts from the reference key, and not from the identity") {
        const Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.3)}, {TurnAroundX(0.25)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("a change in the last clip counts") {
        const Model model = RootAndChild({Still(1), Still(1), Still(1)},
                                         {{TurnAroundX(0.0)}, {TurnAroundX(0.0)}, {TurnAroundX(-0.2)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
    SUBCASE("without keys in action 0, the reference is the first key of the next action with keys") {
        const Model model = RootAndChild({{}, Still(2)}, {{}, {TurnAroundX(5.0), TurnAroundX(5.05)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("two bones that turn together keep the normals exact") {
        const Key turnedRoot{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, Radians(30.0), Radians(90.0)}};
        const Model model = RootAndChild({Still(1), {turnedRoot}}, {Still(1), Still(1)});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("a turn of 180 degrees counts") {
        const Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.0)}, {TurnAroundX(180.0)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
}

TEST_CASE("[0003-CA-07] a model without keys, or without corners in different bones, has no approximate "
          "normal") {
    // With its keys, the child turns 1 degree, and the two corners of mesh 0 count.
    Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.0)}, {TurnAroundX(1.0)}});
    REQUIRE(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});

    SUBCASE("without keys") {
        for (ModelClip& clip : model.clips) {
            clip = Clip({{}, {}});
        }
        CHECK(CountApproximateNormals(Checked(model)) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("without corners in different bones") {
        model.meshes[0].vertices[0].normalBone = 1;
        CHECK(CountApproximateNormals(Checked(model)) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("without meshes") {
        model.meshes.clear();
        CHECK(CountApproximateNormals(model).empty());
    }
}

TEST_CASE("[0003-CA-07] the warning about the approximate normals says how many corners they are") {
    CHECK(ApproximateNormalWarning(0) == std::nullopt);
    CHECK(
        ApproximateNormalWarning(1) ==
        std::optional<std::string>{
            "1 corner has an approximate normal: the turn between the bone of the vertex and the bone of the "
            "normal changes more than 0.1 degrees from the first key, and a format with one bone per vertex, "
            "such as glTF, gets the normal exact only there"});
    CHECK(ApproximateNormalWarning(11415) ==
          std::optional<std::string>{
              "11415 corners have an approximate normal: the turn between the bone of the vertex and the "
              "bone of "
              "the normal changes more than 0.1 degrees from the first key, and a format with one bone per "
              "vertex, such as glTF, gets the normal exact only there"});
}
