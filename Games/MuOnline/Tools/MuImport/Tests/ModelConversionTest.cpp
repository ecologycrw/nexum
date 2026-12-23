// The conversion of the models to the model of the engine (CA-07 of slice 3). The expected values come from
// the knowledge center (docs/specs/formatos/modelos-bmd.md, "Vetores": the synthetic model, the quaternion of
// its rotation (0, 0, 0.5) and the local quaternions of the pose of three bones), from the plan of the slice
// (the 414 bytes of the synthetic model and the vertex (1, 0, 0) in action 0, key 1), and from a calculation
// apart, in Python, of the bytes of the synthetic model from the description of the format, without this
// code. The converted synthetic model is also placed by the pose of Engine/Animation, as the glTF places it.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Assets/MaterialTags.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"

namespace {

using muimport::convert::ConvertedModel;
using muimport::convert::ConvertModel;
using muimport::convert::kConversionVersion;
using muimport::formats::ReadModelBody;
using muimport::formats::SourceAction;
using muimport::formats::SourceBone;
using muimport::formats::SourceMesh;
using muimport::formats::SourceModel;
using muimport::formats::SourceNormal;
using muimport::formats::SourceTriangle;
using muimport::formats::SourceVertex;
using nexum::assets::ModelBone;
using nexum::assets::ModelClip;
using nexum::assets::ModelMaterial;
using nexum::assets::ModelVertex;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Quat;
using nexum::core::Sha256Digest;
using nexum::core::Vec2;
using nexum::core::Vec3;
namespace tags = mu::assets;

// The tolerance of the knowledge center for the pose, per value.
constexpr float kTolerance = 0.0001F;

[[nodiscard]] std::string TextOf(const Quat& rotation) {
    std::ostringstream text;
    text << '(' << rotation.x << ", " << rotation.y << ", " << rotation.z << ", " << rotation.w << ')';
    return text.str();
}

[[nodiscard]] std::string TextOf(const Vec3& vector) {
    std::ostringstream text;
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

[[nodiscard]] bool IsNear(float actual, float expected) {
    return std::abs(actual - expected) < kTolerance;
}

[[nodiscard]] bool IsNear(const Quat& actual, const Quat& expected) {
    return IsNear(actual.x, expected.x) && IsNear(actual.y, expected.y) && IsNear(actual.z, expected.z) &&
           IsNear(actual.w, expected.w);
}

[[nodiscard]] bool IsNear(const Vec3& actual, const Vec3& expected) {
    return IsNear(actual.x, expected.x) && IsNear(actual.y, expected.y) && IsNear(actual.z, expected.z);
}

[[nodiscard]] std::string TextOf(const DVec3& vector) {
    std::ostringstream text;
    text.precision(9);
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

[[nodiscard]] bool IsNear(const DVec3& actual, const DVec3& expected) {
    const double tolerance{kTolerance};
    return std::abs(actual.x - expected.x) < tolerance && std::abs(actual.y - expected.y) < tolerance &&
           std::abs(actual.z - expected.z) < tolerance;
}

// The pose of the engine at the key `key` of action 0 of the model.
[[nodiscard]] std::vector<DMat4> PoseOfAction0(const nexum::assets::Model& model, std::size_t key) {
    std::vector<DMat4> pose(model.bones.size(), DMat4{0.0});
    nexum::animation::PoseOfKey(nexum::animation::Skeleton(model.bones), model.clips[0], key, pose);
    return pose;
}

// The synthetic model and the SHA-256 of its file of version 0x0A, which the knowledge center gives.
[[nodiscard]] SourceModel SyntheticSource() {
    auto model = ReadModelBody(muimport::tests::SyntheticModelBody());
    REQUIRE(model.has_value());
    return std::move(*model);
}

[[nodiscard]] Sha256Digest SyntheticDigest() {
    return nexum::core::Sha256Of(muimport::tests::PlainModelFile(muimport::tests::SyntheticModelBody()));
}

// A digest that no test reads.
[[nodiscard]] Sha256Digest AnyDigest() {
    return nexum::core::Sha256Of({});
}

// A bone with keys: one position and one set of Euler angles per key of every action, one after the other.
[[nodiscard]] SourceBone AnimatedBone(std::string name, std::int16_t parent, std::vector<Vec3> positions,
                                      std::vector<Vec3> rotations) {
    SourceBone bone;
    bone.name = std::move(name);
    bone.parent = parent;
    bone.positions = std::move(positions);
    bone.rotations = std::move(rotations);
    return bone;
}

[[nodiscard]] SourceBone EmptyBone() {
    SourceBone bone;
    bone.empty = true;
    return bone;
}

[[nodiscard]] SourceAction Action(std::uint16_t keyCount, bool lockRoot, std::size_t firstKey) {
    SourceAction action;
    action.keyCount = keyCount;
    action.lockRoot = lockRoot;
    action.firstKey = firstKey;
    return action;
}

[[nodiscard]] SourceTriangle Triangle(std::array<std::int16_t, 3> vertices,
                                      std::array<std::int16_t, 3> normals, std::array<std::int16_t, 3> uvs) {
    SourceTriangle triangle;
    triangle.vertices = vertices;
    triangle.normals = normals;
    triangle.uvs = uvs;
    return triangle;
}

[[nodiscard]] SourceMesh NamedMesh(std::string textureName, std::int16_t texture) {
    SourceMesh mesh;
    mesh.textureName = std::move(textureName);
    mesh.texture = texture;
    return mesh;
}

[[nodiscard]] ModelBone Bone(std::string name, std::int16_t parent, bool empty) {
    ModelBone bone;
    bone.name = std::move(name);
    bone.parent = parent;
    bone.empty = empty;
    return bone;
}

[[nodiscard]] ModelVertex Vertex(Vec3 position, Vec3 normal, Vec2 uv, std::uint16_t positionBone,
                                 std::uint16_t normalBone) {
    ModelVertex vertex;
    vertex.position = position;
    vertex.normal = normal;
    vertex.uv = uv;
    vertex.positionBone = positionBone;
    vertex.normalBone = normalBone;
    return vertex;
}

[[nodiscard]] ModelMaterial Material(std::string texture, std::uint32_t marks) {
    ModelMaterial material;
    material.texture = std::move(texture);
    material.tags = marks;
    return material;
}

// The model of the engine accepts what the conversion gives.
void CheckWritable(const ConvertedModel& converted) {
    const auto bytes = nexum::assets::WriteModel(converted.model);
    INFO((bytes ? std::string{} : bytes.error().message));
    CHECK(bytes.has_value());
}

} // namespace

// A macro, and not a function, so that a failure names the line of the test.
#define NEXUM_TEST_CHECK_NEAR(actual, expected) CHECK_MESSAGE(IsNear((actual), (expected)), TextOf(actual))

TEST_CASE("[0003-CA-07] the synthetic model becomes the 414 bytes that a calculation apart gives") {
    ConvertedModel converted = ConvertModel(SyntheticSource(), SyntheticDigest());
    CHECK(converted.warnings.empty());
    // The calculation apart wrote the conversion version of slice 3, 1, in the bytes 12 to 15 of the header,
    // and a new version changes only them: the version that the conversion gives is checked here, and the
    // bytes with the version of the calculation.
    CHECK(converted.model.conversionVersion == kConversionVersion);
    converted.model.conversionVersion = 1;

    const auto bytes = nexum::assets::WriteModel(converted.model);
    REQUIRE(bytes.has_value());

    // 52 bytes of the header, 22 of SKEL, 176 of CLIP, 24 of MATL and 140 of MESH (the plan of the slice).
    CHECK(bytes->size() == 414);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(*bytes)) ==
          "add97b15df04e45da40d0c138d5299b8ad1574c944b06b4616b4818f75b05cc6");
    const auto back = nexum::assets::ParseModel(*bytes);
    REQUIRE(back.has_value());
    CHECK(*back == converted.model);
}

