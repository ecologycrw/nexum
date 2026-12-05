// The reading of the body of the model files (CA-05 and CA-06 of slice 3), from
// docs/specs/formatos/modelos-bmd.md of the knowledge center ("Estrutura", "Leitura passo a passo", "Cuidados
// com os arquivos reais" and "Modelo sintético completo"): the synthetic body with the offsets the knowledge
// center gives, each refusal with its exact reason, and the unusual cases of the real files, with and without
// a warning. The places in the synthetic body: the mesh from byte 38 (its vertices from 48, its normal from
// 96, its UVs from 116, its triangle from 140 and the name of its texture from 204), the actions from 236
// (the positions of the root of the second from 242) and the bones from 266 (the parent of the first at 299
// and its keys from 301).
#include <bit>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "ModelBodyWriter.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "SyntheticModel.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::ReadModelBody;
using muimport::formats::SourceAction;
using muimport::formats::SourceBone;
using muimport::formats::SourceMesh;
using muimport::formats::SourceModel;
using muimport::formats::SourceNormal;
using muimport::formats::SourceTriangle;
using muimport::formats::SourceVertex;
using muimport::tests::BodyAction;
using muimport::tests::BodyBone;
using muimport::tests::BodyDescription;
using muimport::tests::BodyMesh;
using muimport::tests::BodyPoint;
using muimport::tests::BodyTriangle;
using muimport::tests::SyntheticModelBody;
using muimport::tests::WriteModelBody;
using nexum::core::Vec2;
using nexum::core::Vec3;

constexpr float kNotANumber = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

[[nodiscard]] SourceModel Read(std::span<const std::byte> body) {
    auto model = ReadModelBody(body);
    const std::string reason = model ? std::string{} : model.error().message;
    INFO(reason);
    REQUIRE(model.has_value());
    return std::move(*model);
}

[[nodiscard]] std::string Refusal(std::span<const std::byte> body) {
    const auto model = ReadModelBody(body);
    REQUIRE_FALSE(model.has_value());
    return model.error().message;
}

[[nodiscard]] Bytes FirstBytes(const Bytes& bytes, std::size_t count) {
    return {bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(count)};
}

// Writes `value` at `offset`, the lowest byte first, as the body keeps its numbers.
template <typename Value>
void Put(Bytes& bytes, std::size_t offset, Value value) {
    using Bits = std::make_unsigned_t<std::conditional_t<std::is_same_v<Value, float>, std::int32_t, Value>>;
    std::uint64_t bits = std::bit_cast<Bits>(value);
    for (std::size_t index = 0; index < sizeof(Bits); ++index) {
        bytes[offset + index] = static_cast<std::byte>(bits & 0xFFU);
        bits >>= 8U;
    }
}

// The synthetic body with one value changed.
template <typename Value>
[[nodiscard]] Bytes SyntheticWith(std::size_t offset, Value value) {
    Bytes body = SyntheticModelBody();
    Put(body, offset, value);
    return body;
}

// The synthetic model as the reading gives it.
[[nodiscard]] SourceModel ExpectedSynthetic() {
    SourceModel model;
    model.name = "teste";
    SourceMesh mesh;
    mesh.vertices = {SourceVertex{.bone = 0, .position = Vec3{0.0F, 0.0F, 0.0F}},
                     SourceVertex{.bone = 0, .position = Vec3{1.0F, 0.0F, 0.0F}},
                     SourceVertex{.bone = 0, .position = Vec3{0.0F, 1.0F, 0.0F}}};
    mesh.normals = {SourceNormal{.bone = 0, .normal = Vec3{0.0F, 0.0F, 1.0F}}};
    mesh.uvs = {Vec2{0.0F, 0.0F}, Vec2{1.0F, 0.0F}, Vec2{0.0F, 1.0F}};
    mesh.triangles = {SourceTriangle{.vertices = {0, 1, 2}, .normals = {0, 0, 0}, .uvs = {0, 1, 2}}};
    mesh.texture = 0;
    mesh.textureName = "tri_R.jpg";
    model.meshes = {mesh};
    model.actions = {SourceAction{.keyCount = 2, .lockRoot = false, .firstKey = 0},
                     SourceAction{.keyCount = 2, .lockRoot = true, .firstKey = 2}};
    SourceBone root;
    root.name = "raiz";
    root.parent = -1;
    root.positions = {Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 2.0F, 0.0F}, Vec3{1.0F, 0.0F, 0.0F},
                      Vec3{1.0F, 2.0F, 0.0F}};
    root.rotations = {Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.5F}, Vec3{0.0F, 0.0F, 0.0F},
                      Vec3{0.0F, 0.0F, 0.5F}};
    SourceBone dummy;
    dummy.empty = true;
    model.bones = {root, dummy};
    return model;
}

