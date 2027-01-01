// The import of an installation (CA-11 of slice 3), in synthetic installations of content of the Nexum's own:
// the results and the index that the check finds, the same bytes in two caches, nothing written again when
// nothing changed, only what changed converted again, a result whose header gives another source or version
// converted again too, the results that left removed, and only they, and an index or a link that would make
// the import write or remove outside the cache refused before it does so. Since slice 7, the heights of the
// maps (CA-06): each grid written in the cache, kept by a second import, converted again when an import cut
// in the middle left another one of the same size, and every file of a cache of the conversion version 1
// converted again, once, with the version of today. And the data tables (CA-07): each one checked in the
// index, with nothing written for it in the cache, kept by a second import, and checked by the version of
// today where the version 1 kept another content; and the whole check of each table, which the check and the
// import give for the report, also of a kept table (CA-08). And the audio files (CA-09): each one checked in
// the index, with nothing written for it in the cache, kept by a second import and identified again when it
// changed, and the hash of each folder with audio files the same from kept entries as from files read again.
// Since slice 8, the attributes of the maps (CA-08 of slice 8): each grid written in the cache, the only new
// results over a cache of slice 7, kept by a second import, also with the entry of an importer of before the
// counts of walking, and converted again when an import cut in the middle left another one of the same size,
// or before its index was written. Since slice 10, the conversion version 3 (CA-06 of slice 10): the warnings
// that a cache of version 2 kept of the attributes that the original game never opens are written again, also
// of a file that did not change. And the ground of the maps (CA-12 of slice 10): each grid written in the
// cache, also beside a ground that fails, the only new results over a cache without them, kept by a second
// import, converted again when an import cut in the middle left another one of the same size, and the import
// over a cache of version 2 cut between two grids, with everything whole after the next one.
#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "AudioFiles.hpp"
#include "InstallationFolder.hpp"
#include "KnowledgeCenterAttributes.hpp"
#include "KnowledgeCenterGround.hpp"
#include "KnowledgeCenterHeights.hpp"
#include "KnowledgeCenterTexture.hpp"
#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "SyntheticModel.hpp"
#include "TableFiles.hpp"

namespace {

namespace fs = std::filesystem;

using Bytes = std::vector<std::byte>;
using muimport::app::ImportInstallation;
using muimport::app::InstallationImport;
using muimport::app::ListInstallation;
using muimport::output::CacheFolder;
using muimport::tests::FileContent;
using muimport::tests::FolderEntry;
using muimport::tests::FolderSnapshot;
using muimport::tests::FreshFolder;
using muimport::tests::KnowledgeCenterTgaTexture;
using muimport::tests::LinkFolder;
using muimport::tests::WriteInstallationFile;
using nexum::assets::CacheIndex;

constexpr std::string_view kModel = "Monster/Synthetic.bmd";
constexpr std::string_view kTexture = "Interface/Two.OZT";
constexpr std::string_view kModelResult = "models/monster/synthetic.nxmodel";
constexpr std::string_view kTextureResult = "textures/interface/two.tga.ktx2";
// The end of the reason of an index that cannot be used.
constexpr std::string_view kStartAgain =
    "; to start the cache again, delete its folder or choose another one";

// An installation with a model, a texture, a texture that the original game refuses too, a .bmd of another
// content and a file that is not opened, and the place of its cache.
struct Scene {
    fs::path root;
    fs::path data;
    fs::path cache;
};

[[nodiscard]] Bytes ModelFile() {
    return muimport::tests::MapCipherModelFile(muimport::tests::SyntheticModelBody());
}

[[nodiscard]] Scene MakeScene(std::string_view name) {
    const fs::path root = FreshFolder(name);
    Scene scene{.root = root, .data = root / "Data", .cache = root / "Cache"};
    WriteInstallationFile(scene.data, kModel, ModelFile());
    WriteInstallationFile(scene.data, kTexture, KnowledgeCenterTgaTexture());
    Bytes refused(muimport::formats::kJpegTexturePrefixSize, std::byte{0});
    const Bytes tga = KnowledgeCenterTgaTexture();
    refused.insert(refused.end(), tga.begin(), tga.end());
    WriteInstallationFile(scene.data, "Interface/Tga.OZJ", refused);
    WriteInstallationFile(scene.data, "Monster/Table.BMD", Bytes{std::byte{'T'}, std::byte{'A'}});
    WriteInstallationFile(scene.data, "readme.txt", Bytes{std::byte{1}});
    return scene;
}

[[nodiscard]] CacheFolder CreatedCache(const Scene& scene, const fs::path& cache) {
    auto folder = CacheFolder::Check(scene.data, cache);
    REQUIRE_MESSAGE(folder.has_value(), (folder ? std::string{} : folder.error().message));
    const auto created = folder->Create();
    REQUIRE_MESSAGE(created.has_value(), (created ? std::string{} : created.error().message));
    return std::move(*folder);
}

[[nodiscard]] nexum::core::Result<InstallationImport> ImportInto(const Scene& scene, const fs::path& cache) {
    const CacheFolder folder = CreatedCache(scene, cache);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    return ImportInstallation(scene.data, *listing, folder);
}

[[nodiscard]] InstallationImport Imported(const Scene& scene) {
    auto imported = ImportInto(scene, scene.cache);
    REQUIRE_MESSAGE(imported.has_value(), (imported ? std::string{} : imported.error().message));
    return std::move(*imported);
}

[[nodiscard]] std::string Refusal(const Scene& scene) {
    const auto imported = ImportInto(scene, scene.cache);
    REQUIRE_FALSE(imported.has_value());
    return imported.error().message;
}

[[nodiscard]] fs::path CachePath(const Scene& scene, std::string_view relative) {
    return scene.cache / muimport::tests::Utf8Path(relative);
}

// Puts the time of every file of the cache one hour back, so a result written again shows in its time.
void AgeCache(const Scene& scene) {
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator(scene.cache)) {
        if (entry.is_regular_file()) {
            fs::last_write_time(entry.path(), fs::last_write_time(entry.path()) - std::chrono::hours{1});
        }
    }
}

// The path of an entry of a snapshot with "/" between its parts, as the names of the cache write it: the
// snapshot writes it as the system does.
[[nodiscard]] std::string GenericPath(const FolderEntry& entry) {
    std::string text;
    for (const char8_t unit : muimport::tests::Utf8Path(entry.path).generic_u8string()) {
        text.push_back(static_cast<char>(unit));
    }
    return text;
}

// The entry of the snapshot of the cache for one path.
[[nodiscard]] FolderEntry EntryOf(const std::vector<FolderEntry>& snapshot, std::string_view path) {
    const auto found = std::ranges::find_if(
        snapshot, [path](const FolderEntry& entry) { return GenericPath(entry) == path; });
    REQUIRE(found != snapshot.end());
    return *found;
}

[[nodiscard]] Bytes IndexBytes(const Scene& scene) {
    return FileContent(scene.cache / "cache.nxindex");
}

[[nodiscard]] CacheIndex IndexOf(const Scene& scene) {
    auto index = nexum::assets::ParseCacheIndex(IndexBytes(scene));
    REQUIRE(index.has_value());
    return std::move(*index);
}

void WriteIndex(const Scene& scene, const CacheIndex& index) {
    const auto bytes = nexum::assets::WriteCacheIndex(index);
    REQUIRE(bytes.has_value());
    REQUIRE(nexum::platform::WriteFileBytes(scene.cache / "cache.nxindex", *bytes));
}

// The index with the result path of the model replaced by `path`, of the same size, byte by byte: an index
// that WriteCacheIndex would refuse.
[[nodiscard]] Bytes IndexWithModelResult(const Scene& scene, std::string_view path) {
    Bytes bytes = IndexBytes(scene);
    REQUIRE(path.size() == kModelResult.size());
    const auto from = std::as_bytes(std::span(kModelResult.data(), kModelResult.size()));
    const auto found = std::ranges::search(bytes, from);
    REQUIRE_FALSE(found.empty());
    std::ranges::copy(std::as_bytes(std::span(path.data(), path.size())), found.begin());
    return bytes;
}

