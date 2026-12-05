// The counts of each converted model for the report (CA-12 of slice 3), the ones that the knowledge center
// measured in the real models (CA-15): a model of the tests has each case once, and the synthetic model of
// the knowledge center gives its own. A file that is not a converted model has no counts.
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterTexture.hpp"
#include "ModelBodyWriter.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertedFile;
using muimport::convert::SourceKind;
using muimport::tests::BodyBone;
using muimport::tests::BodyMesh;
using muimport::tests::BodyPoint;
using muimport::tests::BodyTriangle;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;

namespace counts = muimport::convert;

[[nodiscard]] ConvertedFile Converted(SourceKind kind, const Bytes& file) {
    return muimport::convert::ConvertFile(kind, file, nexum::core::Sha256Of(file));
}

[[nodiscard]] CacheCount Count(std::string_view name, std::uint64_t value) {
    return CacheCount{.name = std::string(name), .value = value};
}

// A mesh without triangles, whose texture name carries a mark.
[[nodiscard]] BodyMesh EmptyMesh(std::int16_t texture, std::string name) {
    return BodyMesh{.vertices = {},
                    .normals = {},
                    .uvs = {},
                    .triangles = {},
                    .texture = texture,
                    .textureName = std::move(name)};
}

// The keys of the one action, 2 keys: the positions and then the rotations, with the last angle Z of the
// second key.
[[nodiscard]] std::vector<float> Keys(float turn) {
    return {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, turn};
}

// A model with each count: the first mesh has a triangle with the vertices in the bone 0 and the normal in
// the bone 1, which turns between the keys, and a triangle that is discarded, with a repeated vertex in a
// bone that the model does not have; the second mesh is hidden by the prefix hid and has a triangle in the
// bone 0 alone; and the others have no triangles, with the mark of each letter and the name that may glow.
// The bones: two roots, an empty bone, a bone whose parent is the empty one, and a bone whose parent comes
// after it. Four bytes follow the last bone.
[[nodiscard]] Bytes ModelWithEveryCount() {
    const BodyMesh body{
        .vertices = {BodyPoint{.bone = 0, .values = {0, 0, 0}}, BodyPoint{.bone = 0, .values = {1, 0, 0}},
                     BodyPoint{.bone = 0, .values = {0, 1, 0}},
                     BodyPoint{.bone = -8888, .values = {0, 0, 0}}},
        .normals = {BodyPoint{.bone = 1, .values = {0, 0, 1}}},
        .uvs = {{0, 0}, {1, 0}, {0, 1}},
        .triangles = {BodyTriangle{.vertices = {0, 1, 2, 0}}, BodyTriangle{.vertices = {3, 3, 3, 0}}},
        .texture = 0,
        .textureName = "body_R.jpg"};
    const BodyMesh hidden{.vertices = {BodyPoint{.bone = 0, .values = {0, 0, 0}},
                                       BodyPoint{.bone = 0, .values = {1, 0, 0}},
                                       BodyPoint{.bone = 0, .values = {0, 1, 0}}},
                          .normals = {BodyPoint{.bone = 0, .values = {0, 0, 1}}},
                          .uvs = {{0, 0}, {1, 0}, {0, 1}},
                          .triangles = {BodyTriangle{.vertices = {0, 1, 2, 0}}},
                          .texture = 1,
                          .textureName = "hid_cover.jpg"};
    const std::vector<BodyBone> bones{
        BodyBone{.name = "root", .parent = -1, .keys = Keys(0)},
        BodyBone{.name = "turning", .parent = 0, .keys = Keys(0.5F)},
        BodyBone{.empty = true, .name = {}, .parent = -1, .keys = {}},
        BodyBone{.name = "second root", .parent = -1, .keys = Keys(0)},
        BodyBone{.name = "under the empty one", .parent = 2, .keys = Keys(0)},
        BodyBone{.name = "before its parent", .parent = 6, .keys = Keys(0)},
        BodyBone{.name = "parent after", .parent = 0, .keys = Keys(0)},
    };
    Bytes model = muimport::tests::WriteModelBody(muimport::tests::BodyDescription{
        .name = "counts",
        .meshes = {body, hidden, EmptyMesh(2, "mu_rgb_lights.jpg"), EmptyMesh(3, "a_H.jpg"),
                   EmptyMesh(4, "a_N.jpg"), EmptyMesh(5, "a_S.jpg"), EmptyMesh(6, "a_DC.jpg"),
                   EmptyMesh(7, "a_DT.jpg")},
        .actions = {{.keyCount = 2, .lock = 0}},
        .bones = bones});
    model.insert(model.end(), 4, std::byte{0});
    return muimport::tests::PlainModelFile(model);
}

