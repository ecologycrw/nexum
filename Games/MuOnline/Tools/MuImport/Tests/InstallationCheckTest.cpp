// The check of an installation (CA-11 of slice 3), in a synthetic installation of content of the Nexum's own:
// every file that the importer opens gives the entry that the index would keep, the other files are counted
// by extension, the cache would have the models, the textures and the index, and nothing is written. Two
// files that would give the same name in the cache fail, with the other paths, and so does a file above the
// limit and a path that the index cannot keep. A model with very many warnings still fits in the index. Since
// slice 7, the heights of each map right below the data folder are converted too, with the count of their
// bits, and their grids count in the size of the cache; another .OZB is not opened (CA-06). And each data
// table at the path of a profile is checked, with the stored checksum, the records and each difference, and
// adds only its entry to the cache; a .bmd without a profile is a model or another content, so is a .cws
// without one, and the text files and the files that the spec of the tables leaves out are not opened
// (CA-07). Each audio file in any folder is identified by its content, with the code of its kind, the numbers
// of its header and the warning of a content that is not the one of its extension, and adds only its entry to
// the cache; the check gives the hash of each folder with audio files, the one of the plan included (CA-09).
// Since slice 8, the attributes of each map right below the data folder are converted too, with the counts of
// their bytes per cell and of the cells that the client and the server let be walked on, and their grids
// count in the size of the cache; every other .att is not opened (CA-08). Since slice 10, the ground of each
// map right below the data folder is converted too, with the cells of each texture and the ones where they
// mix, and its grid counts in the size of the cache; every other .map is not opened (CA-12).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "AudioFiles.hpp"
#include "InstallationFolder.hpp"
#include "KnowledgeCenterAttributes.hpp"
#include "KnowledgeCenterGround.hpp"
#include "KnowledgeCenterHeights.hpp"
#include "KnowledgeCenterTexture.hpp"
#include "ModelBodyWriter.hpp"
#include "MuImport/App/AudioFolders.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::app::CheckInstallation;
using muimport::app::InstallationCheck;
using muimport::app::InstallationFile;
using muimport::app::InstallationListing;
using muimport::app::kLargestSourceFile;
using muimport::app::ListInstallation;
using muimport::tests::BodyAction;
using muimport::tests::BodyBone;
using muimport::tests::BodyDescription;
using muimport::tests::FolderSnapshot;
using muimport::tests::FreshFolder;
using muimport::tests::KnowledgeCenterTgaTexture;
using muimport::tests::MapCipherModelFile;
using muimport::tests::WriteInstallationFile;
using muimport::tests::WriteModelBody;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::core::Sha256Of;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// A .OZJ with a TGA after its prefix, as eight files of the original game, which refuses them too.
[[nodiscard]] Bytes TgaAfterJpegPrefix() {
    Bytes file(muimport::formats::kJpegTexturePrefixSize, std::byte{0});
    const Bytes tga = KnowledgeCenterTgaTexture();
    file.insert(file.end(), tga.begin(), tga.end());
    return file;
}

[[nodiscard]] InstallationCheck Checked(const std::filesystem::path& folder,
                                        const InstallationListing& listing) {
    auto check = CheckInstallation(folder, listing);
    REQUIRE_MESSAGE(check.has_value(), (check ? std::string{} : check.error().message));
    return std::move(*check);
}

[[nodiscard]] CacheEntry Ended(const std::string& source, std::uint64_t size,
                               const nexum::core::Sha256Digest& hash, CacheOutcome outcome,
                               std::vector<std::string> messages) {
    return CacheEntry{.source = source,
                      .sourceSize = size,
                      .sourceHash = hash,
                      .outcome = outcome,
                      .resultKind = CacheResultKind::None,
                      .result = {},
                      .resultSize = 0,
                      .counts = {},
                      .messages = std::move(messages)};
}