TEST_CASE(
    "[0003-CA-11] the import writes the results and the index that the check finds, and the installation "
    "does not change") {
    const Scene scene = MakeScene("import_first");
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.notOpened == check->notOpened);
    CHECK(imported.check.cacheSize == check->cacheSize);
    CHECK(imported.kept.empty());
    CHECK(imported.removed.empty());

    const Bytes model = ModelFile();
    CHECK(FileContent(CachePath(scene, kModelResult)) ==
          muimport::convert::ConvertFile(muimport::convert::SourceKind::Model, model,
                                         nexum::core::Sha256Of(model))
              .result);
    const Bytes texture = KnowledgeCenterTgaTexture();
    CHECK(FileContent(CachePath(scene, kTextureResult)) ==
          muimport::convert::ConvertFile(muimport::convert::SourceKind::TgaTexture, texture,
                                         nexum::core::Sha256Of(texture))
              .result);
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});

    std::vector<std::string> paths;
    for (const FolderEntry& entry : FolderSnapshot(scene.cache)) {
        paths.push_back(GenericPath(entry));
    }
    CHECK(paths == std::vector<std::string>{"cache.nxindex", "models", "models/monster",
                                            "models/monster/synthetic.nxmodel", "textures",
                                            "textures/interface", "textures/interface/two.tga.ktx2"});
    // The size of the cache is the one of its files.
    CHECK(imported.check.cacheSize == FileContent(CachePath(scene, kModelResult)).size() +
                                          FileContent(CachePath(scene, kTextureResult)).size() +
                                          IndexBytes(scene).size());
}

TEST_CASE("[0003-CA-11] the same installation gives the same files, byte by byte, in two caches") {
    const Scene scene = MakeScene("import_twice_from_nothing");
    const fs::path other = scene.root / "Other";
    REQUIRE(ImportInto(scene, scene.cache).has_value());
    REQUIRE(ImportInto(scene, other).has_value());

    const auto first = FolderSnapshot(scene.cache);
    const auto second = FolderSnapshot(other);
    REQUIRE(first.size() == second.size());
    for (std::size_t at = 0; at < first.size(); ++at) {
        CAPTURE(first[at].path);
        CHECK(first[at].path == second[at].path);
        CHECK(first[at].type == second[at].type);
        if (first[at].type == fs::file_type::regular) {
            CHECK(FileContent(scene.cache / first[at].path) == FileContent(other / second[at].path));
        }
    }
}

TEST_CASE("[0003-CA-11] a second import keeps every file, writes no result again and gives the same index") {
    const Scene scene = MakeScene("import_again");
    const InstallationImport first = Imported(scene);
    const Bytes index = IndexBytes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    // Every file that was read: the refused texture, the texture, the model and the other content.
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == first.check.entries);
    CHECK(second.check.cacheSize == first.check.cacheSize);
    CHECK(IndexBytes(scene) == index);
    const auto after = FolderSnapshot(scene.cache);
    CHECK(EntryOf(after, kModelResult) == EntryOf(before, kModelResult));
    CHECK(EntryOf(after, kTextureResult) == EntryOf(before, kTextureResult));
}

TEST_CASE("[0003-CA-11] only a file that changed is converted again, and so is a result that is gone or has "
          "another size") {
    const Scene scene = MakeScene("import_changes");
    const InstallationImport first = Imported(scene);

    SUBCASE("a file of the installation that changed") {
        AgeCache(scene);
        const auto before = FolderSnapshot(scene.cache);
        Bytes texture = KnowledgeCenterTgaTexture();
        texture[22] = std::byte{0x7F};
        WriteInstallationFile(scene.data, kTexture, texture);

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 2, 3});
        const auto after = FolderSnapshot(scene.cache);
        CHECK(EntryOf(after, kModelResult) == EntryOf(before, kModelResult));
        CHECK(EntryOf(after, kTextureResult).lastWrite != EntryOf(before, kTextureResult).lastWrite);
        CHECK(FileContent(CachePath(scene, kTextureResult)) ==
              muimport::convert::ConvertFile(muimport::convert::SourceKind::TgaTexture, texture,
                                             nexum::core::Sha256Of(texture))
                  .result);
        CHECK(second.check.entries[1].sourceHash == nexum::core::Sha256Of(texture));
    }
    SUBCASE("a result that is gone") {
        const Bytes model = FileContent(CachePath(scene, kModelResult));
        fs::remove(CachePath(scene, kModelResult));

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 1, 3});
        CHECK(FileContent(CachePath(scene, kModelResult)) == model);
        CHECK(second.check.entries == first.check.entries);
    }
    SUBCASE("a result with another size") {
        const Bytes model = FileContent(CachePath(scene, kModelResult));
        Bytes longer = model;
        longer.push_back(std::byte{0});
        REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, kModelResult), longer));

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 1, 3});
        CHECK(FileContent(CachePath(scene, kModelResult)) == model);
    }
}

TEST_CASE(
    "[0003-CA-11] a result of the same size that came from another source or another conversion version is "
    "converted again") {
    // What an import cut in the middle leaves: a result written again, with the same size, and the previous
    // index, which says the result came from the source as it is now (the review of slice 3).
    const Scene scene = MakeScene("import_cut");
    const InstallationImport first = Imported(scene);
    const Bytes model = FileContent(CachePath(scene, kModelResult));
    const Bytes texture = FileContent(CachePath(scene, kTextureResult));
    auto parsed = nexum::assets::ParseModel(model);
    REQUIRE(parsed.has_value());

    // Writes `other`, of the same size as `result` and with other bytes, in its place.
    const auto writeOver = [&scene](std::string_view path, const Bytes& result, const Bytes& other) {
        REQUIRE(other.size() == result.size());
        REQUIRE(other != result);
        REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, path), other));
    };

    SUBCASE("a texture from another source of the same size") {
        // The import of a texture whose pixels changed was cut before its index, and the source went back.
        Bytes changed = KnowledgeCenterTgaTexture();
        changed[22] = std::byte{0x7F};
        writeOver(kTextureResult, texture,
                  muimport::convert::ConvertFile(muimport::convert::SourceKind::TgaTexture, changed,
                                                 nexum::core::Sha256Of(changed))
                      .result);

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 2, 3});
        CHECK(FileContent(CachePath(scene, kTextureResult)) == texture);
        CHECK(second.check.entries == first.check.entries);
    }
    SUBCASE("a model of another conversion version") {
        // The import of a newer importer was cut before its index, and the older one runs again.
        parsed->conversionVersion = muimport::convert::kConversionVersion + 1;
        const auto other = nexum::assets::WriteModel(*parsed);
        REQUIRE(other.has_value());
        writeOver(kModelResult, model, *other);

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 1, 3});
        CHECK(FileContent(CachePath(scene, kModelResult)) == model);
    }
    SUBCASE("a model from another source") {
        parsed->source.bytes[0] ^= std::byte{0x01};
        const auto other = nexum::assets::WriteModel(*parsed);
        REQUIRE(other.has_value());
        writeOver(kModelResult, model, *other);

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 1, 3});
        CHECK(FileContent(CachePath(scene, kModelResult)) == model);
    }
    SUBCASE("a result that is not a file of the engine") {
        writeOver(kModelResult, model, Bytes(model.size(), std::byte{'X'}));

        const InstallationImport second = Imported(scene);
        CHECK(second.kept == std::vector<std::size_t>{0, 1, 3});
        CHECK(FileContent(CachePath(scene, kModelResult)) == model);
    }
}

TEST_CASE("[0003-CA-11] with another conversion version in the index, every file is converted again") {
    const Scene scene = MakeScene("import_new_version");
    static_cast<void>(Imported(scene));
    CacheIndex index = IndexOf(scene);
    index.conversionVersion = muimport::convert::kConversionVersion + 1;
    WriteIndex(scene, index);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept.empty());
    CHECK(second.removed.empty());
    const auto after = FolderSnapshot(scene.cache);
    CHECK(EntryOf(after, kModelResult).lastWrite != EntryOf(before, kModelResult).lastWrite);
    CHECK(EntryOf(after, kTextureResult).lastWrite != EntryOf(before, kTextureResult).lastWrite);
    CHECK(IndexOf(scene).conversionVersion == muimport::convert::kConversionVersion);
}

TEST_CASE(
    "[0003-CA-11] the result of a file that left the installation, or that is now refused, is removed, and "
    "only it") {
    const Scene scene = MakeScene("import_removals");
    static_cast<void>(Imported(scene));
    WriteInstallationFile(scene.cache, "notes.txt", Bytes{std::byte{1}});
    WriteInstallationFile(scene.cache, "models/monster/mine.nxmodel", Bytes{std::byte{2}});
    fs::remove(scene.data / "Monster" / "Synthetic.bmd");
    Bytes bits24 = KnowledgeCenterTgaTexture();
    bits24[20] = std::byte{24};
    WriteInstallationFile(scene.data, kTexture, bits24);

    const InstallationImport second = Imported(scene);
    // In the order of the previous index: the texture comes before the model.
    CHECK(second.removed == std::vector<std::string>{std::string(kTextureResult), std::string(kModelResult)});
    CHECK_FALSE(fs::exists(CachePath(scene, kModelResult)));
    CHECK_FALSE(fs::exists(CachePath(scene, kTextureResult)));
    // A file of the cache that no index names stays.
    CHECK(fs::exists(scene.cache / "notes.txt"));
    CHECK(fs::exists(scene.cache / "models" / "monster" / "mine.nxmodel"));
    CHECK(IndexOf(scene).entries == second.check.entries);
    CHECK(second.check.entries.size() == 3);
}