TEST_CASE("[0003-CA-07] the synthetic model keeps its bones, its clips, its material and its triangle") {
    const nexum::assets::Model model = ConvertModel(SyntheticSource(), SyntheticDigest()).model;

    CHECK(model.conversionVersion == kConversionVersion);
    CHECK(model.source == SyntheticDigest());
    // The dummy keeps its index, without a name, a parent or keys.
    CHECK(model.bones == std::vector{Bone("raiz", -1, false), Bone("", -1, true)});

    REQUIRE(model.clips.size() == 2);
    const ModelClip& first = model.clips[0];
    CHECK_FALSE(first.lockRootXY);
    CHECK(first.keyCount == 2);
    CHECK(first.positions == std::vector{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 2.0F, 0.0F}});
    CHECK(first.eulerAngles == std::vector{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.5F}});
    REQUIRE(first.rotations.size() == 2);
    CHECK(first.rotations[0] == Quat{});
    NEXUM_TEST_CHECK_NEAR(first.rotations[1], (Quat{0.0F, 0.0F, 0.247404F, 0.968912F}));
    // The second locks the root; the 9 of the positions of the root in the file is not a key.
    const ModelClip& second = model.clips[1];
    CHECK(second.lockRootXY);
    CHECK(second.keyCount == 2);
    CHECK(second.positions == std::vector{Vec3{1.0F, 0.0F, 0.0F}, Vec3{1.0F, 2.0F, 0.0F}});
    CHECK(second.eulerAngles == first.eulerAngles);
    CHECK(second.rotations == first.rotations);

    CHECK(model.materials == std::vector{Material("tri_R.jpg", tags::kMaterialMayGlow)});
    REQUIRE(model.meshes.size() == 1);
    CHECK(model.meshes[0].material == 0);
    const Vec3 up{0.0F, 0.0F, 1.0F};
    CHECK(model.meshes[0].vertices ==
          std::vector{Vertex(Vec3{0.0F, 0.0F, 0.0F}, up, Vec2{0.0F, 0.0F}, 0, 0),
                      Vertex(Vec3{1.0F, 0.0F, 0.0F}, up, Vec2{1.0F, 0.0F}, 0, 0),
                      Vertex(Vec3{0.0F, 1.0F, 0.0F}, up, Vec2{0.0F, 1.0F}, 0, 0)});
    CHECK(model.meshes[0].indices == std::vector<std::uint32_t>{0, 1, 2});
}