TEST_CASE("[0003-CA-12] a converted model keeps each count of the measurements of the knowledge center") {
    const ConvertedFile converted = Converted(SourceKind::Model, ModelWithEveryCount());
    REQUIRE(converted.outcome == CacheOutcome::Converted);

    // In the order of the bytes of the names, as the index keeps them.
    CHECK(converted.counts == std::vector<CacheCount>{
                                  Count(counts::kCountBonesBeforeParent, 1),
                                  Count(counts::kCountEmptyParents, 1),
                                  Count(counts::kCountTrailingBytes, 4),
                                  Count(counts::kCountDifferentBones, 3),
                                  Count(counts::kCountApproximateNormals, 3),
                                  Count(counts::kCountEmptyBones, 1),
                                  Count(counts::kCountMeshes, 8),
                                  Count(counts::kCountMarkedDC, 1),
                                  Count(counts::kCountMarkedDT, 1),
                                  Count(counts::kCountMarkedH, 1),
                                  Count(counts::kCountMarkedN, 1),
                                  Count(counts::kCountMarkedR, 2),
                                  Count(counts::kCountMarkedS, 1),
                                  Count(counts::kCountGlowingName, 1),
                                  Count(counts::kCountHiddenMeshes, 1),
                                  Count(counts::kCountPlainVersion, 1),
                                  Count(counts::kCountExtraRoots, 1),
                                  Count(counts::kCountDiscardedTriangles, 1),
                                  Count(counts::kCountTriangles, 3),
                              });
}

TEST_CASE("[0003-CA-12] the synthetic model of the knowledge center gives only the counts it has") {
    const ConvertedFile converted = Converted(
        SourceKind::Model, muimport::tests::MapCipherModelFile(muimport::tests::SyntheticModelBody()));
    REQUIRE(converted.outcome == CacheOutcome::Converted);
    // One mesh of one triangle, with the texture tri_R.jpg, one root and a dummy bone; nothing else.
    CHECK(converted.counts == std::vector<CacheCount>{
                                  Count(counts::kCountEmptyBones, 1),
                                  Count(counts::kCountMeshes, 1),
                                  Count(counts::kCountMarkedR, 1),
                                  Count(counts::kCountMapCipherVersion, 1),
                                  Count(counts::kCountTriangles, 1),
                              });
}

TEST_CASE("[0003-CA-12] the names of the counts are each different, and the index can keep them") {
    for (std::size_t first = 0; first < counts::kModelCountNames.size(); ++first) {
        CAPTURE(counts::kModelCountNames[first]);
        CHECK(counts::kModelCountNames[first].size() <= 255);
        for (std::size_t second = first + 1; second < counts::kModelCountNames.size(); ++second) {
            CHECK(counts::kModelCountNames[first] != counts::kModelCountNames[second]);
        }
    }
}

TEST_CASE("[0003-CA-12] a texture, another content and a model that fails have no counts") {
    CHECK(Converted(SourceKind::TgaTexture, muimport::tests::KnowledgeCenterTgaTexture()).counts.empty());
    CHECK(Converted(SourceKind::Model, Bytes{std::byte{'T'}, std::byte{'A'}}).counts.empty());
    const ConvertedFile old =
        Converted(SourceKind::Model, Bytes{std::byte{'B'}, std::byte{'M'}, std::byte{'D'}, std::byte{0x0E}});
    CHECK(old.outcome == CacheOutcome::Failed);
    CHECK(old.counts.empty());
}

} // namespace