TEST_CASE("[0003-CA-11] an index that is not valid is refused, and nothing is written or removed") {
    const Scene scene = MakeScene("import_bad_index");
    static_cast<void>(Imported(scene));
    // A model that left the installation, so the import would remove its result.
    fs::remove(scene.data / "Monster" / "Synthetic.bmd");
    const Bytes victim{std::byte{'V'}};
    WriteInstallationFile(scene.root, "outside/aaaaaaaaaaaaa.nxmodel", victim);
    WriteInstallationFile(scene.root, "outside/aaaaaaaaaaaaaaa.nxmodel", victim);

    struct Case {
        std::string_view path;
        std::string_view reason;
    };
    for (const Case& refused : {
             Case{"../outside/aaaaaaaaaaaaa.nxmodel",
                  "the result path of entry 2 has the part .. at its byte 0"},
             Case{"/outside/aaaaaaaaaaaaaaa.nxmodel",
                  "the result path of entry 2 has an empty part at its byte 0"},
         }) {
        CAPTURE(refused.path);
        const Bytes index = IndexBytes(scene);
        const Bytes bad = IndexWithModelResult(scene, refused.path);
        REQUIRE(nexum::platform::WriteFileBytes(scene.cache / "cache.nxindex", bad));
        const auto before = FolderSnapshot(scene.root);

        CHECK(Refusal(scene) == "the index of the cache is not valid: " + std::string(refused.reason) +
                                    std::string(kStartAgain));
        CHECK(FolderSnapshot(scene.root) == before);
        REQUIRE(nexum::platform::WriteFileBytes(scene.cache / "cache.nxindex", index));
    }
    CHECK(FileContent(scene.root / "outside" / "aaaaaaaaaaaaa.nxmodel") == victim);
    CHECK(FileContent(scene.root / "outside" / "aaaaaaaaaaaaaaa.nxmodel") == victim);

    const Bytes garbage{std::byte{'X'}, std::byte{'Y'}};
    REQUIRE(nexum::platform::WriteFileBytes(scene.cache / "cache.nxindex", garbage));
    const auto before = FolderSnapshot(scene.root);
    CHECK(Refusal(scene) ==
          "the index of the cache is not valid: " + nexum::assets::ParseCacheIndex(garbage).error().message +
              std::string(kStartAgain));
    CHECK(FolderSnapshot(scene.root) == before);
}

TEST_CASE("[0003-CA-11] a result whose folder is a link to outside the cache stops the import, which neither "
          "writes nor removes it") {
    const Scene scene = MakeScene("import_link_out");
    static_cast<void>(Imported(scene));
    const Bytes index = IndexBytes(scene);
    const fs::path outside = scene.root / "Outside";
    const Bytes victim{std::byte{'V'}};
    WriteInstallationFile(outside, "monster/synthetic.nxmodel", victim);
    fs::remove_all(scene.cache / "models");
    LinkFolder(scene.cache / "models", outside);
    const std::string reason = "the result models/monster/synthetic.nxmodel is not inside the folder of the "
                               "cache after the links of its folders are resolved";

    SUBCASE("to write it") {
        // Without a previous index, the import has nothing to remove: the refusal comes from the writing, and
        // the import stops there, before its index.
        fs::remove(scene.cache / "cache.nxindex");
        CHECK(Refusal(scene) == reason);
        CHECK_FALSE(fs::exists(scene.cache / "cache.nxindex"));
    }
    SUBCASE("to remove it") {
        fs::remove(scene.data / "Monster" / "Synthetic.bmd");
        CHECK(Refusal(scene) == reason);
        // The import stopped before its index.
        CHECK(IndexBytes(scene) == index);
    }
    CHECK(FileContent(outside / "monster" / "synthetic.nxmodel") == victim);
}

// The heights of one map of the scene of the heights: the file, its grid in the cache, its kind and the bits
// of its mode, and the position of its entry.
struct MapHeights {
    std::string_view source;
    std::string_view result;
    muimport::convert::SourceKind kind;
    std::uint64_t bits;
    std::size_t at;
};

// In the order of the listing, after the four files of the scene.
constexpr std::array<MapHeights, 3> kMapHeights{{
    {.source = "World1/TerrainHeight.OZB",
     .result = "heights/world1/terrainheight.nxheight",
     .kind = muimport::convert::SourceKind::EightBitHeights,
     .bits = 8,
     .at = 4},
    {.source = "World43/TerrainHeight.OZB",
     .result = "heights/world43/terrainheight.nxheight",
     .kind = muimport::convert::SourceKind::TwentyFourBitHeights,
     .bits = 24,
     .at = 5},
    {.source = "World56/TerrainHeight.OZB",
     .result = "heights/world56/terrainheight.nxheight",
     .kind = muimport::convert::SourceKind::EightBitHeightsTimesThree,
     .bits = 8,
     .at = 6},
}};

// The scene with the heights of three maps, one of each mode, with the synthetic files of the knowledge
// center, and an .OZB that is not opened.
[[nodiscard]] Scene MakeHeightScene(std::string_view name) {
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, kMapHeights[0].source, muimport::tests::EightBitVectorFile());
    WriteInstallationFile(scene.data, kMapHeights[1].source, muimport::tests::TwentyFourBitVectorFile());
    WriteInstallationFile(scene.data, kMapHeights[2].source, muimport::tests::EightBitVectorFile());
    WriteInstallationFile(scene.data, "World1/Other.OZB", Bytes{std::byte{1}});
    return scene;
}

// Whether two files have the same bytes. A grid has 262196 of them, too many for a failure to show.
[[nodiscard]] bool SameBytes(const Bytes& one, const Bytes& other) {
    return one == other;
}

// The conversion of a whole file of a kind, as the importer converts it.
[[nodiscard]] Bytes ConvertedResult(muimport::convert::SourceKind kind, const Bytes& file) {
    return muimport::convert::ConvertFile(kind, file, nexum::core::Sha256Of(file)).result;
}

// Every result of the scene of the heights.
[[nodiscard]] std::vector<std::string_view> HeightSceneResults() {
    std::vector<std::string_view> results{kModelResult, kTextureResult};
    for (const MapHeights& heights : kMapHeights) {
        results.push_back(heights.result);
    }
    return results;
}

TEST_CASE("[0007-CA-06] the import writes the grid of the heights of each map in the cache, with the entry "
          "that the check finds") {
    const Scene scene = MakeHeightScene("import_heights");
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.notOpened == check->notOpened);
    CHECK(imported.check.notOpened == std::map<std::string, std::uint64_t>{{"ozb", 1}, {"txt", 1}});
    CHECK(imported.check.cacheSize == check->cacheSize);
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});

    REQUIRE(imported.check.entries.size() == 7);
    for (const MapHeights& heights : kMapHeights) {
        CAPTURE(heights.source);
        const Bytes file = FileContent(scene.data / muimport::tests::Utf8Path(heights.source));
        const Bytes grid = FileContent(CachePath(scene, heights.result));
        CHECK(SameBytes(grid, ConvertedResult(heights.kind, file)));
        const auto origin = nexum::assets::ParseHeightFieldOrigin(grid);
        REQUIRE(origin.has_value());
        CHECK(origin->conversionVersion == muimport::convert::kConversionVersion);
        CHECK(origin->source == nexum::core::Sha256Of(file));

        const nexum::assets::CacheEntry& entry = imported.check.entries[heights.at];
        CHECK(entry.source == heights.source);
        CHECK(entry.outcome == nexum::assets::CacheOutcome::Converted);
        CHECK(entry.resultKind == nexum::assets::CacheResultKind::HeightField);
        CHECK(entry.result == heights.result);
        CHECK(entry.resultSize == grid.size());
        CHECK(entry.counts ==
              std::vector<nexum::assets::CacheCount>{{.name = "bits", .value = heights.bits}});
    }
    // The two maps of 8 bits have the same file, and the folder of the map 55 gives it the factor 3.0.
    const auto timesOneAndHalf =
        nexum::assets::ParseHeightField(FileContent(CachePath(scene, kMapHeights[0].result)));
    const auto timesThree =
        nexum::assets::ParseHeightField(FileContent(CachePath(scene, kMapHeights[2].result)));
    REQUIRE(timesOneAndHalf.has_value());
    REQUIRE(timesThree.has_value());
    CHECK(timesOneAndHalf->heights[1] == 1.5F);
    CHECK(timesThree->heights[1] == 3.0F);

    // The size of the cache is the one of its files.
    std::uint64_t size = IndexBytes(scene).size();
    for (const std::string_view result : HeightSceneResults()) {
        size += FileContent(CachePath(scene, result)).size();
    }
    CHECK(imported.check.cacheSize == size);
}