TEST_CASE(
    "[0003-CA-11] the check of an installation gives what the index would keep and the size of the cache, "
    "and writes nothing") {
    const std::filesystem::path root = FreshFolder("check");
    const std::filesystem::path data = root / "Data";
    const Bytes model = muimport::tests::MapCipherModelFile(muimport::tests::SyntheticModelBody());
    const Bytes table = Make({'T', 'A', 'B', 'L', 'E'});
    const Bytes texture = KnowledgeCenterTgaTexture();
    const Bytes refused = TgaAfterJpegPrefix();
    const Bytes old = Make({'B', 'M', 'D', 0x0E});
    WriteInstallationFile(data, "Monster/Synthetic.bmd", model);
    WriteInstallationFile(data, "Monster/Table.BMD", table);
    WriteInstallationFile(data, "Interface/Two.OZT", texture);
    WriteInstallationFile(data, "Interface/Tga.OZJ", refused);
    WriteInstallationFile(data, "Old.bmd", old);
    for (const char* const other :
         {"readme.txt", "Music/Theme.wma", "Music/Other.WMA", "Sub/x.Txt", "NoExtension"}) {
        WriteInstallationFile(data, other, Make({1, 2, 3}));
    }

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::vector<CacheEntry> expected{
        Ended("Interface/Tga.OZJ", refused.size(), Sha256Of(refused), CacheOutcome::Refused,
              {"the bytes after the prefix are not a JPEG: they start with 00 00, and a JPEG starts with FF "
               "D8"}),
        CacheEntry{.source = "Interface/Two.OZT",
                   .sourceSize = texture.size(),
                   .sourceHash = Sha256Of(texture),
                   .outcome = CacheOutcome::Converted,
                   .resultKind = CacheResultKind::Texture,
                   .result = "textures/interface/two.tga.ktx2",
                   .resultSize = 332,
                   .counts = {},
                   .messages = {}},
        CacheEntry{.source = "Monster/Synthetic.bmd",
                   .sourceSize = model.size(),
                   .sourceHash = Sha256Of(model),
                   .outcome = CacheOutcome::Converted,
                   .resultKind = CacheResultKind::Model,
                   .result = "models/monster/synthetic.nxmodel",
                   .resultSize = 414,
                   .counts = {{"empty bones", 1},
                              {"meshes", 1},
                              {"meshes marked R, or named mu_rgb_lights.jpg", 1},
                              {"models of version 0x0C", 1},
                              {"triangles, the discarded ones included", 1}},
                   .messages = {}},
        Ended("Monster/Table.BMD", table.size(), Sha256Of(table), CacheOutcome::OtherContent, {}),
        Ended("Old.bmd", old.size(), Sha256Of(old), CacheOutcome::Failed,
              {"the model has the version 0x0E, which exists in the original game "
               "but the Nexum does not read yet (ADR 0045)"}),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"", 1}, {"txt", 2}, {"wma", 2}});
    CHECK(check.notFollowed.empty());

    // The index of these five entries has 823 bytes, a calculation made apart, as the format of the index
    // says: 20 of the header and, for each entry, 58 bytes, its two paths and each message with its 2 bytes
    // of size (658 bytes); and the 5 counts of the model, each with 1 byte of size, its name and 8 bytes of
    // value: 20 + 15 + 52 + 31 + 47 = 165 bytes.
    const auto index = nexum::assets::WriteCacheIndex(
        nexum::assets::CacheIndex{.conversionVersion = 1, .entries = expected});
    REQUIRE(index.has_value());
    CHECK(index->size() == 823);
    CHECK(check.cacheSize == 414 + 332 + 823);
}

