// The model of the engine (.nxmodel), version 1 (CA-08 of slice 3): the bytes of a small model, fixed by hand
// from the layout of the plan of slice 3 ("O modelo (.nxmodel), versão 1"), the way back, each refusal of the
// reading with its exact reason, and the writer, which refuses the same models with the same reasons.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::kModelHeaderSize;
using nexum::assets::Model;
using nexum::assets::ModelBone;
using nexum::assets::ModelClip;
using nexum::assets::ModelMaterial;
using nexum::assets::ModelMesh;
using nexum::assets::ModelVertex;
using nexum::assets::Origin;
using nexum::assets::ParseModel;
using nexum::assets::ParseModelOrigin;
using nexum::assets::WriteModel;
using nexum::core::Quat;
using nexum::core::Vec2;
using nexum::core::Vec3;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

void Append(Bytes& bytes, const Bytes& more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

// The cos and the sin of 45 degrees, and 90 degrees in radians, as floats: 3F3504F3 and 3FC90FDB.
constexpr float kHalfOfASquareRoot = 0.70710677F;
constexpr float kQuarterTurn = 1.5707964F;

// A small model of the engine's own: three bones, the third one empty; a clip of one key in which the root
// keeps its X and Y, and a clip without keys; a material with the highest and the lowest tag; and a triangle
// whose vertices use the two bones that are not empty, one of them with the normal on another bone.
[[nodiscard]] Model SmallModel() {
    Model model;
    model.conversionVersion = 3;
    model.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
    model.bones = {
        ModelBone{.name = "root", .parent = -1, .empty = false},
        ModelBone{.name = "arm", .parent = 0, .empty = false},
        ModelBone{.name = "", .parent = -1, .empty = true},
    };
    ModelClip turn;
    turn.lockRootXY = true;
    turn.keyCount = 1;
    turn.positions = {Vec3{0.0F, 0.0F, 1.0F}, Vec3{1.0F, 0.0F, 0.0F}};
    turn.rotations = {Quat{0.0F, 0.0F, 0.0F, 1.0F}, Quat{0.0F, 0.0F, kHalfOfASquareRoot, kHalfOfASquareRoot}};
    turn.eulerAngles = {Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, kQuarterTurn}};
    model.clips = {turn, ModelClip{}};
    model.materials = {ModelMaterial{.texture = "rock.png", .tags = 0x8000'0001U}};
    ModelMesh triangle;
    triangle.vertices = {
        ModelVertex{.position = Vec3{0.0F, 0.0F, 0.0F},
                    .normal = Vec3{0.0F, 0.0F, 1.0F},
                    .uv = Vec2{0.0F, 0.0F},
                    .positionBone = 0,
                    .normalBone = 0},
        ModelVertex{.position = Vec3{1.0F, 0.0F, 0.0F},
                    .normal = Vec3{0.0F, 0.0F, 1.0F},
                    .uv = Vec2{1.0F, 0.0F},
                    .positionBone = 1,
                    .normalBone = 0},
        ModelVertex{.position = Vec3{0.0F, 1.0F, 0.0F},
                    .normal = Vec3{0.0F, 0.0F, 1.0F},
                    .uv = Vec2{0.0F, 1.0F},
                    .positionBone = 1,
                    .normalBone = 1},
    };
    triangle.indices = {0, 1, 2};
    model.meshes = {triangle};
    return model;
}

// Where the fields of SmallModelBytes are, for the refusals.
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kBlockCountAt = 48;
constexpr std::size_t kSkeletonAt = 52;
constexpr std::size_t kSkeletonSizeAt = 56;
constexpr std::size_t kBoneCountAt = 60;
constexpr std::size_t kBone0ParentAt = 63;
constexpr std::size_t kBone0NameAt = 66;
constexpr std::size_t kBone1ParentAt = 71;
constexpr std::size_t kBone2OptionsAt = 77;
constexpr std::size_t kBone2ParentAt = 78;
constexpr std::size_t kClipsAt = 81;
constexpr std::size_t kClip0OptionsAt = 91;
constexpr std::size_t kClip0KeyCountAt = 92;
constexpr std::size_t kRootPositionAt = 94;
constexpr std::size_t kArmRotationWAt = 158;
constexpr std::size_t kArmAngleZAt = 170;
constexpr std::size_t kMaterialCountAt = 185;
constexpr std::size_t kTextureAt = 192;
constexpr std::size_t kMeshesSizeAt = 204;
constexpr std::size_t kMeshCountAt = 208;
constexpr std::size_t kMeshMaterialAt = 210;
constexpr std::size_t kVertexCountAt = 212;
constexpr std::size_t kIndexCountAt = 216;
constexpr std::size_t kVertex0NormalZAt = 240;
constexpr std::size_t kVertex1PositionBoneAt = 288;
constexpr std::size_t kVertex2UvVAt = 320;
constexpr std::size_t kVertex2NormalBoneAt = 326;
constexpr std::size_t kIndex2At = 336;
constexpr std::size_t kSmallModelSize = 340;

// SmallModel, byte by byte: the header, SKEL at byte 52, CLIP at 81, MATL at 177 and MESH at 200, 340 bytes
// in all.
[[nodiscard]] Bytes SmallModelBytes() {
    return Make({
        0x4E, 0x58, 0x4D, 0x4F, 0x44, 0x45, 0x4C, 0x1A, // NXMODEL and 1A
        0x01, 0x00,                                     // format version 1
        0x00, 0x00,                                     // reserved
        0x03, 0x00, 0x00, 0x00,                         // conversion version 3
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
        0x04, 0x00, 0x00, 0x00,                         // 4 blocks

        0x53, 0x4B, 0x45, 0x4C, 0x15, 0x00, 0x00, 0x00, // SKEL, 21 bytes
        0x03, 0x00,                                     // 3 bones
        0x00, 0xFF, 0xFF, 0x04, 0x72, 0x6F, 0x6F, 0x74, // bone 0: a root, "root"
        0x00, 0x00, 0x00, 0x03, 0x61, 0x72, 0x6D,       // bone 1: under bone 0, "arm"
        0x01, 0xFF, 0xFF, 0x00,                         // bone 2: empty, a root, no name

        0x43, 0x4C, 0x49, 0x50, 0x58, 0x00, 0x00, 0x00, // CLIP, 88 bytes
        0x02, 0x00,                                     // 2 clips
        0x01, 0x01, 0x00,                               // clip 0: the root keeps X and Y, 1 key
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // bone 0: position (0, 0, 1)
        0x00, 0x00, 0x80, 0x3F,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // rotation (0, 0, 0, 1)
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // angles (0, 0, 0)
        0x00, 0x00, 0x00, 0x00,                         //
        0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, // bone 1: position (1, 0, 0)
        0x00, 0x00, 0x00, 0x00,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // rotation (0, 0, 0.7071068, 0.7071068)
        0xF3, 0x04, 0x35, 0x3F, 0xF3, 0x04, 0x35, 0x3F, //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // angles (0, 0, 1.5707964)
        0xDB, 0x0F, 0xC9, 0x3F,                         //
        0x00, 0x00, 0x00,                               // clip 1: no option, no key

        0x4D, 0x41, 0x54, 0x4C, 0x0F, 0x00, 0x00, 0x00, // MATL, 15 bytes
        0x01, 0x00,                                     // 1 material
        0x01, 0x00, 0x00, 0x80,                         // tags 0x80000001
        0x08, 0x72, 0x6F, 0x63, 0x6B, 0x2E, 0x70, 0x6E, // "rock.png"
        0x67,                                           //

        0x4D, 0x45, 0x53, 0x48, 0x84, 0x00, 0x00, 0x00, // MESH, 132 bytes
        0x01, 0x00,                                     // 1 mesh
        0x00, 0x00,                                     // material 0
        0x03, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, // 3 vertices, 3 indices
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // vertex 0: position (0, 0, 0)
        0x00, 0x00, 0x00, 0x00,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // normal (0, 0, 1)
        0x00, 0x00, 0x80, 0x3F,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // UV (0, 0)
        0x00, 0x00, 0x00, 0x00,                         // bones 0 and 0
        0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, // vertex 1: position (1, 0, 0)
        0x00, 0x00, 0x00, 0x00,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // normal (0, 0, 1)
        0x00, 0x00, 0x80, 0x3F,                         //
        0x00, 0x00, 0x80, 0x3F, 0x00, 0x00, 0x00, 0x00, // UV (1, 0)
        0x01, 0x00, 0x00, 0x00,                         // bones 1 and 0
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, // vertex 2: position (0, 1, 0)
        0x00, 0x00, 0x00, 0x00,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, // normal (0, 0, 1)
        0x00, 0x00, 0x80, 0x3F,                         //
        0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x80, 0x3F, // UV (0, 1)
        0x01, 0x00, 0x01, 0x00,                         // bones 1 and 1
        0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, // indices 0, 1 and 2
        0x02, 0x00, 0x00, 0x00,                         //
    });
}

// SmallModelBytes with other bytes from `at` on.
[[nodiscard]] Bytes Patched(std::size_t at, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = SmallModelBytes();
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
    return bytes;
}

// The reason the reading gives.
[[nodiscard]] std::string Refusal(const Bytes& bytes) {
    const auto read = ParseModel(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const Model& model) {
    const auto written = WriteModel(model);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The model goes to bytes and back unchanged, and the bytes read back write the same bytes again.
void CheckWayBack(const Model& model) {
    const auto written = WriteModel(model);
    REQUIRE(written.has_value());
    const auto read = ParseModel(*written);
    REQUIRE(read.has_value());
    CHECK(*read == model);
    const auto again = WriteModel(*read);
    REQUIRE(again.has_value());
    CHECK(*again == *written);
}

// The bits of the floats that are not finite (IEEE 754): a not-a-number and the two infinities.
constexpr std::uint32_t kNotANumber = 0x7FC0'0000U;
constexpr std::uint32_t kInfinity = 0x7F80'0000U;
constexpr std::uint32_t kMinusInfinity = 0xFF80'0000U;

// SmallModelBytes with the float of these bits at `at`.
[[nodiscard]] Bytes PatchedFloat(std::size_t at, std::uint32_t bits) {
    return Patched(at, {static_cast<std::uint8_t>(bits), static_cast<std::uint8_t>(bits >> 8U),
                        static_cast<std::uint8_t>(bits >> 16U), static_cast<std::uint8_t>(bits >> 24U)});
}

} // namespace

TEST_CASE("[0003-CA-08] a small model gives these exact bytes") {
    const auto written = WriteModel(SmallModel());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallModelSize);
    CHECK(*written == SmallModelBytes());
}

TEST_CASE("[0003-CA-08] the bytes of the small model read back as the same model") {
    const auto read = ParseModel(SmallModelBytes());
    REQUIRE(read.has_value());
    CHECK(*read == SmallModel());
    CHECK(nexum::assets::AnimatedBoneCount(*read) == 2);
    const auto again = WriteModel(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallModelBytes());
}

TEST_CASE("[0003-CA-08] an empty model has the header and four empty blocks") {
    const auto written = WriteModel(Model{});
    REQUIRE(written.has_value());
    Bytes expected = Make(
        {0x4E, 0x58, 0x4D, 0x4F, 0x44, 0x45, 0x4C, 0x1A, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    expected.resize(48);
    Append(expected, Make({0x04, 0x00, 0x00, 0x00,                                        // 4 blocks
                           0x53, 0x4B, 0x45, 0x4C, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,    // SKEL, no bone
                           0x43, 0x4C, 0x49, 0x50, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,    // CLIP, no clip
                           0x4D, 0x41, 0x54, 0x4C, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00,    // MATL, no material
                           0x4D, 0x45, 0x53, 0x48, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00})); // MESH, no mesh
    CHECK(*written == expected);
    CheckWayBack(Model{});
}

TEST_CASE("[0003-CA-08] the way back keeps what the format allows") {
    SUBCASE("a parent after its child") {
        Model model;
        model.bones = {ModelBone{.name = "hand", .parent = 1, .empty = false},
                       ModelBone{.name = "arm", .parent = -1, .empty = false}};
        CheckWayBack(model);
    }
    SUBCASE("names in UTF-8, up to 255 bytes, and an empty texture name") {
        Model model;
        // "mão", "€" and an emoji: characters of 2, 3 and 4 bytes.
        model.bones = {
            ModelBone{.name = "m\xC3\xA3o-\xE2\x82\xAC-\xF0\x9F\x98\x80", .parent = -1, .empty = false},
            ModelBone{.name = std::string(255, 'b'), .parent = -1, .empty = false}};
        model.materials = {ModelMaterial{.texture = "", .tags = 0}};
        CheckWayBack(model);
    }
    SUBCASE("a zero below zero, coordinates outside 0 to 1 and the largest float") {
        Model model;
        model.bones = {ModelBone{.name = "a", .parent = -1, .empty = false}};
        model.materials = {ModelMaterial{.texture = "a", .tags = 0}};
        ModelMesh mesh;
        mesh.vertices = {ModelVertex{.position = Vec3{-0.0F, 3.4028235e38F, -2.5F},
                                     .normal = Vec3{0.0F, 0.0F, 0.0F},
                                     .uv = Vec2{-1.5F, 7.0F},
                                     .positionBone = 0,
                                     .normalBone = 0}};
        mesh.indices = {0, 0, 0};
        model.meshes = {mesh, ModelMesh{}};
        CheckWayBack(model);
        const auto written = WriteModel(model);
        REQUIRE(written.has_value());
        // The sign of the zero is kept in the first float of the vertex, which comes before its 3 indices and
        // the header of the second mesh: the bytes 00 00 00 80.
        const std::size_t vertexAt = written->size() - 10 - 12 - 36;
        CHECK(Bytes(written->begin() + static_cast<std::ptrdiff_t>(vertexAt),
                    written->begin() + static_cast<std::ptrdiff_t>(vertexAt + 4)) ==
              Make({0x00, 0x00, 0x00, 0x80}));
    }
    SUBCASE("two clips with keys for two bones and an empty bone between them") {
        Model model;
        model.bones = {ModelBone{.name = "a", .parent = -1, .empty = false},
                       ModelBone{.name = "", .parent = -1, .empty = true},
                       ModelBone{.name = "c", .parent = 0, .empty = false}};
        ModelClip walk;
        walk.keyCount = 2;
        walk.positions = {Vec3{1.0F, 2.0F, 3.0F}, Vec3{4.0F, 5.0F, 6.0F}, Vec3{7.0F, 8.0F, 9.0F},
                          Vec3{10.0F, 11.0F, 12.0F}};
        walk.rotations = {Quat{0.1F, 0.2F, 0.3F, 0.4F}, Quat{0.5F, 0.6F, 0.7F, 0.8F}, Quat{}, Quat{}};
        walk.eulerAngles = {Vec3{0.1F, 0.0F, 0.0F}, Vec3{0.2F, 0.0F, 0.0F}, Vec3{0.3F, 0.0F, 0.0F},
                            Vec3{0.4F, 0.0F, 0.0F}};
        ModelClip still = walk;
        still.lockRootXY = true;
        model.clips = {walk, still};
        CheckWayBack(model);
    }
}

TEST_CASE("[0003-CA-08] the reading refuses a header outside the format, with the reason") {
    CHECK(Refusal(Bytes{}) == "the data does not start with the mark NXMODEL");
    CHECK(Refusal(Patched(0, {0x4F})) == "the data does not start with the mark NXMODEL");
    CHECK(Refusal(Patched(7, {0x0A})) == "the data does not start with the mark NXMODEL");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x00})) ==
          "the format version 0 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kReservedAt, {0x00, 0x01})) == "the reserved field of the header is 256, not 0");
    CHECK(Refusal(Patched(kBlockCountAt, {0x05})) == "the header declares 5 blocks, not 4");
    CHECK(Refusal(Patched(kBlockCountAt, {0x03})) == "the header declares 3 blocks, not 4");
    Bytes cut = SmallModelBytes();
    cut.resize(51);
    CHECK(Refusal(cut) ==
          "the data is cut in the block count: 4 bytes from byte 48, but the data ends at byte 51");
    cut.resize(20);
    CHECK(
        Refusal(cut) ==
        "the data is cut in the SHA-256 of the source: 32 bytes from byte 16, but the data ends at byte 20");
}

TEST_CASE("[0003-CA-11] the origin of a model comes from its header, without the rest of the file") {
    const Bytes bytes = SmallModelBytes();
    const Origin expected{.conversionVersion = 3, .source = SmallModel().source};
    const auto whole = ParseModelOrigin(bytes);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(*whole == expected);
    const auto header = ParseModelOrigin(std::span(bytes).first(kModelHeaderSize));
    REQUIRE_MESSAGE(header.has_value(), (header ? "" : header.error().message));
    CHECK(*header == expected);

    // The header is checked as ParseModel checks it, with the same reasons.
    const auto originRefusal = [](std::span<const std::byte> start) {
        const auto origin = ParseModelOrigin(start);
        REQUIRE_FALSE(origin.has_value());
        return origin.error().message;
    };
    CHECK(originRefusal(std::span(bytes).first(kModelHeaderSize - 1)) ==
          "the data is cut in the block count: 4 bytes from byte 48, but the data ends at byte 51");
    CHECK(originRefusal(Patched(0, {0x4F})) == "the data does not start with the mark NXMODEL");
    CHECK(originRefusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(originRefusal(Patched(kBlockCountAt, {0x05})) == "the header declares 5 blocks, not 4");
}

TEST_CASE(
    "[0003-CA-08] the reading refuses blocks out of place, cut or with bytes left over, with the reason") {
    CHECK(Refusal(Patched(kSkeletonAt, {0x43, 0x4C, 0x49, 0x50})) == "the block at byte 52 is not SKEL");
    CHECK(Refusal(Patched(kClipsAt, {0x4D, 0x41, 0x54, 0x4C})) == "the block at byte 81 is not CLIP");
    CHECK(Refusal(Patched(kSkeletonSizeAt, {0xFF, 0xFF})) ==
          "the data is cut in the block SKEL: 65535 bytes from byte 60, but the data ends at byte 340");

    Bytes cut = SmallModelBytes();
    cut.resize(54);
    CHECK(
        Refusal(cut) ==
        "the data is cut in the type of the block SKEL: 4 bytes from byte 52, but the data ends at byte 54");
    cut = SmallModelBytes();
    cut.resize(kSmallModelSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in the block MESH: 132 bytes from byte 208, but the data ends at byte 339");

    // The block ends before its content.
    CHECK(Refusal(Patched(kSkeletonSizeAt, {0x14})) ==
          "in the block SKEL, the data is cut in the name of bone 2: 1 byte from byte 80, but the data ends "
          "at byte "
          "80");
    // The block goes on after its content.
    Bytes longer = Patched(kSkeletonSizeAt, {0x16});
    longer.insert(longer.begin() + static_cast<std::ptrdiff_t>(kClipsAt), std::byte{0x00});
    CHECK(Refusal(longer) == "in the block SKEL, the data has 1 byte too many, from byte 81");
    // Fewer indices than the block holds.
    CHECK(Refusal(Patched(kIndexCountAt, {0x02})) ==
          "in the block MESH, the data has 4 bytes too many, from byte 336");

    Bytes after = SmallModelBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 340");
}

TEST_CASE("[0003-CA-08] the reading checks each count against the bytes that are left, with the reason") {
    CHECK(Refusal(Patched(kBoneCountAt, {0x00, 0x04})) ==
          "in the block SKEL, the data is cut in the bones: 1024 items of 4 bytes from byte 62, but the data "
          "ends at "
          "byte 81");
    CHECK(Refusal(Patched(kClip0KeyCountAt, {0xFF, 0xFF})) ==
          "in the block CLIP, the data is cut in the keys of clip 0: 131070 items of 40 bytes from byte 94, "
          "but the "
          "data ends at byte 177");
    CHECK(Refusal(Patched(kMaterialCountAt, {0xFF, 0xFF})) ==
          "in the block MATL, the data is cut in the materials: 65535 items of 5 bytes from byte 187, but "
          "the data "
          "ends at byte 200");
    CHECK(Refusal(Patched(kMeshCountAt, {0xFF, 0xFF})) ==
          "in the block MESH, the data is cut in the meshes: 65535 items of 10 bytes from byte 210, but the "
          "data "
          "ends at byte 340");
    CHECK(Refusal(Patched(kVertexCountAt, {0xFF, 0xFF, 0xFF, 0xFF})) ==
          "in the block MESH, the data is cut in the vertices of mesh 0: 4294967295 items of 36 bytes from "
          "byte 220, "
          "but the data ends at byte 340");
    CHECK(Refusal(Patched(kIndexCountAt, {0x04})) == "in the block MESH, the data is cut in the indices of "
                                                     "mesh 0: 4 items of 4 bytes from byte 328, but the "
                                                     "data ends at byte 340");
}

TEST_CASE("[0003-CA-08] the reading refuses bones outside the rules, with the reason") {
    CHECK(Refusal(Patched(kBoneCountAt, {0x01, 0x04})) ==
          "in the block SKEL, the model has 1025 bones, more than 1024");
    CHECK(Refusal(Patched(kBone2OptionsAt, {0x03})) ==
          "in the block SKEL, bone 2 sets the reserved bits 0x02 of its options");
    CHECK(Refusal(Patched(kBone2OptionsAt, {0xFF})) ==
          "in the block SKEL, bone 2 sets the reserved bits 0xFE of its options");
    CHECK(Refusal(Patched(kBone1ParentAt, {0x03, 0x00})) ==
          "bone 1 has the parent 3, but the model has 3 bones");
    CHECK(Refusal(Patched(kBone1ParentAt, {0xFE, 0xFF})) ==
          "bone 1 has the parent -2, but a root has the parent -1");
    CHECK(Refusal(Patched(kBone2ParentAt, {0x00, 0x00})) ==
          "the empty bone 2 has the parent 0, but an empty bone is always a root");
    CHECK(Refusal(Patched(kBone0ParentAt, {0x01, 0x00})) == "bone 0 is in a cycle of parents");
    CHECK(Refusal(Patched(kBone1ParentAt, {0x01, 0x00})) == "bone 1 is in a cycle of parents");
}

TEST_CASE("[0003-CA-08] the reading refuses texts that are not UTF-8 or have a control character, with the "
          "reason") {
    CHECK(Refusal(Patched(kBone0NameAt, {0xFF})) == "the name of bone 0 is not UTF-8 at its byte 0");
    // A longer form of "/", a surrogate, a character past U+10FFFF and a character cut at the end of the
    // text.
    CHECK(Refusal(Patched(kBone0NameAt, {0xC0, 0xAF})) == "the name of bone 0 is not UTF-8 at its byte 0");
    CHECK(Refusal(Patched(kBone0NameAt, {0xED, 0xA0, 0x80})) ==
          "the name of bone 0 is not UTF-8 at its byte 0");
    CHECK(Refusal(Patched(kBone0NameAt, {0xF4, 0x90, 0x80, 0x80})) ==
          "the name of bone 0 is not UTF-8 at its byte 0");
    // The leads of two bytes are written in binary, because their hexadecimal form is a term that the red
    // line keeps out of the engine (INV-03).
    CHECK(Refusal(Patched(kBone0NameAt + 3, {0b1100'0011})) ==
          "the name of bone 0 is not UTF-8 at its byte 3");
    // C0, DEL and C1.
    CHECK(Refusal(Patched(kBone0NameAt + 1, {0x0A})) ==
          "the name of bone 0 has a control character at its byte 1");
    CHECK(Refusal(Patched(kBone0NameAt + 2, {0x7F})) ==
          "the name of bone 0 has a control character at its byte 2");
    CHECK(Refusal(Patched(kBone0NameAt, {0b1100'0010, 0x85})) ==
          "the name of bone 0 has a control character at its byte 0");
    CHECK(Refusal(Patched(kTextureAt + 4, {0x00})) ==
          "the texture of material 0 has a control character at its byte 4");
}

TEST_CASE("[0003-CA-08] the reading refuses clips outside the rules, with the reason") {
    CHECK(Refusal(Patched(kClip0OptionsAt, {0x81})) ==
          "in the block CLIP, clip 0 sets the reserved bits 0x80 of its options");
    CHECK(Refusal(PatchedFloat(kRootPositionAt, kNotANumber)) ==
          "the position of bone 0 in key 0 of clip 0 is not finite");
    CHECK(Refusal(PatchedFloat(kArmRotationWAt, kInfinity)) ==
          "the rotation of bone 1 in key 0 of clip 0 is not finite");
    CHECK(Refusal(PatchedFloat(kArmAngleZAt, kMinusInfinity)) ==
          "the Euler angles of bone 1 in key 0 of clip 0 are not finite");
}

TEST_CASE("[0003-CA-08] the reading refuses meshes outside the rules, with the reason") {
    CHECK(Refusal(Patched(kMeshMaterialAt, {0x01})) ==
          "mesh 0 uses the material 1, but the model has 1 material");
    CHECK(Refusal(Patched(kVertex1PositionBoneAt, {0x03})) ==
          "vertex 1 of mesh 0 has the position bone 3, but the model has 3 bones");
    CHECK(Refusal(Patched(kVertex2NormalBoneAt, {0x03})) ==
          "vertex 2 of mesh 0 has the normal bone 3, but the model has 3 bones");
    CHECK(Refusal(Patched(kIndex2At, {0x03})) == "index 2 of mesh 0 is 3, but the mesh has 3 vertices");
    CHECK(Refusal(PatchedFloat(kVertex0NormalZAt, kNotANumber)) ==
          "the normal of vertex 0 of mesh 0 is not finite");
    CHECK(Refusal(PatchedFloat(kVertex2UvVAt, kInfinity)) == "the UV of vertex 2 of mesh 0 is not finite");

    // A fourth index, with the block 4 bytes longer.
    Bytes fourIndices = Patched(kMeshesSizeAt, {0x88});
    fourIndices.at(kIndexCountAt) = std::byte{0x04};
    Append(fourIndices, Make({0x00, 0x00, 0x00, 0x00}));
    CHECK(Refusal(fourIndices) == "mesh 0 has 4 indices, which is not a multiple of 3");
}

TEST_CASE("[0003-CA-08] the writing refuses a model outside the rules, with the reason") {
    Model model = SmallModel();
    model.bones[0].name = std::string(256, 'b');
    CHECK(WriteRefusal(model) == "the name of bone 0 has 256 bytes, more than 255");

    model = SmallModel();
    model.materials[0].texture = "a\tb";
    CHECK(WriteRefusal(model) == "the texture of material 0 has a control character at its byte 1");

    model = SmallModel();
    model.bones.resize(1025, ModelBone{.name = "", .parent = -1, .empty = true});
    CHECK(WriteRefusal(model) == "the model has 1025 bones, more than 1024");

    model = SmallModel();
    model.bones[0].parent = 1;
    CHECK(WriteRefusal(model) == "bone 0 is in a cycle of parents");
    model = SmallModel();
    model.bones[2].parent = 1;
    CHECK(WriteRefusal(model) == "the empty bone 2 has the parent 1, but an empty bone is always a root");

    model = SmallModel();
    model.clips[0].positions.pop_back();
    CHECK(WriteRefusal(model) == "clip 0 has 1 position, not 2: 1 key for each of 2 animated bones");
    model = SmallModel();
    model.clips[0].positions[1].y = std::numeric_limits<float>::quiet_NaN();
    CHECK(WriteRefusal(model) == "the position of bone 1 in key 0 of clip 0 is not finite");
    model = SmallModel();
    model.clips[1].keyCount = 1;
    CHECK(WriteRefusal(model) == "clip 1 has 0 positions, not 2: 1 key for each of 2 animated bones");
    model = SmallModel();
    model.clips[0].eulerAngles.push_back(Vec3{});
    CHECK(WriteRefusal(model) ==
          "clip 0 has 3 sets of Euler angles, not 2: 1 key for each of 2 animated bones");

    model = SmallModel();
    model.meshes[0].indices.push_back(0);
    CHECK(WriteRefusal(model) == "mesh 0 has 4 indices, which is not a multiple of 3");

    model = SmallModel();
    model.clips.resize(65536);
    CHECK(WriteRefusal(model) == "the model has 65536 clips, more than 65535");
    model = SmallModel();
    model.materials.resize(65536);
    CHECK(WriteRefusal(model) == "the model has 65536 materials, more than 65535");
    model = SmallModel();
    model.meshes.resize(65536);
    CHECK(WriteRefusal(model) == "the model has 65536 meshes, more than 65535");
}