TEST_CASE("[0007-CA-06] a second import keeps the heights of every map, and writes no grid again") {
    const Scene scene = MakeHeightScene("import_heights_again");
    const InstallationImport first = Imported(scene);
    const Bytes index = IndexBytes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == first.check.entries);
    CHECK(second.check.cacheSize == first.check.cacheSize);
    CHECK(IndexBytes(scene) == index);
    const auto after = FolderSnapshot(scene.cache);
    for (const std::string_view result : HeightSceneResults()) {
        CAPTURE(result);
        CHECK(EntryOf(after, result) == EntryOf(before, result));
    }
}

TEST_CASE("[0007-CA-06] a grid of the same size that came from another source or another conversion version "
          "is converted again") {
    // What an import cut in the middle leaves: a grid written again, with the same size, and the previous
    // index, which says the grid came from the heights as they are now.
    const Scene scene = MakeHeightScene("import_heights_cut");
    const InstallationImport first = Imported(scene);
    const MapHeights& heights = kMapHeights[0];
    const fs::path place = CachePath(scene, heights.result);
    const Bytes grid = FileContent(place);
    auto parsed = nexum::assets::ParseHeightField(grid);
    REQUIRE(parsed.has_value());

    // Writes `other`, of the same size as the grid and with other bytes, in its place.
    const auto writeOver = [&place, &grid](const Bytes& other) {
        REQUIRE(other.size() == grid.size());
        REQUIRE(other != grid);
        REQUIRE(nexum::platform::WriteFileBytes(place, other));
    };

    SUBCASE("a grid from another source of the same size") {
        // The import of heights that changed was cut before its index, and the file went back.
        Bytes changed = muimport::tests::EightBitVectorFile();
        changed[2'000] ^= std::byte{0x01};
        writeOver(ConvertedResult(heights.kind, changed));
    }
    SUBCASE("a grid of another conversion version") {
        // The import of a newer importer was cut before its index, and the older one runs again.
        parsed->conversionVersion = muimport::convert::kConversionVersion + 1;
        writeOver(nexum::assets::WriteHeightField(*parsed).value());
    }
    SUBCASE("a result that is not a grid of the engine") {
        writeOver(Bytes(grid.size(), std::byte{'X'}));
    }

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 5, 6});
    CHECK(SameBytes(FileContent(place), grid));
    CHECK(second.check.entries == first.check.entries);
}

TEST_CASE("[0007-CA-06] the conversion version of today converts every file of a cache of version 1 again, "
          "once") {
    CHECK(muimport::convert::kConversionVersion == 3);
    const Scene scene = MakeHeightScene("import_version_two");
    static_cast<void>(Imported(scene));
    std::map<std::string_view, Bytes> written;
    for (const std::string_view result : HeightSceneResults()) {
        written[result] = FileContent(CachePath(scene, result));
    }

    // The cache that the conversion version 1 wrote: its index and each result with that version.
    CacheIndex index = IndexOf(scene);
    index.conversionVersion = 1;
    WriteIndex(scene, index);
    const auto rewrite = [&scene](std::string_view result, const nexum::core::Result<Bytes>& bytes) {
        REQUIRE(bytes.has_value());
        REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, result), *bytes));
    };
    auto model = nexum::assets::ParseModel(written[kModelResult]);
    REQUIRE(model.has_value());
    model->conversionVersion = 1;
    rewrite(kModelResult, nexum::assets::WriteModel(*model));
    auto texture = nexum::assets::ParseTexture(written[kTextureResult]);
    REQUIRE(texture.has_value());
    texture->conversionVersion = 1;
    rewrite(kTextureResult, nexum::assets::WriteTexture(*texture));
    for (const MapHeights& heights : kMapHeights) {
        auto grid = nexum::assets::ParseHeightField(written[heights.result]);
        REQUIRE(grid.has_value());
        grid->conversionVersion = 1;
        rewrite(heights.result, nexum::assets::WriteHeightField(*grid));
    }
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept.empty());
    CHECK(second.removed.empty());
    CHECK(IndexOf(scene).conversionVersion == 3);
    const auto after = FolderSnapshot(scene.cache);
    for (const std::string_view result : HeightSceneResults()) {
        CAPTURE(result);
        CHECK(EntryOf(after, result).lastWrite != EntryOf(before, result).lastWrite);
        // The same bytes as before, with the version 3 in the header.
        CHECK(SameBytes(FileContent(CachePath(scene, result)), written[result]));
    }
    CHECK(nexum::assets::ParseModelOrigin(FileContent(CachePath(scene, kModelResult)))
              .value()
              .conversionVersion == 3);
    CHECK(nexum::assets::ParseTextureOrigin(FileContent(CachePath(scene, kTextureResult)))
              .value()
              .conversionVersion == 3);
    for (const MapHeights& heights : kMapHeights) {
        CHECK(nexum::assets::ParseHeightFieldOrigin(FileContent(CachePath(scene, heights.result)))
                  .value()
                  .conversionVersion == 3);
    }

    // Once: the next import keeps every file, and writes no result again.
    AgeCache(scene);
    const auto converted = FolderSnapshot(scene.cache);
    const InstallationImport third = Imported(scene);
    CHECK(third.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6});
    const auto last = FolderSnapshot(scene.cache);
    for (const std::string_view result : HeightSceneResults()) {
        CAPTURE(result);
        CHECK(EntryOf(last, result) == EntryOf(converted, result));
    }
}

// The scene with three tables the same as their profiles and a .cws without a profile. In the order of the
// listing, the entries are: 0 Gate.bmd, 1 and 2 the textures, 3 Local/Eng/BuffEffect_Eng.bmd, 4 and 5 the two
// .bmd of the scene, 6 World74/CWScript74.cws and 7 World78/CWScript78.cws.
[[nodiscard]] Scene MakeTableScene(std::string_view name) {
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "Gate.bmd", muimport::tests::GateFile(7'168));
    WriteInstallationFile(scene.data, "Local/Eng/BuffEffect_Eng.bmd", muimport::tests::BuffEffectFile());
    WriteInstallationFile(scene.data, "World74/CWScript74.cws", muimport::tests::CameraPathFile());
    WriteInstallationFile(scene.data, "World78/CWScript78.cws", muimport::tests::CameraPathFile());
    return scene;
}

// The outcome and the counts of the entries of the tables of the scene of the tables, and of its .cws without
// a profile, as the conversion versions since the 2 give them.
void CheckTableEntries(const std::vector<nexum::assets::CacheEntry>& entries) {
    using nexum::assets::CacheCount;
    using nexum::assets::CacheOutcome;
    REQUIRE(entries.size() == 8);
    CHECK(entries[0].source == "Gate.bmd");
    CHECK(entries[0].outcome == CacheOutcome::Checked);
    CHECK(entries[0].counts.empty());
    CHECK(entries[3].source == "Local/Eng/BuffEffect_Eng.bmd");
    CHECK(entries[3].outcome == CacheOutcome::Checked);
    CHECK(entries[3].counts ==
          std::vector<CacheCount>{{.name = "checksum", .value = muimport::tests::kBuffEffectChecksum},
                                  {.name = "records", .value = 158}});
    CHECK(entries[6].source == "World74/CWScript74.cws");
    CHECK(entries[6].outcome == CacheOutcome::Checked);
    CHECK(entries[6].counts == std::vector<CacheCount>{{.name = "records", .value = 10}});
    CHECK(entries[7].source == "World78/CWScript78.cws");
    CHECK(entries[7].outcome == CacheOutcome::OtherContent);
    for (const std::size_t at : std::array<std::size_t, 4>{0, 3, 6, 7}) {
        CAPTURE(at);
        CHECK(entries[at].messages.empty());
        CHECK(entries[at].resultKind == nexum::assets::CacheResultKind::None);
        CHECK(entries[at].result.empty());
        CHECK(entries[at].resultSize == 0);
    }
}

TEST_CASE("[0007-CA-07] the import keeps each table in the index as checked, writes nothing of it in the "
          "cache, and a second import keeps it") {
    const Scene scene = MakeTableScene("import_tables");
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.cacheSize == check->cacheSize);
    CheckTableEntries(imported.check.entries);
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});
    // The cache of the scene without the tables: only the index has more.
    std::vector<std::string> paths;
    for (const FolderEntry& entry : FolderSnapshot(scene.cache)) {
        paths.push_back(GenericPath(entry));
    }
    CHECK(paths == std::vector<std::string>{"cache.nxindex", "models", "models/monster",
                                            "models/monster/synthetic.nxmodel", "textures",
                                            "textures/interface", "textures/interface/two.tga.ktx2"});
    CHECK(imported.check.cacheSize == FileContent(CachePath(scene, kModelResult)).size() +
                                          FileContent(CachePath(scene, kTextureResult)).size() +
                                          IndexBytes(scene).size());

    const Bytes index = IndexBytes(scene);
    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == imported.check.entries);
    CHECK(IndexBytes(scene) == index);
}