TEST_CASE(
    "[0003-CA-11] two files that would give the same name in the cache both fail, with the other paths, "
    "and are not read") {
    // The files do not exist: they are refused before they are read, and keep the size 0. Most systems of
    // Windows and macOS do not keep two names that differ only in their letters in one folder, so the listing
    // is written here.
    const std::filesystem::path data = FreshFolder("same_names");
    const InstallationListing listing{.files = {{.path = "Monster/A.bmd"},
                                                {.path = "Monster/A.bmd.txt"},
                                                {.path = "X.OZJ"},
                                                {.path = "monster/a.BMD"},
                                                {.path = "x.OZJ"},
                                                {.path = "x.ozj"}},
                                      .notFollowed = {"Link"}};
    const InstallationCheck check = Checked(data, listing);
    const nexum::core::Sha256Digest none{};
    CHECK(check.entries ==
          std::vector<CacheEntry>{
              Ended("Monster/A.bmd", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, models/monster/a.nxmodel, as monster/a.BMD"}),
              Ended("X.OZJ", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, textures/x.jpg.ktx2, as x.OZJ and x.ozj"}),
              Ended("monster/a.BMD", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, models/monster/a.nxmodel, as Monster/A.bmd"}),
              Ended("x.OZJ", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, textures/x.jpg.ktx2, as X.OZJ and x.ozj"}),
              Ended("x.ozj", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, textures/x.jpg.ktx2, as X.OZJ and x.OZJ"}),
          });
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"txt", 1}});
    CHECK(check.notFollowed == std::vector<std::string>{"Link"});
}

TEST_CASE("[0003-CA-11] a file above 128 MiB fails before it is read") {
    const std::filesystem::path data = FreshFolder("large");
    WriteInstallationFile(data, "Big.bmd", Bytes{});
    // The system gives the size without writing the bytes.
    std::filesystem::resize_file(data / "Big.bmd", kLargestSourceFile + 1);

    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(check.entries ==
          std::vector<CacheEntry>{Ended("Big.bmd", 0, nexum::core::Sha256Digest{}, CacheOutcome::Failed,
                                        {"the file has 134217729 bytes, more than the limit of "
                                         "134217728"})});
    std::error_code ignored;
    std::filesystem::remove(data / "Big.bmd", ignored);
}

TEST_CASE(
    "[0003-CA-11] a file that cannot be read fails with the reason of the system, which the index keeps") {
    // The reason of the system comes in its language and its code page, which on Windows may not be UTF-8.
    const std::filesystem::path data = FreshFolder("unreadable");
    const InstallationListing listing{.files = {{.path = "Gone.bmd"}}, .notFollowed = {}};
    const InstallationCheck check = Checked(data, listing);
    REQUIRE(check.entries.size() == 1);
    const CacheEntry& entry = check.entries[0];
    CHECK(entry.outcome == CacheOutcome::Failed);
    CHECK(entry.sourceSize == 0);
    REQUIRE(entry.messages.size() == 1);
    const std::string& reason = entry.messages[0];
    CHECK(reason.starts_with("could not open the file: "));
    CHECK(reason.size() > std::string_view("could not open the file: ").size());
    // Printable ASCII only: each other byte of the system is written as %XX.
    CHECK(std::ranges::all_of(reason, [](char letter) { return letter >= ' ' && letter <= '~'; }));
}

TEST_CASE(
    "[0003-CA-11] a model with 98301 key numbers above the limit is converted, and its entry fits in the "
    "index") {
    // The case of the review of slice 3: one bone and one action of 32767 keys, all with their positions
    // above 1000000. Each such number gave a warning, more than the 65535 messages of an entry of the index,
    // and the whole check failed. Now the reading lists 100 of them and counts the others.
    constexpr std::size_t kKeys = 32'767;
    BodyDescription description;
    description.actions = {BodyAction{static_cast<std::int16_t>(kKeys), 0}};
    std::vector<float> keys(3 * kKeys, 2'000'000.0F);
    keys.resize(6 * kKeys, 0.0F);
    description.bones = {BodyBone{.empty = false, .name = "a", .parent = -1, .keys = std::move(keys)}};
    const std::filesystem::path data = FreshFolder("many_key_warnings");
    WriteInstallationFile(data, "Many.bmd", MapCipherModelFile(WriteModelBody(description)));

    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    REQUIRE(check.entries.size() == 1);
    const CacheEntry& entry = check.entries[0];
    CHECK(entry.outcome == CacheOutcome::Converted);
    CHECK(entry.messages.size() == 101);
    CHECK(std::ranges::count(entry.messages,
                             "the keys have 98201 more components that are not finite or above 1000000 or "
                             "below -1000000, treated in the same way and not listed one by one") == 1);
}

TEST_CASE("[0003-CA-11] a file whose path the index cannot keep fails, and stays out of the index") {
    const std::filesystem::path data = FreshFolder("path_out_of_index");
    const InstallationListing listing{.files = {{.path = "bad:name.bmd"}}, .notFollowed = {}};
    const InstallationCheck check = Checked(data, listing);
    CHECK(check.entries ==
          std::vector<CacheEntry>{Ended("bad:name.bmd", 0, nexum::core::Sha256Digest{}, CacheOutcome::Failed,
                                        {"the path of the file has the character : at its byte 3"})});
    // The index without entries: its header of 20 bytes.
    CHECK(check.cacheSize == 20);
}

// The warning of the two synthetic height files of the knowledge center, whose bytes 4 and 5 are not "BM".
constexpr std::string_view kNotBmpWarning = "the header is not the one of a BMP: the bytes 4 and 5 are not "
                                            "\"BM\", and the folder alone decides how the file is read";
// The bytes of a grid of 256 × 256 in the cache: the header of 52 bytes and 4 for each height.
constexpr std::uint64_t kGridFileSize = 262'196;

[[nodiscard]] CacheEntry ConvertedHeights(const std::string& source, const Bytes& file,
                                          const std::string& result, std::uint64_t bits) {
    return CacheEntry{.source = source,
                      .sourceSize = file.size(),
                      .sourceHash = Sha256Of(file),
                      .outcome = CacheOutcome::Converted,
                      .resultKind = CacheResultKind::HeightField,
                      .result = result,
                      .resultSize = kGridFileSize,
                      .counts = {{"bits", bits}},
                      .messages = {std::string(kNotBmpWarning)}};
}

TEST_CASE("[0007-CA-06] the check converts the heights of each map right below the data folder, adds their "
          "grids to the size of the cache, and writes nothing") {
    const std::filesystem::path root = FreshFolder("check_heights");
    const std::filesystem::path data = root / "Data";
    const Bytes eightBits = muimport::tests::EightBitVectorFile();
    const Bytes twentyFourBits = muimport::tests::TwentyFourBitVectorFile();
    Bytes cut = eightBits;
    cut.pop_back();
    WriteInstallationFile(data, "World1/TerrainHeight.OZB", eightBits);
    WriteInstallationFile(data, "World2/TerrainHeight.OZB", cut);
    WriteInstallationFile(data, "World43/TerrainHeight.OZB", twentyFourBits);
    WriteInstallationFile(data, "World56/TerrainHeight.OZB", eightBits);
    // The reading of these would fail: they are not opened, and count by their extension.
    for (const char* const other : {"TerrainHeight.OZB", "World1/Other.OZB", "Maps/World3/TerrainHeight.OZB",
                                    "World043/TerrainHeight.OZB"}) {
        WriteInstallationFile(data, other, Make({1, 2, 3}));
    }

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::vector<CacheEntry> expected{
        ConvertedHeights("World1/TerrainHeight.OZB", eightBits, "heights/world1/terrainheight.nxheight", 8),
        Ended("World2/TerrainHeight.OZB", cut.size(), Sha256Of(cut), CacheOutcome::Failed,
              {"the file has 66619 bytes, and a height file of 8 bits needs at least 66620: 1084 before the "
               "heights and 1 for each of the 65536 cells"}),
        ConvertedHeights("World43/TerrainHeight.OZB", twentyFourBits,
                         "heights/world43/terrainheight.nxheight", 24),
        ConvertedHeights("World56/TerrainHeight.OZB", eightBits, "heights/world56/terrainheight.nxheight", 8),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"ozb", 4}});

    // The index of these four entries has 994 bytes, a calculation made apart, as the format of the index
    // says: 20 of the header and, for each entry, 58 bytes, its two paths, each message with its 2 bytes of
    // size and each count with 1 byte of size, its name and 8 bytes of value: 251, 217, 253 and 253 bytes.
    const auto index = nexum::assets::WriteCacheIndex(nexum::assets::CacheIndex{
        .conversionVersion = muimport::convert::kConversionVersion, .entries = expected});
    REQUIRE(index.has_value());
    CHECK(index->size() == 994);
    CHECK(check.cacheSize == (3 * kGridFileSize) + 994);
}