TEST_CASE(
    "[0003-CA-07] the key 1 of action 0 takes the vertex (1, 0, 0) of the synthetic model to its place") {
    const ModelClip clip = ConvertModel(SyntheticSource(), SyntheticDigest()).model.clips[0];

    // The root turns and then moves, and it is the only bone: (0.877583, 2.479426, 0) in the plan.
    const Vec3 placed = clip.rotations[1] * Vec3{1.0F, 0.0F, 0.0F} + clip.positions[1];

    NEXUM_TEST_CHECK_NEAR(placed, (Vec3{0.877583F, 2.479426F, 0.0F}));
}

TEST_CASE(
    "[0003-CA-07] the pose of the engine takes the vertex (1, 0, 0) of the converted synthetic model to its "
    "place at key 1 of action 0, and leaves the dummy at the identity") {
    const nexum::assets::Model model = ConvertModel(SyntheticSource(), SyntheticDigest()).model;
    const std::vector<DMat4> pose = PoseOfAction0(model, 1);

    REQUIRE(pose.size() == 2);
    // The plan of the slice: (0.877583, 2.479426, 0).
    NEXUM_TEST_CHECK_NEAR(nexum::animation::PlacedPosition(pose, model.meshes[0].vertices[1]),
                          (DVec3{0.877583, 2.479426, 0.0}));
    CHECK(pose[1] == DMat4{1.0});
}

TEST_CASE("[0003-CA-07] at key 0 of action 0, the pose of the engine shows the front of the triangle of the "
          "converted synthetic model to +Z") {
    const nexum::assets::Model model = ConvertModel(SyntheticSource(), SyntheticDigest()).model;
    const std::vector<DMat4> pose = PoseOfAction0(model, 0);
    const nexum::assets::ModelMesh& mesh = model.meshes[0];
    REQUIRE(mesh.indices.size() == 3);

    const DVec3 first = nexum::animation::PlacedPosition(pose, mesh.vertices[mesh.indices[0]]);
    const DVec3 second = nexum::animation::PlacedPosition(pose, mesh.vertices[mesh.indices[1]]);
    const DVec3 third = nexum::animation::PlacedPosition(pose, mesh.vertices[mesh.indices[2]]);

    // The corners turn counterclockwise seen from +Z, as the normal of the file says.
    NEXUM_TEST_CHECK_NEAR(nexum::core::Cross(second - first, third - first), (DVec3{0.0, 0.0, 1.0}));
}