TEST_CASE("[0007-CA-07] a table that the conversion version 1 kept as another content is checked by the "
          "version of today") {
    const Scene scene = MakeTableScene("import_tables_version_one");
    static_cast<void>(Imported(scene));

    // The index of the version 1: each .bmd of a table as another content, as the reading of a model found
    // it, and no .cws, which it did not open.
    CacheIndex index = IndexOf(scene);
    index.conversionVersion = 1;
    std::erase_if(index.entries,
                  [](const nexum::assets::CacheEntry& entry) { return entry.source.ends_with(".cws"); });
    for (nexum::assets::CacheEntry& entry : index.entries) {
        if (entry.outcome == nexum::assets::CacheOutcome::Checked) {
            entry.outcome = nexum::assets::CacheOutcome::OtherContent;
            entry.counts.clear();
            entry.messages.clear();
        }
    }
    WriteIndex(scene, index);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept.empty());
    CHECK(IndexOf(scene).conversionVersion == 3);
    CheckTableEntries(second.check.entries);
    CheckTableEntries(IndexOf(scene).entries);
}

TEST_CASE("[0007-CA-08] the check and the import give the whole check of each table that they read, and a "
          "second import checks each kept table again") {
    using muimport::app::CheckedTable;
    using muimport::formats::CheckTable;
    using muimport::formats::TableProfile;
    const Scene scene = MakeTableScene("import_table_checks");
    const std::vector<CheckedTable> expected{
        {.entry = 0, .check = CheckTable(muimport::tests::GateFile(7'168), TableProfile::Gate)},
        {.entry = 3, .check = CheckTable(muimport::tests::BuffEffectFile(), TableProfile::BuffEffect)},
        {.entry = 6, .check = CheckTable(muimport::tests::CameraPathFile(), TableProfile::CwScript)},
    };
    // The numbers that the index does not keep: the count of the header and the computed checksum.
    CHECK(expected[1].check.quantities ==
          std::vector<muimport::formats::TableQuantity>{{.name = "N", .value = 158}});
    CHECK(expected[1].check.computedChecksum == muimport::tests::kBuffEffectChecksum);
    CHECK(expected[2].check.quantities ==
          std::vector<muimport::formats::TableQuantity>{{.name = "n", .value = 10}});

    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());
    CHECK(check->tables == expected);

    const InstallationImport imported = Imported(scene);
    CHECK(imported.kept.empty());
    CHECK(imported.check.tables == expected);
    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7});
    CHECK(second.check.tables == expected);
}

// The scene with the audio files of the folder of the plan, Sound/a.wav and Sound/b.wav, whose bytes "a" and
// "b" have a kind that is not known, and an MP3. In the order of the listing, the entries are: 0 and 1 the
// textures, 2 and 3 the two .bmd of the scene, 4 Music/Theme.mp3, 5 Sound/a.wav and 6 Sound/b.wav.
[[nodiscard]] Scene MakeAudioScene(std::string_view name) {
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "Music/Theme.mp3",
                          muimport::tests::audio::TwoFrames(muimport::tests::audio::kMpeg1Layer3,
                                                            muimport::tests::audio::kMpeg1Layer3FrameSize));
    WriteInstallationFile(scene.data, "Sound/a.wav", muimport::tests::audio::Text("a"));
    WriteInstallationFile(scene.data, "Sound/b.wav", muimport::tests::audio::Text("b"));
    return scene;
}

// The hash of a folder, in small hexadecimal digits, or "none".
[[nodiscard]] std::string HashText(const muimport::app::AudioFolder& folder) {
    return folder.hash ? nexum::core::ToString(*folder.hash) : "none";
}

TEST_CASE(
    "[0007-CA-09] the import keeps each audio file in the index as checked, writes nothing of it in the "
    "cache, and a second import keeps it, with the same hash of each folder") {
    using nexum::assets::CacheOutcome;
    const Scene scene = MakeAudioScene("import_audio");
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.cacheSize == check->cacheSize);
    REQUIRE(imported.check.entries.size() == 7);
    for (const std::size_t at : std::array<std::size_t, 3>{4, 5, 6}) {
        CAPTURE(at);
        CHECK(imported.check.entries[at].outcome == CacheOutcome::Checked);
        CHECK(imported.check.entries[at].resultKind == nexum::assets::CacheResultKind::None);
        CHECK(imported.check.entries[at].result.empty());
    }
    CHECK(imported.check.entries[4].counts.front() ==
          nexum::assets::CacheCount{.name = "audio kind", .value = 4});
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});
    // The cache of the scene without the audio files: only the index has more.
    std::vector<std::string> paths;
    for (const FolderEntry& entry : FolderSnapshot(scene.cache)) {
        paths.push_back(GenericPath(entry));
    }
    CHECK(paths == std::vector<std::string>{"cache.nxindex", "models", "models/monster",
                                            "models/monster/synthetic.nxmodel", "textures",
                                            "textures/interface", "textures/interface/two.tga.ktx2"});

    CHECK(imported.check.audioFolders == check->audioFolders);
    REQUIRE(imported.check.audioFolders.size() == 2);
    CHECK(imported.check.audioFolders[0].name == "Music");
    CHECK(imported.check.audioFolders[0].hash.has_value());
    CHECK(imported.check.audioFolders[1].name == "Sound");
    CHECK(HashText(imported.check.audioFolders[1]) ==
          "b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be");

    const Bytes index = IndexBytes(scene);
    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == imported.check.entries);
    CHECK(second.check.audioFolders == imported.check.audioFolders);
    CHECK(IndexBytes(scene) == index);
}

