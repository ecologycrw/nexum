#pragma once

// The cache of the tests of the model viewer (CA-15 of slice 4 and CA-11 of slice 5), all of it the Nexum's
// own. The program muonline_viewer_test_cache writes it to a folder, for the tests of MuClient
// (ViewerCacheWriterTest.cpp), and the tests of muonline_tests mount the same files in memory
// (ModelListTest.cpp). Its files, by their paths in the cache:
// - models/test/model.nxmodel: one bone, one clip of 4 keys, and four meshes of four materials: a square with
//   the skin, which the cache has; a triangle whose texture it does not have; a triangle whose texture has a
//   name that would leave its folder; and a triangle with the prefix hid, which is never drawn;
// - models/test/broken.nxmodel: the first half of the bytes of that model, so a model that is not valid;
// - textures/test/skin.jpg.ktx2: the skin, 4 × 4 pixels of one color;
// - cache.nxindex: the index, as an import would write it. Its entries, in the order of their sources: the
//   broken model, a source that failed, a model whose path gives no name that --model takes
//   (models/test/.nxmodel, which the cache does not have), the model and the skin. So the list of models is
//   test/broken and test/model.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace viewer_test_cache {

inline constexpr std::string_view kModelName = "test/model";
inline constexpr std::string_view kBrokenName = "test/broken";
inline constexpr std::string_view kModelPath = "models/test/model.nxmodel";
inline constexpr std::string_view kBrokenPath = "models/test/broken.nxmodel";
inline constexpr std::string_view kSkinPath = "textures/test/skin.jpg.ktx2";
// The path in the index that gives no name that --model takes: the name would be "test/", a folder.
inline constexpr std::string_view kFolderPath = "models/test/.nxmodel";

// A file of the cache, by its path in it.
struct CacheFile {
    std::string name;
    std::vector<std::byte> bytes;
};

[[nodiscard]] inline nexum::core::Sha256Digest SourceOf(std::string_view name) {
    return nexum::core::Sha256Of(std::as_bytes(std::span(name)));
}

[[nodiscard]] inline nexum::assets::ModelVertex Corner(float x, float z) {
    return nexum::assets::ModelVertex{.position = nexum::core::Vec3{x, 0.0F, z},
                                      .normal = nexum::core::Vec3{0.0F, -1.0F, 0.0F},
                                      .uv = nexum::core::Vec2{x, z},
                                      .positionBone = 0,
                                      .normalBone = 0};
}

// A triangle in front of the square, a little lower than its top.
[[nodiscard]] inline nexum::assets::ModelMesh Triangle(std::uint16_t material, float left) {
    nexum::assets::ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Corner(left, 0.0F), Corner(left + 0.5F, 0.0F), Corner(left, 0.5F)};
    for (nexum::assets::ModelVertex& vertex : mesh.vertices) {
        vertex.position.y = -0.01F;
    }
    mesh.indices = {0, 1, 2};
    return mesh;
}

[[nodiscard]] inline nexum::assets::Model TestModel() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf("muclient viewer test model");
    model.bones = {nexum::assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    nexum::assets::ModelClip clip;
    clip.keyCount = 4;
    for (std::uint16_t key = 0; key < clip.keyCount; ++key) {
        clip.positions.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.1F * static_cast<float>(key)});
        clip.rotations.push_back(nexum::core::Quat{});
        clip.eulerAngles.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.0F});
    }
    model.clips = {clip};
    model.materials = {
        nexum::assets::ModelMaterial{.texture = "skin.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "missing.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "sub/outside.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "hidden", .tags = mu::assets::kMaterialHiddenMesh}};
    nexum::assets::ModelMesh square;
    square.material = 0;
    square.vertices = {Corner(-1.0F, 0.0F), Corner(1.0F, 0.0F), Corner(1.0F, 2.0F), Corner(-1.0F, 2.0F)};
    square.indices = {0, 1, 2, 0, 2, 3};
    model.meshes = {square, Triangle(1, -1.0F), Triangle(2, 0.0F), Triangle(3, 0.5F)};
    return model;
}

[[nodiscard]] inline nexum::assets::Texture SkinTexture() {
    constexpr std::uint32_t kSide = 4;
    return nexum::assets::Texture{
        .image = nexum::core::Image(kSide, kSide, nexum::core::Rgba8{.r = 200, .g = 120, .b = 60, .a = 255}),
        .original = nexum::assets::TextureSize{.width = kSide, .height = kSide},
        .logical = nexum::assets::TextureSize{.width = kSide, .height = kSide},
        .hasAlpha = false,
        .hasHoles = false,
        .conversionVersion = 1,
        .source = SourceOf("muclient viewer test skin")};
}

// An entry of the index for the source `source`, of `outcome`.
[[nodiscard]] inline nexum::assets::CacheEntry IndexEntry(std::string source,
                                                          nexum::assets::CacheOutcome outcome) {
    nexum::assets::CacheEntry entry;
    entry.sourceHash = SourceOf(source);
    entry.source = std::move(source);
    entry.sourceSize = 100;
    entry.outcome = outcome;
    return entry;
}

// A converted entry for the source `source`, whose result of `kind` is at `result`, of `size` bytes.
[[nodiscard]] inline nexum::assets::CacheEntry ConvertedEntry(std::string source,
                                                              nexum::assets::CacheResultKind kind,
                                                              std::string_view result, std::size_t size) {
    nexum::assets::CacheEntry entry = IndexEntry(std::move(source), nexum::assets::CacheOutcome::Converted);
    entry.resultKind = kind;
    entry.result = std::string(result);
    entry.resultSize = size;
    return entry;
}

// The files of the cache, or why one could not be made.
[[nodiscard]] inline nexum::core::Result<std::vector<CacheFile>> CacheFiles() {
    auto model = nexum::assets::WriteModel(TestModel());
    if (!model) {
        return nexum::core::MakeError("could not make the model: " + model.error().message);
    }
    auto skin = nexum::assets::WriteTexture(SkinTexture());
    if (!skin) {
        return nexum::core::MakeError("could not make the texture: " + skin.error().message);
    }
    std::vector<std::byte> broken(model->begin(),
                                  model->begin() + static_cast<std::ptrdiff_t>(model->size() / 2));

    using nexum::assets::CacheResultKind;
    nexum::assets::CacheIndex index;
    index.conversionVersion = 1;
    nexum::assets::CacheEntry failed = IndexEntry("sources/test/failed", nexum::assets::CacheOutcome::Failed);
    failed.messages = {"the test source could not be converted"};
    index.entries = {
        ConvertedEntry("sources/test/broken", CacheResultKind::Model, kBrokenPath, broken.size()),
        std::move(failed),
        ConvertedEntry("sources/test/folder", CacheResultKind::Model, kFolderPath, model->size()),
        ConvertedEntry("sources/test/model", CacheResultKind::Model, kModelPath, model->size()),
        ConvertedEntry("sources/test/skin", CacheResultKind::Texture, kSkinPath, skin->size())};
    auto indexBytes = nexum::assets::WriteCacheIndex(index);
    if (!indexBytes) {
        return nexum::core::MakeError("could not make the index: " + indexBytes.error().message);
    }

    std::vector<CacheFile> files;
    files.push_back(CacheFile{.name = std::string(kModelPath), .bytes = std::move(*model)});
    files.push_back(CacheFile{.name = std::string(kBrokenPath), .bytes = std::move(broken)});
    files.push_back(CacheFile{.name = std::string(kSkinPath), .bytes = std::move(*skin)});
    files.push_back(
        CacheFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = std::move(*indexBytes)});
    return files;
}

} // namespace viewer_test_cache