// The bytes of a cell grid of 256 × 256 in the cache: the header of 52 bytes and 1 for each cell.
constexpr std::uint64_t kCellGridFileSize = 65'588;

// The entry of a file with the attributes of the synthetic file of the knowledge center, whose two rules of
// walking give the same count.
[[nodiscard]] CacheEntry ConvertedAttributes(const std::string& source, const Bytes& file,
                                             const std::string& result, std::uint64_t bytesPerCell,
                                             std::vector<std::string> messages) {
    return CacheEntry{.source = source,
                      .sourceSize = file.size(),
                      .sourceHash = Sha256Of(file),
                      .outcome = CacheOutcome::Converted,
                      .resultKind = CacheResultKind::CellField,
                      .result = result,
                      .resultSize = kCellGridFileSize,
                      .counts = {{"bytes per cell", bytesPerCell},
                                 {"client walks", muimport::tests::kVectorWalks},
                                 {"server walks", muimport::tests::kVectorWalks}},
                      .messages = std::move(messages)};
}

TEST_CASE("[0008-CA-08] the check converts the attributes of each map right below the data folder, adds "
          "their grids to the size of the cache, opens no other .att, and writes nothing") {
    using muimport::tests::EncryptedAttributes;
    using muimport::tests::PlainVectorAttributes;
    const std::filesystem::path root = FreshFolder("check_attributes");
    const std::filesystem::path data = root / "Data";
    const Bytes oneByte = EncryptedAttributes(PlainVectorAttributes(1));
    const Bytes twoBytes = EncryptedAttributes(PlainVectorAttributes(2));
    Bytes cut = oneByte;
    cut.pop_back();
    Bytes plainOfFolder31 = PlainVectorAttributes(2);
    plainOfFolder31[1] = std::byte{31};
    const Bytes ofFolder31 = EncryptedAttributes(plainOfFolder31);
    WriteInstallationFile(data, "World1/EncTerrain1.att", oneByte);
    // The file of the map 1 in the folder of another map, which has its own control cell.
    WriteInstallationFile(data, "World2/EncTerrain2.att", twoBytes);
    WriteInstallationFile(data, "World3/EncTerrain3.att", cut);
    WriteInstallationFile(data, "World31/EncTerrain311.att", ofFolder31);
    // The reading of these would fail: they are not opened, and count by their extension. The last two have a
    // number that does not fit in 32 bits, in the folder and in the file.
    for (const char* const other :
         {"EncTerrain1.att", "World1/EncTerrain1_SERVER.att", "World1/Terrain.att",
          "Maps/World1/EncTerrain1.att", "World01/EncTerrain1.att", "World1/EncTerrain01.att",
          "World4294967297/EncTerrain1.att", "World1/EncTerrain4294967297.att"}) {
        WriteInstallationFile(data, other, Make({1, 2, 3}));
    }

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::vector<CacheEntry> expected{
        ConvertedAttributes("World1/EncTerrain1.att", oneByte, "attributes/world1/terrain1.nxcells", 1, {}),
        ConvertedAttributes("World2/EncTerrain2.att", twoBytes, "attributes/world2/terrain2.nxcells", 2,
                            {"the header gives the map number 1, and the folder gives 2: the original game "
                             "closes on this file",
                             "the control cell (227, 120) has the value 0, and the folder 2 asks for 4: the "
                             "original game closes on this file"}),
        Ended("World3/EncTerrain3.att", cut.size(), Sha256Of(cut), CacheOutcome::Failed,
              {"the file has 65539 bytes, and an attribute file has 65540, with 1 for each cell, or 131076, "
               "with 2"}),
        ConvertedAttributes("World31/EncTerrain311.att", ofFolder31, "attributes/world31/terrain311.nxcells",
                            2, {}),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"att", 8}});

    // The index of these four entries has 954 bytes, a calculation made apart, as the format of the index
    // says: 20 of the header and, for each entry, 58 bytes, its two paths, each message with its 2 bytes of
    // size and each count with 1 byte of size, its name and 8 bytes of value: 179, 390, 180 and 185 bytes.
    const auto index = nexum::assets::WriteCacheIndex(nexum::assets::CacheIndex{
        .conversionVersion = muimport::convert::kConversionVersion, .entries = expected});
    REQUIRE(index.has_value());
    CHECK(index->size() == 954);
    CHECK(check.cacheSize == (3 * kCellGridFileSize) + 954);
}