TEST_CASE(
    "[0007-CA-09] an audio file that changed is identified again, and the hash of its folder comes from "
    "the kept files and from it, the same as a check gives") {
    const Scene scene = MakeAudioScene("import_audio_changed");
    static_cast<void>(Imported(scene));
    // Sound/b.wav becomes a WAV of PCM.
    using muimport::tests::audio::Data;
    using muimport::tests::audio::Pcm;
    using muimport::tests::audio::Wav;
    WriteInstallationFile(scene.data, "Sound/b.wav", Wav({Pcm(2, 44'100, 16), Data(8)}));

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5});
    REQUIRE(second.check.entries.size() == 7);
    CHECK(second.check.entries[6].source == "Sound/b.wav");
    CHECK(second.check.entries[6].messages.empty());
    CHECK(second.check.entries[6].counts.front() ==
          nexum::assets::CacheCount{.name = "audio kind", .value = 1});

    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());
    CHECK(second.check.entries == check->entries);
    CHECK(second.check.audioFolders == check->audioFolders);
    REQUIRE(second.check.audioFolders.size() == 2);
    CHECK(second.check.audioFolders[1].name == "Sound");
    CHECK(second.check.audioFolders[1].hash.has_value());
    CHECK(HashText(second.check.audioFolders[1]) !=
          "b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be");
}

// The attributes of one map of the scene of the attributes: the file, its grid in the cache, the number of
// its folder, the one of its file and the bytes of each cell, and the position of its entry.
struct MapAttributes {
    std::string_view source;
    std::string_view result;
    std::uint32_t folder;
    std::uint32_t file;
    std::uint64_t bytesPerCell;
    std::size_t at;
};

// In the order of the listing, between the heights of the maps. The last one is a grid of a state of its map.
constexpr std::array<MapAttributes, 3> kMapAttributes{{
    {.source = "World1/EncTerrain1.att",
     .result = "attributes/world1/terrain1.nxcells",
     .folder = 1,
     .file = 1,
     .bytesPerCell = 1,
     .at = 4},
    {.source = "World2/EncTerrain2.att",
     .result = "attributes/world2/terrain2.nxcells",
     .folder = 2,
     .file = 2,
     .bytesPerCell = 2,
     .at = 6},
    {.source = "World31/EncTerrain311.att",
     .result = "attributes/world31/terrain311.nxcells",
     .folder = 31,
     .file = 311,
     .bytesPerCell = 2,
     .at = 7},
}};

// The positions, among the entries of the scene of the attributes, of the files that slice 7 opened too: the
// four files of the scene and the heights of the three maps.
[[nodiscard]] std::vector<std::size_t> PositionsOfSlice7() {
    return {0, 1, 2, 3, 5, 8, 9};
}

// Adds the attributes of three maps to the scene of the heights, with the synthetic files of the knowledge
// center, all of the map 1, so the reading of the other folders gives its warnings; and two .att that are not
// opened.
void AddAttributes(const Scene& scene) {
    using muimport::tests::EncryptedAttributes;
    using muimport::tests::PlainVectorAttributes;
    for (const MapAttributes& attributes : kMapAttributes) {
        WriteInstallationFile(scene.data, attributes.source,
                              EncryptedAttributes(PlainVectorAttributes(attributes.bytesPerCell)));
    }
    WriteInstallationFile(scene.data, "World1/EncTerrain1_SERVER.att", Bytes{std::byte{1}});
    WriteInstallationFile(scene.data, "World1/Terrain.att", Bytes{std::byte{1}});
}

// The conversion of the attributes of a map, as the importer converts them.
[[nodiscard]] muimport::convert::ConvertedFile ConvertedMap(const MapAttributes& attributes,
                                                            const Bytes& file) {
    return muimport::convert::ConvertAttributeFile(
        file, {.folder = attributes.folder, .file = attributes.file}, nexum::core::Sha256Of(file));
}

// The grid of each map in the cache and its entry, as the conversion of its file gives them.
void CheckGrids(const Scene& scene, const std::vector<nexum::assets::CacheEntry>& entries) {
    REQUIRE(entries.size() == 10);
    for (const MapAttributes& attributes : kMapAttributes) {
        CAPTURE(attributes.source);
        const Bytes file = FileContent(scene.data / muimport::tests::Utf8Path(attributes.source));
        const Bytes grid = FileContent(CachePath(scene, attributes.result));
        const muimport::convert::ConvertedFile converted = ConvertedMap(attributes, file);
        CHECK(SameBytes(grid, converted.result));
        const auto origin = nexum::assets::ParseCellFieldOrigin(grid);
        REQUIRE(origin.has_value());
        CHECK(origin->conversionVersion == muimport::convert::kConversionVersion);
        CHECK(origin->source == nexum::core::Sha256Of(file));

        const nexum::assets::CacheEntry& entry = entries[attributes.at];
        CHECK(entry.source == attributes.source);
        CHECK(entry.outcome == nexum::assets::CacheOutcome::Converted);
        CHECK(entry.resultKind == nexum::assets::CacheResultKind::CellField);
        CHECK(entry.result == attributes.result);
        CHECK(entry.resultSize == grid.size());
        CHECK(entry.counts == std::vector<nexum::assets::CacheCount>{
                                  {.name = "bytes per cell", .value = attributes.bytesPerCell},
                                  {.name = "client walks", .value = muimport::tests::kVectorWalks},
                                  {.name = "server walks", .value = muimport::tests::kVectorWalks}});
        CHECK(entry.messages == converted.messages);
    }
    // The file of the map 1 has the warnings of the reading only in the folders of the other maps: the number
    // of the map, and the control cell of the folder 2.
    CHECK(entries[kMapAttributes[0].at].messages.empty());
    CHECK(entries[kMapAttributes[1].at].messages.size() == 2);
    CHECK(entries[kMapAttributes[2].at].messages.size() == 1);
}

// The entries at `positions`.
[[nodiscard]] std::vector<nexum::assets::CacheEntry>
EntriesAt(const std::vector<nexum::assets::CacheEntry>& entries, const std::vector<std::size_t>& positions) {
    std::vector<nexum::assets::CacheEntry> chosen;
    for (const std::size_t at : positions) {
        REQUIRE(at < entries.size());
        chosen.push_back(entries[at]);
    }
    return chosen;
}

// Every result of slice 7 is as it was in `before`, a snapshot of the cache: none was written again.
void CheckNotWrittenAgain(const Scene& scene, const std::vector<FolderEntry>& before) {
    const auto after = FolderSnapshot(scene.cache);
    for (const std::string_view result : HeightSceneResults()) {
        CAPTURE(result);
        CHECK(EntryOf(after, result) == EntryOf(before, result));
    }
}

TEST_CASE(
    "[0008-CA-08] the import writes the grid of the attributes of each map in the cache, with the entry "
    "that the check finds") {
    const Scene scene = MakeHeightScene("import_attributes");
    AddAttributes(scene);
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.notOpened == check->notOpened);
    CHECK(imported.check.notOpened ==
          std::map<std::string, std::uint64_t>{{"att", 2}, {"ozb", 1}, {"txt", 1}});
    CHECK(imported.check.cacheSize == check->cacheSize);
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});
    CheckGrids(scene, imported.check.entries);

    // The size of the cache is the one of its files.
    std::uint64_t size = 0;
    for (const FolderEntry& entry : FolderSnapshot(scene.cache)) {
        size += entry.size;
    }
    CHECK(imported.check.cacheSize == size);
}

TEST_CASE("[0008-CA-08] the import over a cache of slice 7 converts only the attributes of the maps, and "
          "keeps the rest") {
    // Slice 7 did not open the .att, so its index has no entry of them: it is the index of the same
    // installation without them, with the same version of the format and, here, the conversion version of
    // today.
    const Scene scene = MakeHeightScene("import_attributes_over_slice_7");
    const InstallationImport first = Imported(scene);
    CHECK(IndexOf(scene).conversionVersion == 3);
    CHECK(std::ranges::none_of(IndexOf(scene).entries, [](const nexum::assets::CacheEntry& entry) {
        return entry.resultKind == nexum::assets::CacheResultKind::CellField;
    }));
    AddAttributes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == PositionsOfSlice7());
    CHECK(second.removed.empty());
    CHECK(IndexOf(scene).conversionVersion == 3);
    CHECK(IndexOf(scene).entries == second.check.entries);
    CheckGrids(scene, second.check.entries);
    CHECK(EntriesAt(second.check.entries, PositionsOfSlice7()) == first.check.entries);
    CheckNotWrittenAgain(scene, before);
}

TEST_CASE("[0008-CA-08] a second import keeps the attributes of every map, and writes no grid again") {
    const Scene scene = MakeHeightScene("import_attributes_again");
    AddAttributes(scene);
    const InstallationImport first = Imported(scene);
    const Bytes index = IndexBytes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == first.check.entries);
    CHECK(second.check.cacheSize == first.check.cacheSize);
    CHECK(SameBytes(IndexBytes(scene), index));
    const auto after = FolderSnapshot(scene.cache);
    for (const MapAttributes& attributes : kMapAttributes) {
        CAPTURE(attributes.result);
        CHECK(EntryOf(after, attributes.result) == EntryOf(before, attributes.result));
    }
    CheckNotWrittenAgain(scene, before);
    CheckGrids(scene, second.check.entries);
}

TEST_CASE("[0008-CA-08] attributes that the index keeps without the counts of walking are kept as they are, "
          "without converting them again") {
    // What an importer of before these counts left: the same grids, of the same conversion version, and
    // entries with only the bytes per cell.
    const Scene scene = MakeHeightScene("import_attributes_without_walks");
    AddAttributes(scene);
    static_cast<void>(Imported(scene));
    CacheIndex index = IndexOf(scene);
    for (const MapAttributes& attributes : kMapAttributes) {
        REQUIRE(index.entries[attributes.at].counts.size() == 3);
        index.entries[attributes.at].counts.resize(1);
    }
    WriteIndex(scene, index);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6, 7, 8, 9});
    CHECK(second.check.entries == index.entries);
    CHECK(IndexOf(scene).entries == index.entries);
    const auto after = FolderSnapshot(scene.cache);
    for (const MapAttributes& attributes : kMapAttributes) {
        CAPTURE(attributes.result);
        CHECK(second.check.entries[attributes.at].counts ==
              std::vector<nexum::assets::CacheCount>{
                  {.name = "bytes per cell", .value = attributes.bytesPerCell}});
        CHECK(EntryOf(after, attributes.result) == EntryOf(before, attributes.result));
    }
}