// A mesh of one triangle on 3 vertices of the bone 0, with one normal and one UV.
[[nodiscard]] BodyMesh TriangleMesh(std::int16_t texture, std::string textureName) {
    BodyMesh mesh;
    mesh.vertices = {BodyPoint{0, {0.0F, 0.0F, 0.0F}}, BodyPoint{0, {1.0F, 0.0F, 0.0F}},
                     BodyPoint{0, {0.0F, 1.0F, 0.0F}}};
    mesh.normals = {BodyPoint{0, {0.0F, 0.0F, 1.0F}}};
    mesh.uvs = {{0.0F, 0.0F}};
    mesh.triangles = {BodyTriangle{3, {0, 1, 2, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}};
    mesh.texture = texture;
    mesh.textureName = std::move(textureName);
    return mesh;
}

[[nodiscard]] BodyBone Bone(std::string name, std::int16_t parent, std::vector<float> keys = {}) {
    return BodyBone{false, std::move(name), parent, std::move(keys)};
}

[[nodiscard]] BodyBone EmptyBone() {
    return BodyBone{true, "", -1, {}};
}

// The floats of the keys of a bone, from the keys of each part in order: for each action with keys, its
// positions and then its rotations.
[[nodiscard]] std::vector<float> KeyFloats(std::initializer_list<std::vector<Vec3>> parts) {
    std::vector<float> floats;
    for (const std::vector<Vec3>& part : parts) {
        for (const Vec3& key : part) {
            floats.insert(floats.end(), {key.x, key.y, key.z});
        }
    }
    return floats;
}

// The synthetic body.

TEST_CASE("[0003-CA-05] the synthetic body reads as the knowledge center describes it") {
    const Bytes body = SyntheticModelBody();
    REQUIRE(body.size() == muimport::tests::kSyntheticBodySize);
    const SourceModel model = Read(body);
    CHECK(model == ExpectedSynthetic());
    // The positions of the root that follow the second action, all of them 9, are skipped.
    for (const SourceBone& bone : model.bones) {
        for (const Vec3& key : bone.positions) {
            CHECK(key != Vec3{9.0F, 9.0F, 9.0F});
        }
    }
}

TEST_CASE("[0003-CA-05] in the synthetic body the actions start at byte 236 and the bones at byte 266, "
          "after the skipped positions of the root") {
    const Bytes body = SyntheticModelBody();
    CHECK(Refusal(FirstBytes(body, 236)) ==
          "in the body, the data is cut in the actions: 2 items of 3 bytes from byte 236, "
          "but the data ends at byte 236");
    CHECK(Refusal(FirstBytes(body, 242)) ==
          "in the body, the data is cut in the root positions of action 1: 24 bytes from byte 242, "
          "but the data ends at byte 242");
    CHECK(Refusal(FirstBytes(body, 266)) ==
          "in the body, the data is cut in the bones: 2 items of 1 byte from byte 266, "
          "but the data ends at byte 266");
}

// The refusals.

TEST_CASE("[0003-CA-05] a body cut at any byte is refused as cut") {
    const Bytes body = SyntheticModelBody();
    for (std::size_t size = 0; size < body.size(); ++size) {
        CAPTURE(size);
        CHECK(Refusal(FirstBytes(body, size)).starts_with("in the body, the data is cut in "));
    }
    CHECK(Refusal(FirstBytes(body, 0)) ==
          "in the body, the data is cut in the name of the model: 32 bytes from byte 0, "
          "but the data ends at byte 0");
    CHECK(Refusal(FirstBytes(body, 37)) ==
          "in the body, the data is cut in the action count: 2 bytes from byte 36, "
          "but the data ends at byte 37");
    // A mesh has at least 42 bytes: its header and the name of its texture.
    CHECK(Refusal(FirstBytes(body, 60)) ==
          "in the body, the data is cut in the meshes: 1 item of 42 bytes from byte 38, "
          "but the data ends at byte 60");
    CHECK(Refusal(FirstBytes(body, 90)) ==
          "in the body, the data is cut in the vertices of mesh 0: 3 items of 16 bytes from byte 48, "
          "but the data ends at byte 90");
    CHECK(Refusal(FirstBytes(body, 210)) ==
          "in the body, the data is cut in the texture name of mesh 0: 32 bytes from byte 204, "
          "but the data ends at byte 210");
    CHECK(Refusal(FirstBytes(body, 300)) ==
          "in the body, the data is cut in the parent of bone 0: 2 bytes from byte 299, "
          "but the data ends at byte 300");
    CHECK(Refusal(FirstBytes(body, 397)) ==
          "in the body, the data is cut in the first byte of bone 1: 1 byte from byte 397, "
          "but the data ends at byte 397");
}

TEST_CASE("[0003-CA-05] a negative count is refused") {
    struct Case {
        std::size_t offset;
        std::int16_t value;
        std::string_view reason;
    };
    for (const Case& refused : {Case{32, -1, "in the body, the model declares -1 meshes"},
                                Case{34, -1, "in the body, the model declares -1 bones"},
                                Case{36, -32768, "in the body, the model declares -32768 actions"},
                                Case{38, -1, "in the body, mesh 0 declares -1 vertices"},
                                Case{40, -1, "in the body, mesh 0 declares -1 normals"},
                                Case{42, -1, "in the body, mesh 0 declares -1 UVs"},
                                Case{44, -1, "in the body, mesh 0 declares -1 triangles"},
                                Case{236, -1, "in the body, action 0 declares -1 keys"}}) {
        CAPTURE(refused.offset);
        CHECK(Refusal(SyntheticWith(refused.offset, refused.value)) == refused.reason);
    }
}

TEST_CASE("[0003-CA-05] a count above a limit of the original game is refused") {
    CHECK(Refusal(SyntheticWith(32, std::int16_t{51})) ==
          "in the body, the model declares 51 meshes, more than the 50 of the original game");
    CHECK(Refusal(SyntheticWith(34, std::int16_t{201})) ==
          "in the body, the model declares 201 bones, more than the 200 of the original game");
    CHECK(Refusal(SyntheticWith(38, std::int16_t{15001})) ==
          "in the body, mesh 0 declares 15001 vertices, more than the 15000 of the original game");
}

TEST_CASE("[0003-CA-05] the limits of the original game themselves are accepted") {
    SUBCASE("50 meshes") {
        BodyDescription description;
        for (std::int16_t index = 0; index < 50; ++index) {
            BodyMesh mesh;
            mesh.texture = index;
            description.meshes.push_back(mesh);
        }
        CHECK(Read(WriteModelBody(description)).meshes.size() == 50);
    }
    SUBCASE("200 bones") {
        BodyDescription description;
        description.bones.assign(200, EmptyBone());
        CHECK(Read(WriteModelBody(description)).bones.size() == 200);
    }
    SUBCASE("15,000 vertices in a mesh") {
        BodyDescription description;
        BodyMesh mesh;
        mesh.vertices.assign(15'000, BodyPoint{0, {1.0F, 2.0F, 3.0F}});
        description.meshes = {mesh};
        description.bones = {Bone("raiz", -1)};
        CHECK(Read(WriteModelBody(description)).meshes[0].vertices.size() == 15'000);
    }
}

TEST_CASE("[0003-CA-05] a count whose items do not fit in the bytes that are left is refused "
          "before they are read") {
    struct Case {
        std::size_t offset;
        std::int16_t value;
        std::string_view cut;
    };
    // Each body ends at byte 398.
    for (const Case& refused : {
             Case{32, 50, "the meshes: 50 items of 42 bytes from byte 38"},
             Case{34, 200, "the bones: 200 items of 1 byte from byte 266"},
             Case{36, 32767, "the actions: 32767 items of 3 bytes from byte 236"},
             Case{38, 15000, "the vertices of mesh 0: 15000 items of 16 bytes from byte 48"},
             Case{40, 32767, "the normals of mesh 0: 32767 items of 20 bytes from byte 96"},
             Case{42, 32767, "the UVs of mesh 0: 32767 items of 8 bytes from byte 116"},
             Case{44, 32767, "the triangles of mesh 0: 32767 items of 64 bytes from byte 140"},
             // 32,767 keys in the first action and 2 in the second.
             Case{236, 32767, "the keys of bone 0: 32769 items of 24 bytes from byte 301"},
             Case{239, 32767, "the root positions of action 1: 393204 bytes from byte 242"},
         }) {
        CAPTURE(refused.offset);
        CHECK(Refusal(SyntheticWith(refused.offset, refused.value)) == "in the body, the data is cut in " +
                                                                           std::string(refused.cut) +
                                                                           ", but the data ends at byte 398");
    }
}

TEST_CASE("[0003-CA-05] a triangle that does not have 3 corners is refused") {
    CHECK(Refusal(SyntheticWith(140, std::int8_t{4})) ==
          "in the body, triangle 0 of mesh 0 has 4 corners, not 3");
    CHECK(Refusal(SyntheticWith(140, std::int8_t{0})) ==
          "in the body, triangle 0 of mesh 0 has 0 corners, not 3");
    CHECK(Refusal(SyntheticWith(140, std::int8_t{-1})) ==
          "in the body, triangle 0 of mesh 0 has -1 corners, not 3");
}

TEST_CASE("[0003-CA-05] a corner that gives a vertex, a normal or a UV the mesh does not have is refused") {
    CHECK(Refusal(SyntheticWith(146, std::int16_t{3})) ==
          "in the body, triangle 0 of mesh 0 uses the vertex 3, but the mesh has 3 vertices");
    CHECK(Refusal(SyntheticWith(142, std::int16_t{-1})) ==
          "in the body, triangle 0 of mesh 0 uses the vertex -1, but the mesh has 3 vertices");
    CHECK(Refusal(SyntheticWith(152, std::int16_t{1})) ==
          "in the body, triangle 0 of mesh 0 uses the normal 1, but the mesh has 1 normal");
    CHECK(Refusal(SyntheticWith(158, std::int16_t{3})) ==
          "in the body, triangle 0 of mesh 0 uses the UV 3, but the mesh has 3 UVs");
}

TEST_CASE("[0003-CA-05] a texture index that is not one of the meshes is refused") {
    CHECK(Refusal(SyntheticWith(46, std::int16_t{1})) ==
          "in the body, mesh 0 gives the texture index 1, but the model has 1 mesh");
    CHECK(Refusal(SyntheticWith(46, std::int16_t{-1})) ==
          "in the body, mesh 0 gives the texture index -1, but the model has 1 mesh");
}

TEST_CASE("[0003-CA-05] a parent that is neither -1 nor another bone of the model is refused") {
    CHECK(Refusal(SyntheticWith(299, std::int16_t{2})) ==
          "in the body, bone 0 has the parent 2, but the model has 2 bones");
    CHECK(Refusal(SyntheticWith(299, std::int16_t{-2})) ==
          "in the body, bone 0 has the parent -2, but the model has 2 bones");
    CHECK(Refusal(SyntheticWith(299, std::int16_t{0})) == "in the body, bone 0 is its own parent");
}

TEST_CASE("[0003-CA-05] parents that make a cycle are refused") {
    BodyDescription pair;
    pair.bones = {Bone("a", 1), Bone("b", 0)};
    CHECK(Refusal(WriteModelBody(pair)) == "in the body, bone 0 is in a cycle of parents");

    // A root, and a cycle of three bones reached from none.
    BodyDescription three;
    three.bones = {Bone("a", -1), Bone("b", 3), Bone("c", 1), Bone("d", 2)};
    CHECK(Refusal(WriteModelBody(three)) == "in the body, bone 3 is in a cycle of parents");
}

TEST_CASE(
    "[0003-CA-05] a vertex, a normal or a UV with a number that is infinite or not a number is refused") {
    CHECK(Refusal(SyntheticWith(84, kNotANumber)) ==
          "in the body, the position of vertex 2 of mesh 0 is not a finite number");
    CHECK(Refusal(SyntheticWith(104, kInfinity)) == "in the body, normal 0 of mesh 0 is not a finite number");
    CHECK(Refusal(SyntheticWith(128, -kInfinity)) == "in the body, UV 1 of mesh 0 is not a finite number");
}

TEST_CASE("[0003-CA-05] a triangle without a repeated vertex that uses a bone the model does not have "
          "is refused") {
    // The bones are 0 and 1, the second one empty. The bone of a vertex of the triangle, and of its normal.
    const std::string_view refused = ", which the model does not have, and has no repeated vertex";
    CHECK(Refusal(SyntheticWith(48, std::int16_t{-8888})) ==
          "in the body, triangle 0 of mesh 0 uses the bone -8888" + std::string(refused));
    CHECK(Refusal(SyntheticWith(64, std::int16_t{2})) ==
          "in the body, triangle 0 of mesh 0 uses the bone 2" + std::string(refused));
    CHECK(Refusal(SyntheticWith(96, std::int16_t{-1})) ==
          "in the body, triangle 0 of mesh 0 uses the bone -1" + std::string(refused));
}

// The unusual cases, with a warning.

TEST_CASE("[0003-CA-06] a triangle on one vertex with a bone the model does not have is discarded "
          "with a warning, and its mesh stays in the list") {
    BodyDescription description;
    BodyMesh lost;
    lost.vertices = {BodyPoint{-8888, {0.0F, 0.0F, 0.0F}}};
    lost.normals = {BodyPoint{-8888, {0.0F, 0.0F, 1.0F}}};
    lost.uvs = {{0.0F, 0.0F}};
    lost.triangles = {BodyTriangle{3, {0, 0, 0, 0}, {0, 0, 0, 0}, {0, 0, 0, 0}}};
    lost.textureName = "a.jpg";
    description.meshes = {lost, TriangleMesh(1, "b.jpg")};
    description.bones = {Bone("raiz", -1)};

    const SourceModel model = Read(WriteModelBody(description));
    REQUIRE(model.meshes.size() == 2);
    const SourceMesh& mesh = model.meshes[0];
    CHECK(mesh.triangles.empty());
    CHECK(mesh.discardedTriangles == 1);
    CHECK(mesh.vertices.empty());
    CHECK(mesh.normals.empty());
    CHECK(mesh.uvs.size() == 1);
    CHECK(mesh.textureName == "a.jpg");
    CHECK(model.meshes[1].triangles.size() == 1);
    CHECK(model.meshes[1].discardedTriangles == 0);
    CHECK(model.warnings ==
          std::vector<std::string>{
              "mesh 0 loses 1 triangle with a repeated vertex and a bone that the model does not have",
              "mesh 0 loses 1 vertex with a bone that the model does not have, which no triangle uses",
              "mesh 0 loses 1 normal with a bone that the model does not have, which no triangle uses"});
}

TEST_CASE("[0003-CA-06] after the discarded triangles, the vertices and normals that stay get new indices") {
    BodyMesh mesh;
    mesh.vertices = {BodyPoint{0, {0.0F, 0.0F, 0.0F}}, BodyPoint{-8888, {9.0F, 9.0F, 9.0F}},
                     BodyPoint{0, {1.0F, 0.0F, 0.0F}}, BodyPoint{0, {0.0F, 1.0F, 0.0F}}};
    mesh.normals = {BodyPoint{0, {0.0F, 0.0F, 1.0F}}, BodyPoint{5, {9.0F, 9.0F, 9.0F}},
                    BodyPoint{0, {0.0F, 1.0F, 0.0F}}};
    mesh.uvs = {{0.0F, 0.0F}, {1.0F, 0.0F}, {0.0F, 1.0F}};
    mesh.triangles = {// A vertex with a bone the model does not have, in the three corners: discarded.
                      BodyTriangle{3, {1, 1, 1, 0}, {1, 1, 1, 0}, {0, 0, 0, 0}},
                      BodyTriangle{3, {0, 2, 3, 0}, {0, 2, 0, 0}, {0, 1, 2, 0}},
                      // A repeated vertex with bones the model has: it stays.
                      BodyTriangle{3, {2, 3, 3, 0}, {2, 2, 2, 0}, {1, 2, 2, 0}},
                      // A repeated vertex with the bone of a normal the model does not have: discarded.
                      BodyTriangle{3, {0, 0, 2, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
    BodyDescription description;
    description.meshes = {mesh};
    description.bones = {Bone("raiz", -1)};

    const SourceModel model = Read(WriteModelBody(description));
    const SourceMesh& read = model.meshes[0];
    CHECK(read.discardedTriangles == 2);
    CHECK(read.vertices ==
          std::vector<SourceVertex>{SourceVertex{.bone = 0, .position = Vec3{0.0F, 0.0F, 0.0F}},
                                    SourceVertex{.bone = 0, .position = Vec3{1.0F, 0.0F, 0.0F}},
                                    SourceVertex{.bone = 0, .position = Vec3{0.0F, 1.0F, 0.0F}}});
    CHECK(read.normals ==
          std::vector<SourceNormal>{SourceNormal{.bone = 0, .normal = Vec3{0.0F, 0.0F, 1.0F}},
                                    SourceNormal{.bone = 0, .normal = Vec3{0.0F, 1.0F, 0.0F}}});
    CHECK(read.triangles ==
          std::vector<SourceTriangle>{
              SourceTriangle{.vertices = {0, 1, 2}, .normals = {0, 1, 0}, .uvs = {0, 1, 2}},
              SourceTriangle{.vertices = {1, 2, 2}, .normals = {1, 1, 1}, .uvs = {1, 2, 2}}});
    CHECK(model.warnings ==
          std::vector<std::string>{
              "mesh 0 loses 2 triangles with a repeated vertex and a bone that the model does not have",
              "mesh 0 loses 1 vertex with a bone that the model does not have, which no triangle uses",
              "mesh 0 loses 1 normal with a bone that the model does not have, which no triangle uses"});
}

TEST_CASE("[0003-CA-06] a texture index of another mesh is accepted with a warning") {
    BodyDescription description;
    description.meshes = {TriangleMesh(1, "a.jpg"), TriangleMesh(1, "b.jpg")};
    description.bones = {Bone("raiz", -1)};
    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.meshes[0].texture == 1);
    CHECK(model.warnings ==
          std::vector<std::string>{"mesh 0 gives the texture index 1, which is not its own"});
}

TEST_CASE("[0003-CA-06] a parent after its child is accepted with a warning") {
    BodyDescription description;
    description.bones = {Bone("a", 2), Bone("b", -1), Bone("c", 1)};
    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.bones[0].parent == 2);
    CHECK(model.warnings == std::vector<std::string>{"bone 0 has the parent 2, which comes after it"});

    // In the synthetic body, with the empty bone 1 as the parent of the bone 0.
    CHECK(Read(SyntheticWith(299, std::int16_t{1})).warnings ==
          std::vector<std::string>{"bone 0 has the parent 1, which comes after it"});
}

TEST_CASE("[0003-CA-06] bytes after the last bone are accepted with a warning") {
    Bytes body = SyntheticModelBody();
    body.insert(body.end(), 4, std::byte{0x2A});
    SourceModel expected = ExpectedSynthetic();
    expected.trailingBytes = 4;
    expected.warnings = {"the body has 4 bytes after the last bone, from byte 398"};
    CHECK(Read(body) == expected);

    body.resize(399);
    CHECK(Read(body).warnings ==
          std::vector<std::string>{"the body has 1 byte after the last bone, from byte 398"});
}

TEST_CASE("[0003-CA-06] in the synthetic body, a key number that is not finite takes the value of the key "
          "before it in the same action, with a warning") {
    const std::string_view notFinite = " of bone 0 is not a finite number, and takes the value of key ";

    // The Y of the position of key 1 of action 0, 2 in the file (byte 317), takes the 0 of key 0.
    SourceModel expected = ExpectedSynthetic();
    expected.bones[0].positions[1] = Vec3{0.0F, 0.0F, 0.0F};
    expected.warnings = {"the component Y of the position of key 1 of action 0" + std::string(notFinite) +
                         "0"};
    CHECK(Read(SyntheticWith(317, kNotANumber)) == expected);

    // The Z of the rotation of key 1 of action 1, 0.5 in the file (byte 393), takes the 0 of key 0.
    expected = ExpectedSynthetic();
    expected.bones[0].rotations[3] = Vec3{0.0F, 0.0F, 0.0F};
    expected.warnings = {"the component Z of the rotation of key 1 of action 1" + std::string(notFinite) +
                         "0"};
    CHECK(Read(SyntheticWith(393, kInfinity)) == expected);

    // The X of the position of key 0 of action 1, 1 in the file (byte 349), takes the 1 of key 1 of the same
    // action, and not the 0 of the key that comes before it in the bone, which is of action 0.
    expected = ExpectedSynthetic();
    expected.warnings = {"the component X of the position of key 0 of action 1" + std::string(notFinite) +
                         "1"};
    CHECK(Read(SyntheticWith(349, -kInfinity)) == expected);
}

TEST_CASE(
    "[0003-CA-06] a key number that is not finite takes the value of the key before it; in key 0, of the "
    "first next key where it is finite, or 0") {
    BodyDescription description;
    description.actions = {BodyAction{3, 0}, BodyAction{1, 0}};
    // Action 0, of three keys, and action 1, of one key.
    const std::vector<Vec3> positions{Vec3{kNotANumber, 5.0F, kInfinity}, Vec3{kNotANumber, 6.0F, 7.0F},
                                      Vec3{8.0F, -kInfinity, 9.0F}};
    const std::vector<Vec3> rotations{Vec3{1.0F, kNotANumber, 3.0F}, Vec3{4.0F, kNotANumber, 6.0F},
                                      Vec3{7.0F, kNotANumber, 9.0F}};
    const std::vector<Vec3> lastPosition{Vec3{kNotANumber, 10.0F, 11.0F}};
    const std::vector<Vec3> lastRotation{Vec3{12.0F, 13.0F, 14.0F}};
    description.bones = {Bone("raiz", -1, KeyFloats({positions, rotations, lastPosition, lastRotation}))};

    const SourceModel model = Read(WriteModelBody(description));
    REQUIRE(model.bones.size() == 1);
    CHECK(model.bones[0].positions == std::vector<Vec3>{Vec3{8.0F, 5.0F, 7.0F}, Vec3{8.0F, 6.0F, 7.0F},
                                                        Vec3{8.0F, 6.0F, 9.0F}, Vec3{0.0F, 10.0F, 11.0F}});
    CHECK(model.bones[0].rotations == std::vector<Vec3>{Vec3{1.0F, 0.0F, 3.0F}, Vec3{4.0F, 0.0F, 6.0F},
                                                        Vec3{7.0F, 0.0F, 9.0F}, Vec3{12.0F, 13.0F, 14.0F}});
    const std::string_view notFinite = " of bone 0 is not a finite number, and ";
    CHECK(model.warnings ==
          std::vector<std::string>{
              "the component X of the position of key 0 of action 0" + std::string(notFinite) +
                  "takes the value of key 2",
              "the component Z of the position of key 0 of action 0" + std::string(notFinite) +
                  "takes the value of key 1",
              "the component X of the position of key 1 of action 0" + std::string(notFinite) +
                  "takes the value of key 0",
              "the component Y of the position of key 2 of action 0" + std::string(notFinite) +
                  "takes the value of key 1",
              "the component Y of the rotation of key 0 of action 0" + std::string(notFinite) + "becomes 0",
              "the component Y of the rotation of key 1 of action 0" + std::string(notFinite) +
                  "takes the value of key 0",
              "the component Y of the rotation of key 2 of action 0" + std::string(notFinite) +
                  "takes the value of key 1",
              "the component X of the position of key 0 of action 1" + std::string(notFinite) + "becomes 0"});
}

TEST_CASE("[0003-CA-06] a key number above 1000000 or below -1000000 is kept as it is, with a warning") {
    // Near 1000000, the floats are 0.0625 apart. The NaN of key 2 takes the value of key 1, which is too
    // large.
    constexpr float kAbove = 1'000'000.0625F;
    constexpr float kHuge = 2.03e34F;
    BodyDescription description;
    description.actions = {BodyAction{3, 0}};
    const std::vector<Vec3> positions{Vec3{1'000'000.0F, -1'000'000.0F, kAbove}, Vec3{-kAbove, kHuge, 0.0F},
                                      Vec3{kNotANumber, 0.0F, 0.0F}};
    const std::vector<Vec3> rotations(3, Vec3{0.0F, 0.0F, 0.0F});
    description.bones = {Bone("raiz", -1, KeyFloats({positions, rotations}))};

    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.bones[0].positions == std::vector<Vec3>{Vec3{1'000'000.0F, -1'000'000.0F, kAbove},
                                                        Vec3{-kAbove, kHuge, 0.0F},
                                                        Vec3{-kAbove, 0.0F, 0.0F}});
    const std::string_view tooLarge = " of bone 0 is above 1000000 or below -1000000, and is kept as it is";
    CHECK(model.warnings ==
          std::vector<std::string>{
              "the component Z of the position of key 0 of action 0" + std::string(tooLarge),
              "the component X of the position of key 1 of action 0" + std::string(tooLarge),
              "the component Y of the position of key 1 of action 0" + std::string(tooLarge),
              "the component X of the position of key 2 of action 0 of bone 0 is not a finite number, and "
              "takes the value of key 1",
              "the component X of the position of key 2 of action 0" + std::string(tooLarge)});
}

TEST_CASE("[0003-CA-06] the warnings about the key numbers are listed one by one only up to 100 for each "
          "model, and the others are counted") {
    // Keys 0 to 34 of bone 0 have their three components of position above 1000000 (105 warnings), and the
    // NaN of key 35 takes the 2000000 of key 34 (2 more); bone 1 has one more key above the limit. The
    // numbers are treated in the same way after the 100th warning.
    constexpr float kLarge = 2'000'000.0F;
    BodyDescription description;
    description.actions = {BodyAction{36, 0}};
    std::vector<Vec3> positions(35, Vec3{kLarge, kLarge, kLarge});
    positions.push_back(Vec3{kNotANumber, 0.0F, 0.0F});
    const std::vector<Vec3> rotations(36, Vec3{0.0F, 0.0F, 0.0F});
    std::vector<Vec3> otherPositions(36, Vec3{0.0F, 0.0F, 0.0F});
    otherPositions[0].z = -kLarge;
    description.bones = {Bone("a", -1, KeyFloats({positions, rotations})),
                         Bone("b", -1, KeyFloats({otherPositions, rotations}))};

    const SourceModel model = Read(WriteModelBody(description));
    REQUIRE(model.bones.size() == 2);
    CHECK(model.bones[0].positions[35] == Vec3{kLarge, 0.0F, 0.0F});
    CHECK(model.bones[1].positions[0] == Vec3{0.0F, 0.0F, -kLarge});
    REQUIRE(model.warnings.size() == 101);
    const std::string tooLarge =
        " of action 0 of bone 0 is above 1000000 or below -1000000, and is kept as it is";
    CHECK(model.warnings[0] == "the component X of the position of key 0" + tooLarge);
    // The 100th is the X of key 33.
    CHECK(model.warnings[99] == "the component X of the position of key 33" + tooLarge);
    // The Y and the Z of key 33, the three of key 34, the two of the NaN of key 35 and the one of bone 1.
    CHECK(
        model.warnings[100] ==
        "the keys have 8 more components that are not finite or above 1000000 or below -1000000, treated in "
        "the same way and not listed one by one");
}

TEST_CASE("[0003-CA-06] the warning with the key numbers that are not listed says 1 component") {
    // 101 components above the limit: the three of keys 0 to 32, and the Y and the Z of key 33.
    constexpr float kLarge = 2'000'000.0F;
    BodyDescription description;
    description.actions = {BodyAction{34, 0}};
    std::vector<Vec3> positions(33, Vec3{kLarge, kLarge, kLarge});
    positions.push_back(Vec3{0.0F, kLarge, kLarge});
    const std::vector<Vec3> rotations(34, Vec3{0.0F, 0.0F, 0.0F});
    description.bones = {Bone("a", -1, KeyFloats({positions, rotations}))};

    const SourceModel model = Read(WriteModelBody(description));
    REQUIRE(model.warnings.size() == 101);
    CHECK(model.warnings[100] == "the keys have 1 more component that is not finite or above 1000000 or "
                                 "below -1000000, treated in the "
                                 "same way and not listed one by one");
}

// The unusual cases, without a warning.

TEST_CASE("[0003-CA-06] several roots, empty bones and empty parents keep their indices, without a warning") {
    BodyDescription description;
    // An action of 1 key; a locked action without keys, which has no positions of the root; and one of 2
    // keys.
    description.actions = {BodyAction{1, 0}, BodyAction{0, 1}, BodyAction{2, 1}};
    const std::vector<float> keys{1, 2, 3, 0, 0, 0, 4, 5, 6, 7, 8, 9, 0, 0, 1, 0, 0, 2};
    description.bones = {EmptyBone(), Bone("a", 0, keys), Bone("b", -1, keys), EmptyBone(),
                         Bone("c", 3, keys)};
    description.meshes = {TriangleMesh(0, "a.jpg")};
    description.meshes[0].vertices[1].bone = 2;
    description.meshes[0].vertices[2].bone = 4;

    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.warnings.empty());
    CHECK(model.actions ==
          std::vector<SourceAction>{SourceAction{.keyCount = 1, .lockRoot = false, .firstKey = 0},
                                    SourceAction{.keyCount = 0, .lockRoot = true, .firstKey = 1},
                                    SourceAction{.keyCount = 2, .lockRoot = true, .firstKey = 1}});
    REQUIRE(model.bones.size() == 5);
    CHECK(model.bones[0].empty);
    CHECK(model.bones[3].empty);
    CHECK(model.bones[0].positions.empty());
    CHECK(model.bones[1].parent == 0);
    CHECK(model.bones[2].parent == -1);
    CHECK(model.bones[4].parent == 3);
    CHECK(model.bones[4].name == "c");
    // The key 1 of the action 2 is the third of each bone.
    CHECK(model.bones[4].positions ==
          std::vector<Vec3>{Vec3{1.0F, 2.0F, 3.0F}, Vec3{4.0F, 5.0F, 6.0F}, Vec3{7.0F, 8.0F, 9.0F}});
    CHECK(model.bones[4].rotations ==
          std::vector<Vec3>{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 1.0F}, Vec3{0.0F, 0.0F, 2.0F}});
    CHECK(model.meshes[0].vertices[2].bone == 4);
}

TEST_CASE("[0003-CA-06] a mesh without triangles stays in the list, without a warning") {
    BodyDescription description;
    description.meshes = {TriangleMesh(0, "a.jpg"), BodyMesh{}, TriangleMesh(2, "c.jpg")};
    description.meshes[1].texture = 1;
    description.bones = {Bone("raiz", -1)};
    const SourceModel model = Read(WriteModelBody(description));
    REQUIRE(model.meshes.size() == 3);
    CHECK(model.meshes[1].triangles.empty());
    CHECK(model.meshes[1].vertices.empty());
    CHECK(model.meshes[2].textureName == "c.jpg");
    CHECK(model.warnings.empty());
}

TEST_CASE("[0003-CA-06] a name that fills its 32 bytes, without a zero at the end, is kept whole without a "
          "warning") {
    const std::string full = "abcdefghijklmnopqrstuvwxyz012345";
    REQUIRE(full.size() == 32);
    BodyDescription description;
    description.name = full;
    description.meshes = {TriangleMesh(0, full)};
    description.bones = {Bone(full, -1)};
    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.name == full);
    CHECK(model.meshes[0].textureName == full);
    CHECK(model.bones[0].name == full);
    CHECK(model.warnings.empty());
}