TEST_CASE("[0008-CA-08] two attribute files that would give the same name in the cache both fail, and are "
          "not read") {
    // As for the models, the listing is written here: the files do not exist.
    const std::filesystem::path data = FreshFolder("same_attributes");
    const InstallationListing listing{
        .files = {{.path = "World1/EncTerrain1.att"}, {.path = "world1/encterrain1.ATT"}}, .notFollowed = {}};
    const nexum::core::Sha256Digest none{};
    CHECK(Checked(data, listing).entries ==
          std::vector<CacheEntry>{
              Ended("World1/EncTerrain1.att", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, attributes/world1/terrain1.nxcells, as "
                     "world1/encterrain1.ATT"}),
              Ended("world1/encterrain1.ATT", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, attributes/world1/terrain1.nxcells, as "
                     "World1/EncTerrain1.att"}),
          });
}

// The bytes of a tile grid of 256 × 256 in the cache: the header of 52 bytes and 3 for each cell.
constexpr std::uint64_t kTileGridFileSize = 196'660;

// The entry of a ground file with the cells of the synthetic file of the knowledge center.
[[nodiscard]] CacheEntry ConvertedGround(const std::string& source, const Bytes& file,
                                         const std::string& result, std::vector<std::string> messages) {
    return CacheEntry{.source = source,
                      .sourceSize = file.size(),
                      .sourceHash = Sha256Of(file),
                      .outcome = CacheOutcome::Converted,
                      .resultKind = CacheResultKind::TileField,
                      .result = result,
                      .resultSize = kTileGridFileSize,
                      .counts = muimport::tests::VectorGroundCounts(),
                      .messages = std::move(messages)};
}