TEST_CASE("[0003-CA-07] the Euler angles become the quaternions Rz × Ry × Rx of the pose of three bones") {
    SourceModel source;
    source.actions = {Action(1, false, 0)};
    source.bones = {
        AnimatedBone("raiz", -1, {Vec3{10.0F, 20.0F, 30.0F}}, {Vec3{0.3F, -0.4F, 0.5F}}),
        AnimatedBone("filho", 0, {Vec3{4.0F, -1.0F, 2.0F}}, {Vec3{-0.6F, 0.2F, 0.7F}}),
        AnimatedBone("neto", 1, {Vec3{0.5F, 3.0F, -2.0F}}, {Vec3{0.8F, 0.9F, -0.1F}}),
    };

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    REQUIRE(converted.model.clips.size() == 1);
    const ModelClip& clip = converted.model.clips[0];
    REQUIRE(clip.rotations.size() == 3);
    NEXUM_TEST_CHECK_NEAR(clip.rotations[0], (Quat{0.190506F, -0.154097F, 0.268515F, 0.931591F}));
    NEXUM_TEST_CHECK_NEAR(clip.rotations[1], (Quat{-0.308920F, -0.011235F, 0.353660F, 0.882817F}));
    NEXUM_TEST_CHECK_NEAR(clip.rotations[2], (Quat{0.370236F, 0.382604F, -0.210623F, 0.819865F}));
    // The Euler angles and the positions stay as the file gives them.
    CHECK(clip.eulerAngles ==
          std::vector{Vec3{0.3F, -0.4F, 0.5F}, Vec3{-0.6F, 0.2F, 0.7F}, Vec3{0.8F, 0.9F, -0.1F}});
    CHECK(clip.positions ==
          std::vector{Vec3{10.0F, 20.0F, 30.0F}, Vec3{4.0F, -1.0F, 2.0F}, Vec3{0.5F, 3.0F, -2.0F}});
    CHECK(converted.model.bones ==
          std::vector{Bone("raiz", -1, false), Bone("filho", 0, false), Bone("neto", 1, false)});
    CheckWritable(converted);
}

