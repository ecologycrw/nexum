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
// (CA-07).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "InstallationFolder.hpp"
#include "KnowledgeCenterHeights.hpp"
#include "KnowledgeCenterTexture.hpp"
#include "ModelBodyWriter.hpp"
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
         {"readme.txt", "Music/Theme.mp3", "Music/Other.MP3", "Sub/x.Txt", "NoExtension"}) {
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
    CHECK(check.notOpened == std::map<std::string, std::uint64_t>{{"", 1}, {"mp3", 2}, {"txt", 2}});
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

// A checked table, with its counts and its messages.
[[nodiscard]] CacheEntry CheckedTable(const std::string& source, const Bytes& file,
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
        CheckedTable("Gate.bmd", gate, {}, {"the file has 7167 bytes, and the profile Gate has 7168"}),
        CheckedTable("Local/Eng/BuffEffect_Eng.bmd", buffEffect,
                     {{.name = "checksum", .value = muimport::tests::kBuffEffectChecksum},
                      {.name = "records", .value = 158}},
                     {}),
        CheckedTable("Local/FilterName.bmd", filterName,
                     {{.name = "checksum", .value = muimport::tests::kFilterNameChecksum}}, {}),
        Ended("Local/Gate.bmd", otherContent.size(), Sha256Of(otherContent), CacheOutcome::OtherContent, {}),
        CheckedTable("Local/Por/ItemSetOption_Por.bmd", itemSetOption, {{.name = "checksum", .value = 0}},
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
        CheckedTable("World74/CWScript74.cws", cameraPath, {{.name = "records", .value = 10}}, {}),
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

} // namespace