TEST_CASE("[0010-CA-12] the check converts the ground of each map right below the data folder, adds its "
          "grid to the size of the cache, opens no other .map, and writes nothing") {
    using muimport::tests::EncryptedGround;
    using muimport::tests::PlainGroundOfMap;
    const std::filesystem::path root = FreshFolder("check_ground");
    const std::filesystem::path data = root / "Data";
    const Bytes first = EncryptedGround(PlainGroundOfMap(1));
    Bytes otherVersion = PlainGroundOfMap(2);
    otherVersion[0] = std::byte{1};
    const Bytes second = EncryptedGround(otherVersion);
    Bytes cut = EncryptedGround(PlainGroundOfMap(3));
    cut.pop_back();
    WriteInstallationFile(data, "World1/EncTerrain1.map", first);
    WriteInstallationFile(data, "World2/EncTerrain2.map", second);
    WriteInstallationFile(data, "World3/EncTerrain3.map", cut);
    // The file of the map 1 in the folder of another map, on which the original game closes.
    WriteInstallationFile(data, "World4/EncTerrain4.map", first);
    // The reading of these would fail or convert the map a second time: they are not opened, and count by
    // their extension.
    for (const char* const other :
         {"EncTerrain1.map", "World1/EncTerrain2.map", "World1/EncTerrainTest1.map", "World1/Terrain.map",
          "Maps/World1/EncTerrain1.map", "World01/EncTerrain01.map", "World40/EncTerrain401.map",
          "World4294967297/EncTerrain4294967297.map"}) {
        WriteInstallationFile(data, other, first);
    }

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::vector<CacheEntry> expected{
        ConvertedGround("World1/EncTerrain1.map", first, "ground/world1.nxtiles", {}),
        ConvertedGround("World2/EncTerrain2.map", second, "ground/world2.nxtiles",
                        {"byte 0 of the header, the version, is 1, and a ground file has 0: the original "
                         "game ignores it"}),
        Ended("World3/EncTerrain3.map", cut.size(), Sha256Of(cut), CacheOutcome::Failed,
              {"the file has 196609 bytes, and a ground file has 196610"}),
        Ended("World4/EncTerrain4.map", first.size(), Sha256Of(first), CacheOutcome::Failed,
              {"the header gives the map number 1, and the folder gives 4: the original game closes on this "
               "file"}),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"map", 8}});

    // The index of these four entries has 2181 bytes, a calculation made apart, as the format of the index
    // says: 20 of the header and, for each entry, 58 bytes, its two paths, each message with its 2 bytes of
    // size and each count with 1 byte of size, its name and 8 bytes of value: 875, 971, 137 and 178 bytes.
    const auto index = nexum::assets::WriteCacheIndex(nexum::assets::CacheIndex{
        .conversionVersion = muimport::convert::kConversionVersion, .entries = expected});
    REQUIRE(index.has_value());
    CHECK(index->size() == 2'181);
    CHECK(check.cacheSize == (2 * kTileGridFileSize) + 2'181);
}

TEST_CASE("[0010-CA-12] two ground files that would give the same name in the cache both fail, and are not "
          "read") {
    // As for the attributes, the listing is written here: the files do not exist.
    const std::filesystem::path data = FreshFolder("same_ground");
    const InstallationListing listing{
        .files = {{.path = "World1/EncTerrain1.map"}, {.path = "world1/encterrain1.MAP"}}, .notFollowed = {}};
    const nexum::core::Sha256Digest none{};
    CHECK(Checked(data, listing).entries ==
          std::vector<CacheEntry>{
              Ended("World1/EncTerrain1.map", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, ground/world1.nxtiles, as world1/encterrain1.MAP"}),
              Ended("world1/encterrain1.MAP", 0, none, CacheOutcome::Failed,
                    {"gives the same name in the cache, ground/world1.nxtiles, as World1/EncTerrain1.map"}),
          });
}

// A checked file, a table or an audio file, with its counts and its messages.
[[nodiscard]] CacheEntry CheckedFile(const std::string& source, const Bytes& file,
                                     std::vector<nexum::assets::CacheCount> counts,
                                     std::vector<std::string> messages) {
    return CacheEntry{.source = source,
                      .sourceSize = file.size(),
                      .sourceHash = Sha256Of(file),
                      .outcome = CacheOutcome::Checked,
                      .resultKind = CacheResultKind::None,
                      .result = {},
                      .resultSize = 0,
                      .counts = std::move(counts),
                      .messages = std::move(messages)};
}

TEST_CASE("[0007-CA-07] the check keeps each table at the path of a profile as checked, with its counts and "
          "its differences, and the other files the way of today") {
    const std::filesystem::path root = FreshFolder("check_tables");
    const std::filesystem::path data = root / "Data";
    const Bytes gate = muimport::tests::GateFile(7'167);
    const Bytes buffEffect = muimport::tests::BuffEffectFile();
    const Bytes filterName = muimport::tests::FilterNameFile();
    const Bytes otherContent = muimport::tests::GateFile(7'168);
    const Bytes itemSetOption = muimport::tests::ItemSetOptionFile(0);
    const Bytes model = MapCipherModelFile(muimport::tests::SyntheticModelBody());
    const Bytes cameraPath = muimport::tests::CameraPathFile();
    WriteInstallationFile(data, "Gate.bmd", gate);
    WriteInstallationFile(data, "Local/Eng/BuffEffect_Eng.bmd", buffEffect);
    // A copy that was cut leaves a file with no byte.
    WriteInstallationFile(data, "Local/Eng/QuestWords_Eng.bmd", Bytes{});
    WriteInstallationFile(data, "Local/FilterName.bmd", filterName);
    // The Gate has a profile only right below the data folder.
    WriteInstallationFile(data, "Local/Gate.bmd", otherContent);
    WriteInstallationFile(data, "Local/Por/ItemSetOption_Por.bmd", itemSetOption);
    WriteInstallationFile(data, "Monster/Synthetic.bmd", model);
    WriteInstallationFile(data, "World74/CWScript74.cws", cameraPath);
    WriteInstallationFile(data, "World78/CWScript78.cws", cameraPath);
    // Text files, which stay closed (decision 2 of slice 7), and the files that the spec of the tables leaves
    // out.
    for (const char* const closed :
         {"Local/Eng/NpcName_Eng.txt", "InGameShopScript/Script.txt", "InGameShopBanner/Banner.txt",
          "Gameguard.csr", "Enc1.dat", "Dec2.dat"}) {
        WriteInstallationFile(data, closed, Make({1, 2, 3}));
    }

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::vector<CacheEntry> expected{
        CheckedFile("Gate.bmd", gate, {}, {"the file has 7167 bytes, and the profile Gate has 7168"}),
        CheckedFile("Local/Eng/BuffEffect_Eng.bmd", buffEffect,
                    {{.name = "checksum", .value = muimport::tests::kBuffEffectChecksum},
                     {.name = "records", .value = 158}},
                    {}),
        CheckedFile("Local/Eng/QuestWords_Eng.bmd", Bytes{}, {{.name = "records", .value = 0}},
                    {"the file has 0 bytes, and the profile QuestWords has at least 1 text"}),
        CheckedFile("Local/FilterName.bmd", filterName,
                    {{.name = "checksum", .value = muimport::tests::kFilterNameChecksum}}, {}),
        Ended("Local/Gate.bmd", otherContent.size(), Sha256Of(otherContent), CacheOutcome::OtherContent, {}),
        CheckedFile("Local/Por/ItemSetOption_Por.bmd", itemSetOption, {{.name = "checksum", .value = 0}},
                    {"the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the "
                     "key 0xA2F1 is 0x659DDA96"}),
        CacheEntry{.source = "Monster/Synthetic.bmd",
                   .sourceSize = model.size(),
                   .sourceHash = Sha256Of(model),
                   .outcome = CacheOutcome::Converted,
                   .resultKind = CacheResultKind::Model,
                   .result = "models/monster/synthetic.nxmodel",
                   .resultSize = 414,
                   .counts = {{"empty bones", 1},
                              {"meshes", 1},
                              {"meshes marked R, or named mu_rgb_lights.jpg", 1},
                              {"models of version 0x0C", 1},
                              {"triangles, the discarded ones included", 1}},
                   .messages = {}},
        CheckedFile("World74/CWScript74.cws", cameraPath, {{.name = "records", .value = 10}}, {}),
        Ended("World78/CWScript78.cws", cameraPath.size(), Sha256Of(cameraPath), CacheOutcome::OtherContent,
              {}),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"csr", 1}, {"dat", 2}, {"txt", 3}});

    // The tables add only their entries to the cache, which the index keeps as they are.
    const auto index = nexum::assets::WriteCacheIndex(nexum::assets::CacheIndex{
        .conversionVersion = muimport::convert::kConversionVersion, .entries = expected});
    REQUIRE(index.has_value());
    const auto read = nexum::assets::ParseCacheIndex(*index);
    REQUIRE(read.has_value());
    CHECK(read->entries == expected);
    CHECK(check.cacheSize == 414 + index->size());
}

TEST_CASE(
    "[0007-CA-09] the check keeps each audio file in any folder as checked, with the code of its kind, the "
    "numbers of its header and its warnings, and gives the hash of each folder with audio files") {
    using muimport::tests::audio::Data;
    using muimport::tests::audio::OggVorbis;
    using muimport::tests::audio::Pcm;
    using muimport::tests::audio::Text;
    using muimport::tests::audio::Wav;
    const std::filesystem::path root = FreshFolder("check_audio");
    const std::filesystem::path data = root / "Data";
    const Bytes step = Wav({Pcm(1, 22'050, 8), Data(10)});
    const Bytes theme = muimport::tests::audio::TwoFrames(muimport::tests::audio::kMpeg1Layer3,
                                                          muimport::tests::audio::kMpeg1Layer3FrameSize);
    const Bytes vorbis = OggVorbis(2, 44'100);
    const Bytes wrong = Wav({Pcm(2, 44'100, 16), Data(8)});
    // The folder of the plan: the bytes "a" and "b", whose kind is not known.
    const Bytes a = Text("a");
    const Bytes b = Text("b");
    const Bytes top = OggVorbis(1, 22'050);
    WriteInstallationFile(data, "Effect/Deep/Step.wav", step);
    WriteInstallationFile(data, "Music/Theme.mp3", theme);
    WriteInstallationFile(data, "Music/Vorbis.OGG", vorbis);
    WriteInstallationFile(data, "Music/Wrong.ogg", wrong);
    WriteInstallationFile(data, "Sound/B.WAV", b);
    WriteInstallationFile(data, "Sound/a.wav", a);
    WriteInstallationFile(data, "Top.ogg", top);
    // Another format of audio, which the importer does not open.
    WriteInstallationFile(data, "Music/Theme.wma", Make({1, 2, 3}));

    const auto before = FolderSnapshot(root);
    const auto listing = ListInstallation(data);
    REQUIRE(listing.has_value());
    const InstallationCheck check = Checked(data, *listing);
    CHECK(FolderSnapshot(root) == before);

    const std::string notKnown =
        "the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a WAV) nor with \"OggS\" "
        "(an Ogg), and no frame of MPEG audio with a second header where it ends starts in its first 65536 "
        "bytes "
        "(an MP3)";
    const std::vector<CacheEntry> expected{
        CheckedFile("Effect/Deep/Step.wav", step,
                    {{.name = "audio kind", .value = 1},
                     {.name = "bits per sample", .value = 8},
                     {.name = "channels", .value = 1},
                     {.name = "format of the WAV", .value = 1},
                     {.name = "samples per second", .value = 22'050}},
                    {}),
        CheckedFile("Music/Theme.mp3", theme,
                    {{.name = "audio kind", .value = 4},
                     {.name = "channels", .value = 2},
                     {.name = "layer of the MPEG audio", .value = 3},
                     {.name = "samples per second", .value = 44'100},
                     {.name = "version of the MPEG audio", .value = 1}},
                    {}),
        CheckedFile("Music/Vorbis.OGG", vorbis,
                    {{.name = "audio kind", .value = 5},
                     {.name = "channels", .value = 2},
                     {.name = "samples per second", .value = 44'100}},
                    {}),
        CheckedFile("Music/Wrong.ogg", wrong,
                    {{.name = "audio kind", .value = 1},
                     {.name = "bits per sample", .value = 16},
                     {.name = "channels", .value = 2},
                     {.name = "format of the WAV", .value = 1},
                     {.name = "samples per second", .value = 44'100}},
                    {"the content is a WAV, and not an Ogg, as its extension .ogg says"}),
        CheckedFile("Sound/B.WAV", b, {{.name = "audio kind", .value = 7}}, {notKnown}),
        CheckedFile("Sound/a.wav", a, {{.name = "audio kind", .value = 7}}, {notKnown}),
        CheckedFile("Top.ogg", top,
                    {{.name = "audio kind", .value = 5},
                     {.name = "channels", .value = 1},
                     {.name = "samples per second", .value = 22'050}},
                    {}),
    };
    CHECK(check.entries == expected);
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"wma", 1}});
    CHECK(check.tables.empty());

    // The hash of each folder right below the data folder that has audio files, in the order of the bytes of
    // their names: the lines of the rule, written here, and the one of the plan for Sound. Top.ogg is in
    // none.
    const auto line = [](std::string_view path, const Bytes& file) {
        return "data/" + std::string(path) + "\t" + nexum::core::ToString(Sha256Of(file)) + "\n";
    };
    const auto hashOf = [](const std::string& text) {
        return Sha256Of(std::as_bytes(std::span(text.data(), text.size())));
    };
    const std::string music =
        line("music/theme.mp3", theme) + line("music/vorbis.ogg", vorbis) + line("music/wrong.ogg", wrong);
    REQUIRE(check.audioFolders.size() == 3);
    CHECK(check.audioFolders[0] ==
          muimport::app::AudioFolder{.name = "Effect", .hash = hashOf(line("effect/deep/step.wav", step))});
    CHECK(check.audioFolders[1] == muimport::app::AudioFolder{.name = "Music", .hash = hashOf(music)});
    CHECK(check.audioFolders[2].name == "Sound");
    REQUIRE(check.audioFolders[2].hash.has_value());
    CHECK(nexum::core::ToString(*check.audioFolders[2].hash) ==
          "b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be");

    // The audio files add only their entries to the cache, which the index keeps as they are.
    const auto index = nexum::assets::WriteCacheIndex(nexum::assets::CacheIndex{
        .conversionVersion = muimport::convert::kConversionVersion, .entries = expected});
    REQUIRE(index.has_value());
    const auto read = nexum::assets::ParseCacheIndex(*index);
    REQUIRE(read.has_value());
    CHECK(read->entries == expected);
    CHECK(check.cacheSize == index->size());
}

} // namespace