TEST_CASE("[0008-CA-08] a cell grid of the same size that came from another source or another conversion "
          "version is converted again") {
    // What an import cut in the middle leaves: a grid written again, with the same size, and the previous
    // index, which says the grid came from the attributes as they are now.
    const Scene scene = MakeHeightScene("import_attributes_over_another");
    AddAttributes(scene);
    const InstallationImport first = Imported(scene);
    const MapAttributes& attributes = kMapAttributes[0];
    const fs::path place = CachePath(scene, attributes.result);
    const Bytes grid = FileContent(place);
    auto parsed = nexum::assets::ParseCellField(grid);
    REQUIRE(parsed.has_value());

    // Writes `other`, of the same size as the grid and with other bytes, in its place.
    const auto writeOver = [&place, &grid](const Bytes& other) {
        REQUIRE(other.size() == grid.size());
        REQUIRE_FALSE(SameBytes(other, grid));
        REQUIRE(nexum::platform::WriteFileBytes(place, other));
    };

    SUBCASE("a grid from another source of the same size") {
        // The import of attributes that changed was cut before its index, and the file went back.
        Bytes changed = muimport::tests::PlainVectorAttributes(1);
        changed[2'000] = std::byte{4};
        writeOver(ConvertedMap(attributes, muimport::tests::EncryptedAttributes(changed)).result);
    }
    SUBCASE("a grid of another conversion version") {
        // The import of a newer importer was cut before its index, and the older one runs again.
        parsed->conversionVersion = muimport::convert::kConversionVersion + 1;
        writeOver(nexum::assets::WriteCellField(*parsed).value());
    }
    SUBCASE("a result that is not a grid of the engine") {
        writeOver(Bytes(grid.size(), std::byte{'X'}));
    }

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 5, 6, 7, 8, 9});
    CHECK(SameBytes(FileContent(place), grid));
    CHECK(second.check.entries == first.check.entries);
}

TEST_CASE("[0008-CA-08] an import cut between two grids leaves the previous index whole, and the next one "
          "converts what is missing") {
    const Scene scene = MakeHeightScene("import_attributes_cut");
    static_cast<void>(Imported(scene));
    const Bytes index = IndexBytes(scene);
    AddAttributes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    // A folder in the place of the second grid stops the import there.
    const fs::path obstacle = CachePath(scene, kMapAttributes[1].result);
    fs::create_directories(obstacle);
    CHECK(Refusal(scene) == "the result attributes/world2/terrain2.nxcells is a folder, and the importer "
                            "removes only files");
    CHECK(fs::exists(CachePath(scene, kMapAttributes[0].result)));
    CHECK_FALSE(fs::exists(CachePath(scene, kMapAttributes[2].result)));
    CHECK(SameBytes(IndexBytes(scene), index));

    fs::remove(obstacle);
    const InstallationImport next = Imported(scene);
    CHECK(next.kept == PositionsOfSlice7());
    CHECK(IndexOf(scene).entries == next.check.entries);
    CheckGrids(scene, next.check.entries);
    CheckNotWrittenAgain(scene, before);
}

TEST_CASE(
    "[0010-CA-06] the conversion version 3 gives the warning of today to the attributes that a cache of "
    "version 2 kept, also of a file that did not change, once") {
    const std::string start = "the header gives the map number 1, and the folder gives 7: the original game ";
    const std::string today = start + "never opens this file";
    const Scene scene = MakeScene("import_version_three");
    WriteInstallationFile(scene.data, "World7/EncTerrain1.att",
                          muimport::tests::EncryptedAttributes(muimport::tests::PlainVectorAttributes(1)));
    static_cast<void>(Imported(scene));
    CacheIndex index = IndexOf(scene);
    const auto entryIn = [](CacheIndex& from) -> nexum::assets::CacheEntry& {
        const auto found =
            std::ranges::find(from.entries, "World7/EncTerrain1.att", &nexum::assets::CacheEntry::source);
        REQUIRE(found != from.entries.end());
        return *found;
    };
    REQUIRE(entryIn(index).messages == std::vector<std::string>{today});
    const Bytes grid = FileContent(CachePath(scene, "attributes/world7/terrain1.nxcells"));

    // The cache that the conversion version 2 wrote: the index and the grid with that version, and the text
    // of before.
    index.conversionVersion = 2;
    entryIn(index).messages = {start + "closes on this file"};
    WriteIndex(scene, index);
    auto older = nexum::assets::ParseCellField(grid);
    REQUIRE(older.has_value());
    older->conversionVersion = 2;
    REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, "attributes/world7/terrain1.nxcells"),
                                            nexum::assets::WriteCellField(*older).value()));

    const InstallationImport second = Imported(scene);
    CHECK(second.kept.empty());
    CacheIndex written = IndexOf(scene);
    CHECK(written.conversionVersion == 3);
    CHECK(entryIn(written).messages == std::vector<std::string>{today});
    CHECK(SameBytes(FileContent(CachePath(scene, "attributes/world7/terrain1.nxcells")), grid));

    const InstallationImport third = Imported(scene);
    CHECK(third.kept.size() == third.check.entries.size());
    CHECK(IndexOf(scene) == written);
}

// The ground of one map of the scene of the ground: the file, its grid in the cache, the number of its folder
// and the position of its entry.
struct MapGround {
    std::string_view source;
    std::string_view result;
    std::uint8_t folder;
    std::size_t at;
};

// In the order of the listing, after the four files of the scene: the folder 10 comes before the 2.
constexpr std::array<MapGround, 3> kMapGrounds{{
    {.source = "World1/EncTerrain1.map", .result = "ground/world1.nxtiles", .folder = 1, .at = 4},
    {.source = "World10/EncTerrain10.map", .result = "ground/world10.nxtiles", .folder = 10, .at = 5},
    {.source = "World2/EncTerrain2.map", .result = "ground/world2.nxtiles", .folder = 2, .at = 6},
}};

// Adds the ground of three maps to a scene, the cells of the synthetic file of the knowledge center with the
// number of each map; the one of the map 2 with another version, which gives a warning; and three .map that
// are not opened.
void AddGround(const Scene& scene) {
    using muimport::tests::EncryptedGround;
    for (const MapGround& ground : kMapGrounds) {
        Bytes plain = muimport::tests::PlainGroundOfMap(ground.folder);
        plain[0] = ground.folder == 2 ? std::byte{1} : std::byte{0};
        WriteInstallationFile(scene.data, ground.source, EncryptedGround(plain));
    }
    for (const std::string_view closed :
         {"World1/EncTerrain2.map", "World1/EncTerrainTest1.map", "World1/Terrain.map"}) {
        WriteInstallationFile(scene.data, closed, EncryptedGround(muimport::tests::PlainGroundOfMap(1)));
    }
}

[[nodiscard]] Scene MakeGroundScene(std::string_view name) {
    Scene scene = MakeScene(name);
    AddGround(scene);
    return scene;
}

// The grid of each map in the cache and its entry, as the conversion of its file gives them.
void CheckGroundGrids(const Scene& scene, const std::vector<nexum::assets::CacheEntry>& entries) {
    REQUIRE(entries.size() == 7);
    for (const MapGround& ground : kMapGrounds) {
        CAPTURE(ground.source);
        const Bytes file = FileContent(scene.data / muimport::tests::Utf8Path(ground.source));
        const Bytes grid = FileContent(CachePath(scene, ground.result));
        const auto converted =
            muimport::convert::ConvertGroundFile(file, ground.folder, nexum::core::Sha256Of(file));
        CHECK(SameBytes(grid, converted.result));
        const auto origin = nexum::assets::ParseTileFieldOrigin(grid);
        REQUIRE(origin.has_value());
        CHECK(origin->conversionVersion == muimport::convert::kConversionVersion);
        CHECK(origin->source == nexum::core::Sha256Of(file));

        const nexum::assets::CacheEntry& entry = entries[ground.at];
        CHECK(entry.source == ground.source);
        CHECK(entry.outcome == nexum::assets::CacheOutcome::Converted);
        CHECK(entry.resultKind == nexum::assets::CacheResultKind::TileField);
        CHECK(entry.result == ground.result);
        CHECK(entry.resultSize == grid.size());
        CHECK(entry.counts == muimport::tests::VectorGroundCounts());
        CHECK(entry.messages == converted.messages);
    }
    CHECK(entries[kMapGrounds[0].at].messages.empty());
    CHECK(entries[kMapGrounds[1].at].messages.empty());
    CHECK(entries[kMapGrounds[2].at].messages.size() == 1);
}