TEST_CASE("[0003-CA-06] a name ends at its first zero, and keeps its bytes outside ASCII as they are") {
    BodyDescription description;
    description.name = std::string("ab\0cd", 5);
    description.meshes = {TriangleMesh(0, "p\xE9.jpg")};
    description.bones = {Bone("raiz", -1)};
    const SourceModel model = Read(WriteModelBody(description));
    CHECK(model.name == "ab");
    CHECK(model.meshes[0].textureName == "p\xE9.jpg");
}

TEST_CASE("[0003-CA-06] the bytes and numbers that the game does not use are not checked") {
    Bytes body = SyntheticModelBody();
    // The padding after a bone, the 4 bytes after the normal and the padding after the corners.
    Put(body, 50, std::int16_t{-12851});
    Put(body, 112, std::int32_t{-1});
    Put(body, 141, std::int8_t{-51});
    // The fourth index of each kind, as some real models have it.
    Put(body, 148, std::int16_t{-12851});
    Put(body, 156, std::int16_t{99});
    Put(body, 164, std::int16_t{-1});
    // The coordinates of the light map, which may hold leftovers of memory, and a position of the root.
    Put(body, 172, kNotANumber);
    Put(body, 196, kInfinity);
    Put(body, 242, kNotANumber);
    // A lock of the root other than 1.
    Put(body, 241, std::uint8_t{7});
    CHECK(Read(body) == ExpectedSynthetic());
}

} // namespace