TEST_CASE("[0003-CA-07] each combination of a vertex, a normal and a UV becomes one vertex, in the order it "
          "first comes") {
    SourceModel source;
    source.bones = {AnimatedBone("a", -1, {}, {}), AnimatedBone("b", 0, {}, {})};
    SourceMesh mesh = NamedMesh("pele.jpg", 0);
    // The vertex 4, the normal 2 and the UV 4 are given by no corner.
    mesh.vertices = {SourceVertex{0, Vec3{0.0F, 0.0F, 0.0F}}, SourceVertex{1, Vec3{1.0F, 0.0F, 0.0F}},
                     SourceVertex{0, Vec3{0.0F, 1.0F, 0.0F}}, SourceVertex{1, Vec3{1.0F, 1.0F, 0.0F}},
                     SourceVertex{0, Vec3{5.0F, 5.0F, 5.0F}}};
    mesh.normals = {SourceNormal{0, Vec3{0.0F, 0.0F, 1.0F}}, SourceNormal{1, Vec3{0.0F, 1.0F, 0.0F}},
                    SourceNormal{0, Vec3{1.0F, 0.0F, 0.0F}}};
    mesh.uvs = {Vec2{0.0F, 0.0F}, Vec2{1.0F, 0.0F}, Vec2{0.0F, 1.0F}, Vec2{1.0F, 1.0F}, Vec2{0.5F, 0.5F}};
    mesh.triangles = {
        Triangle({0, 1, 2}, {0, 0, 0}, {0, 1, 2}),
        // The first and the third corners repeat combinations of the first triangle.
        Triangle({1, 3, 2}, {0, 1, 0}, {1, 3, 2}),
        // The vertex 2 with another normal, and then two combinations already seen.
        Triangle({2, 1, 0}, {1, 0, 0}, {2, 1, 0}),
        // The vertex 0 and the normal 0 with another UV.
        Triangle({0, 1, 2}, {0, 0, 0}, {3, 1, 2}),
    };
    // A mesh without triangles stays in the list.
    source.meshes = {mesh, NamedMesh("vazia.jpg", 1)};

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    REQUIRE(converted.model.meshes.size() == 2);
    const nexum::assets::ModelMesh& first = converted.model.meshes[0];
    // Each vertex keeps the bone of its position and the bone of its normal: the second, the vertex 1 in bone
    // 1 with the normal 0 in bone 0.
    CHECK(first.vertices ==
          std::vector{
              Vertex(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec2{0.0F, 0.0F}, 0, 0),
              Vertex(Vec3{1.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec2{1.0F, 0.0F}, 1, 0),
              Vertex(Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec2{0.0F, 1.0F}, 0, 0),
              Vertex(Vec3{1.0F, 1.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec2{1.0F, 1.0F}, 1, 1),
              Vertex(Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}, Vec2{0.0F, 1.0F}, 0, 1),
              Vertex(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec2{1.0F, 1.0F}, 0, 0),
          });
    // The corners keep the order 0, 1, 2 of each triangle.
    CHECK(first.indices == std::vector<std::uint32_t>{0, 1, 2, 1, 3, 2, 4, 1, 0, 5, 1, 2});
    CHECK(converted.model.meshes[1].material == 1);
    CHECK(converted.model.meshes[1].vertices.empty());
    CHECK(converted.model.meshes[1].indices.empty());
    CheckWritable(converted);
}

TEST_CASE(
    "[0003-CA-07] each action becomes a clip with its lock of the root and its keys, even without keys") {
    SourceModel source;
    // Action 0 has 1 key, action 1 none, and action 2 has 2 keys and locks the root: each bone with keys
    // has 3 of them.
    source.actions = {Action(1, false, 0), Action(0, false, 1), Action(2, true, 1)};
    source.bones = {
        EmptyBone(),
        AnimatedBone("a", -1, {Vec3{10.0F, 0.0F, 0.0F}, Vec3{11.0F, 0.0F, 0.0F}, Vec3{12.0F, 0.0F, 0.0F}},
                     {Vec3{0.1F, 0.0F, 0.0F}, Vec3{0.2F, 0.0F, 0.0F}, Vec3{0.3F, 0.0F, 0.0F}}),
        AnimatedBone("b", 1, {Vec3{20.0F, 0.0F, 0.0F}, Vec3{21.0F, 0.0F, 0.0F}, Vec3{22.0F, 0.0F, 0.0F}},
                     {Vec3{0.0F, 0.4F, 0.0F}, Vec3{0.0F, 0.5F, 0.0F}, Vec3{0.0F, 0.6F, 0.0F}}),
    };

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    const std::vector<ModelClip>& clips = converted.model.clips;
    REQUIRE(clips.size() == 3);
    // The empty bone has no keys: the keys of a clip are those of bone 1 and then those of bone 2.
    CHECK_FALSE(clips[0].lockRootXY);
    CHECK(clips[0].keyCount == 1);
    CHECK(clips[0].positions == std::vector{Vec3{10.0F, 0.0F, 0.0F}, Vec3{20.0F, 0.0F, 0.0F}});
    CHECK(clips[0].eulerAngles == std::vector{Vec3{0.1F, 0.0F, 0.0F}, Vec3{0.0F, 0.4F, 0.0F}});
    CHECK_FALSE(clips[1].lockRootXY);
    CHECK(clips[1].keyCount == 0);
    CHECK(clips[1].positions.empty());
    CHECK(clips[1].rotations.empty());
    CHECK(clips[1].eulerAngles.empty());
    CHECK(clips[2].lockRootXY);
    CHECK(clips[2].keyCount == 2);
    CHECK(clips[2].positions == std::vector{Vec3{11.0F, 0.0F, 0.0F}, Vec3{12.0F, 0.0F, 0.0F},
                                            Vec3{21.0F, 0.0F, 0.0F}, Vec3{22.0F, 0.0F, 0.0F}});
    CHECK(clips[2].eulerAngles == std::vector{Vec3{0.2F, 0.0F, 0.0F}, Vec3{0.3F, 0.0F, 0.0F},
                                              Vec3{0.0F, 0.5F, 0.0F}, Vec3{0.0F, 0.6F, 0.0F}});
    // A turn of a radians around X is (sin(a/2), 0, 0, cos(a/2)); around Y, (0, sin(a/2), 0, cos(a/2)).
    REQUIRE(clips[2].rotations.size() == 4);
    NEXUM_TEST_CHECK_NEAR(clips[2].rotations[0], (Quat{std::sin(0.1F), 0.0F, 0.0F, std::cos(0.1F)}));
    NEXUM_TEST_CHECK_NEAR(clips[2].rotations[1], (Quat{std::sin(0.15F), 0.0F, 0.0F, std::cos(0.15F)}));
    NEXUM_TEST_CHECK_NEAR(clips[2].rotations[2], (Quat{0.0F, std::sin(0.25F), 0.0F, std::cos(0.25F)}));
    NEXUM_TEST_CHECK_NEAR(clips[2].rotations[3], (Quat{0.0F, std::sin(0.3F), 0.0F, std::cos(0.3F)}));
    CheckWritable(converted);
}

TEST_CASE("[0003-CA-07] the bones keep their index, their parent and whether they are empty") {
    SourceModel source;
    source.actions = {Action(1, false, 0)};
    const std::vector one{Vec3{0.0F, 0.0F, 0.0F}};
    // Two roots (0 and 4), a dummy (1) as a parent, and a parent (4) after its child (3).
    source.bones = {AnimatedBone("a", -1, one, one), EmptyBone(), AnimatedBone("c", 1, one, one),
                    AnimatedBone("d", 4, one, one), AnimatedBone("e", -1, one, one)};

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    CHECK(converted.model.bones == std::vector{Bone("a", -1, false), Bone("", -1, true), Bone("c", 1, false),
                                               Bone("d", 4, false), Bone("e", -1, false)});
    REQUIRE(converted.model.clips.size() == 1);
    CHECK(converted.model.clips[0].positions.size() == 4);
    CHECK(converted.warnings.empty());
    CheckWritable(converted);
}

TEST_CASE("[0003-CA-07] each mesh gives the material of its texture, and uses the material of its texture "
          "index") {
    SourceModel source;
    // The second mesh gives the texture index of the first, which the reading accepted with a warning.
    source.meshes = {NamedMesh("a_DT.tga", 0), NamedMesh("hid_b.jpg", 0)};

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    CHECK(converted.model.materials == std::vector{Material("a_DT.tga", tags::kMaterialTexturedCopy),
                                                   Material("hid_b.jpg", tags::kMaterialHiddenMesh)});
    REQUIRE(converted.model.meshes.size() == 2);
    CHECK(converted.model.meshes[0].material == 0);
    CHECK(converted.model.meshes[1].material == 0);
    CheckWritable(converted);
}

TEST_CASE("[0003-CA-07] a name outside printable ASCII is kept with %XX, and the conversion says where") {
    SourceModel source;
    source.actions = {Action(0, false, 0)};
    source.bones = {AnimatedBone("osso%1", -1, {}, {}), AnimatedBone("ok", 0, {}, {})};
    // The marks come from the name as it came: the letter R after the first underscore.
    source.meshes = {NamedMesh("p\xE9"
                               "le_R.jpg",
                               0)};

    const ConvertedModel converted = ConvertModel(source, AnyDigest());

    CHECK(converted.model.materials == std::vector{Material("p%E9le_R.jpg", tags::kMaterialMayGlow)});
    CHECK(converted.model.bones == std::vector{Bone("osso%251", -1, false), Bone("ok", 0, false)});
    // In the order of the file: the meshes, and then the bones.
    CHECK(converted.warnings ==
          std::vector<std::string>{"the name of the texture of mesh 0 is kept as \"p%E9le_R.jpg\", with each "
                                   "byte outside printable ASCII and each % written as %XX",
                                   "the name of bone 0 is kept as \"osso%251\", with each byte outside "
                                   "printable ASCII and each % written as %XX"});
    CheckWritable(converted);
}