TEST_CASE("[0010-CA-12] the import writes the grid of the ground of each map in the cache, with the entry "
          "that the check finds, and opens no other .map") {
    const Scene scene = MakeGroundScene("import_ground");
    const auto before = FolderSnapshot(scene.data);
    const auto listing = ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const InstallationImport imported = Imported(scene);
    CHECK(FolderSnapshot(scene.data) == before);
    CHECK(imported.check.entries == check->entries);
    CHECK(imported.check.notOpened == check->notOpened);
    CHECK(imported.check.notOpened == std::map<std::string, std::uint64_t>{{"map", 3}, {"txt", 1}});
    CHECK(imported.check.cacheSize == check->cacheSize);
    CHECK(IndexOf(scene) ==
          CacheIndex{.conversionVersion = muimport::convert::kConversionVersion, .entries = check->entries});
    CheckGroundGrids(scene, imported.check.entries);

    // The size of the cache is the one of its files, and the ground has only the three grids.
    std::uint64_t size = 0;
    std::size_t grids = 0;
    for (const FolderEntry& entry : FolderSnapshot(scene.cache)) {
        size += entry.size;
        if (GenericPath(entry).ends_with(".nxtiles")) {
            ++grids;
        }
    }
    CHECK(imported.check.cacheSize == size);
    CHECK(grids == kMapGrounds.size());
}

TEST_CASE(
    "[0010-CA-12] a ground that fails has its reason in the index, and every other file is in the cache "
    "as without it") {
    const Scene scene = MakeGroundScene("import_ground_failed");
    static_cast<void>(Imported(scene));
    const Bytes first = FileContent(CachePath(scene, kMapGrounds[0].result));
    const Bytes last = FileContent(CachePath(scene, kMapGrounds[2].result));

    // The ground of the map 10 changes for one that is cut: its grid of before leaves the cache.
    WriteInstallationFile(scene.data, kMapGrounds[1].source, Bytes{std::byte{1}});
    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 6});
    CHECK(second.removed == std::vector<std::string>{std::string(kMapGrounds[1].result)});
    const nexum::assets::CacheEntry& failed = second.check.entries[kMapGrounds[1].at];
    CHECK(failed.outcome == nexum::assets::CacheOutcome::Failed);
    CHECK(failed.resultKind == nexum::assets::CacheResultKind::None);
    CHECK(failed.counts.empty());
    CHECK(failed.messages == std::vector<std::string>{"the file has 1 byte, and a ground file has 196610"});
    CHECK_FALSE(fs::exists(CachePath(scene, kMapGrounds[1].result)));
    CHECK(SameBytes(FileContent(CachePath(scene, kMapGrounds[0].result)), first));
    CHECK(SameBytes(FileContent(CachePath(scene, kMapGrounds[2].result)), last));

    // With the right file back, only it is converted.
    WriteInstallationFile(
        scene.data, kMapGrounds[1].source,
        muimport::tests::EncryptedGround(muimport::tests::PlainGroundOfMap(kMapGrounds[1].folder)));
    const InstallationImport third = Imported(scene);
    CHECK(third.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 6});
    CheckGroundGrids(scene, third.check.entries);
}

TEST_CASE(
    "[0010-CA-12] the import over a cache without the ground converts only the ground, and a second one "
    "keeps every file and writes no result again") {
    const Scene scene = MakeScene("import_ground_again");
    static_cast<void>(Imported(scene));
    AddGround(scene);
    const InstallationImport first = Imported(scene);
    CHECK(first.kept == std::vector<std::size_t>{0, 1, 2, 3});
    CHECK(first.removed.empty());
    CheckGroundGrids(scene, first.check.entries);
    const Bytes index = IndexBytes(scene);
    AgeCache(scene);
    const auto before = FolderSnapshot(scene.cache);

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6});
    CHECK(second.removed.empty());
    CHECK(second.check.entries == first.check.entries);
    CHECK(second.check.cacheSize == first.check.cacheSize);
    CHECK(SameBytes(IndexBytes(scene), index));
    const auto after = FolderSnapshot(scene.cache);
    for (const std::string_view result : {kModelResult, kTextureResult, kMapGrounds[0].result,
                                          kMapGrounds[1].result, kMapGrounds[2].result}) {
        CAPTURE(result);
        CHECK(EntryOf(after, result) == EntryOf(before, result));
    }
}

TEST_CASE("[0010-CA-12] a tile grid of the same size that came from another source or another conversion "
          "version is converted again") {
    // What an import cut in the middle leaves: a grid written again, with the same size, and the previous
    // index, which says the grid came from the ground as it is now.
    const Scene scene = MakeGroundScene("import_ground_over_another");
    const InstallationImport first = Imported(scene);
    const MapGround& ground = kMapGrounds[0];
    const fs::path place = CachePath(scene, ground.result);
    const Bytes grid = FileContent(place);
    auto parsed = nexum::assets::ParseTileField(grid);
    REQUIRE(parsed.has_value());

    // Writes `other`, of the same size as the grid and with other bytes, in its place.
    const auto writeOver = [&place, &grid](const Bytes& other) {
        REQUIRE(other.size() == grid.size());
        REQUIRE_FALSE(SameBytes(other, grid));
        REQUIRE(nexum::platform::WriteFileBytes(place, other));
    };

    SUBCASE("a grid from another source of the same size") {
        // The import of a ground that changed was cut before its index, and the file went back.
        Bytes changed = muimport::tests::PlainGroundOfMap(ground.folder);
        changed[2'000] = std::byte{13};
        const Bytes file = muimport::tests::EncryptedGround(changed);
        writeOver(
            muimport::convert::ConvertGroundFile(file, ground.folder, nexum::core::Sha256Of(file)).result);
    }
    SUBCASE("a grid of another conversion version") {
        // The import of a newer importer was cut before its index, and the older one runs again.
        parsed->conversionVersion = muimport::convert::kConversionVersion + 1;
        writeOver(nexum::assets::WriteTileField(*parsed).value());
    }
    SUBCASE("a result that is not a grid of the engine") {
        writeOver(Bytes(grid.size(), std::byte{'X'}));
    }

    const InstallationImport second = Imported(scene);
    CHECK(second.kept == std::vector<std::size_t>{0, 1, 2, 3, 5, 6});
    CHECK(SameBytes(FileContent(place), grid));
    CHECK(second.check.entries == first.check.entries);
}

TEST_CASE("[0010-CA-12] the import over a cache of version 2 cut between two grids of the ground leaves the "
          "previous index whole, and the next one leaves everything whole") {
    const Scene scene = MakeScene("import_ground_cut");
    static_cast<void>(Imported(scene));
    const Bytes model = FileContent(CachePath(scene, kModelResult));
    const Bytes texture = FileContent(CachePath(scene, kTextureResult));

    // The cache as the conversion version 2 left it, without the ground, which it did not open.
    CacheIndex older = IndexOf(scene);
    older.conversionVersion = 2;
    WriteIndex(scene, older);
    auto olderModel = nexum::assets::ParseModel(model);
    REQUIRE(olderModel.has_value());
    olderModel->conversionVersion = 2;
    REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, kModelResult),
                                            nexum::assets::WriteModel(*olderModel).value()));
    auto olderTexture = nexum::assets::ParseTexture(texture);
    REQUIRE(olderTexture.has_value());
    olderTexture->conversionVersion = 2;
    REQUIRE(nexum::platform::WriteFileBytes(CachePath(scene, kTextureResult),
                                            nexum::assets::WriteTexture(*olderTexture).value()));
    const Bytes index = IndexBytes(scene);
    AddGround(scene);

    // A folder in the place of the second grid stops the import there: the files before it are of the version
    // 3 already, and the index still says 2 and nothing of the ground.
    const fs::path obstacle = CachePath(scene, kMapGrounds[1].result);
    fs::create_directories(obstacle);
    CHECK(Refusal(scene) ==
          "the result ground/world10.nxtiles is a folder, and the importer removes only files");
    CHECK(fs::exists(CachePath(scene, kMapGrounds[0].result)));
    CHECK_FALSE(fs::exists(CachePath(scene, kMapGrounds[2].result)));
    CHECK(SameBytes(FileContent(CachePath(scene, kModelResult)), model));
    CHECK(SameBytes(IndexBytes(scene), index));

    // The next import does everything again, because of the version, and the one after it nothing.
    fs::remove(obstacle);
    const InstallationImport next = Imported(scene);
    CHECK(next.kept.empty());
    CHECK(IndexOf(scene) == CacheIndex{.conversionVersion = 3, .entries = next.check.entries});
    CHECK(SameBytes(FileContent(CachePath(scene, kModelResult)), model));
    CHECK(SameBytes(FileContent(CachePath(scene, kTextureResult)), texture));
    CheckGroundGrids(scene, next.check.entries);
    CHECK(Imported(scene).kept == std::vector<std::size_t>{0, 1, 2, 3, 4, 5, 6});
}

} // namespace
