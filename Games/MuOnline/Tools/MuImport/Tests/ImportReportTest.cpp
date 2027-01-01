// The report of the commands (CA-12 of slice 3), text by text: the summary of the check and of the import,
// and the whole report of the import, with each outcome by extension, the files kept, the counts of the
// models, each refusal, failure and warning with its file, those of the kept files included, the files not
// opened, the entries not followed and the results removed; the part of the heights of the maps (CA-06 of
// slice 7), by mode, with the kept and the failed ones, their bits per cell and their warnings; the part of
// the data tables (CA-08 of slice 7), with each table by profile and language, the numbers of its check and
// its differences, the profiles and languages without a file and the files without a profile; and the part of
// the audio files (CA-09 of slice 7), by kind, by channels and by sample rate, with their warnings and the
// hash of each folder; an installation with something in every part of slice 7, whose report and summaries
// are fixed whole (CA-01 of slice 8); and the part of the attributes of the maps (CA-09 of slice 8), by bytes
// per cell, with the kept and the failed ones, a line for each map, with the cells that the client and the
// server let be walked on, and their warnings; and the part of the ground of the maps (CA-12 of slice 10),
// with the kept and the failed ones, the cells of each texture in the two layers of each map, the ones where
// they mix, and their warnings.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "MissingTables.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Report/ImportReport.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using muimport::app::InstallationCheck;
using muimport::app::InstallationImport;
using muimport::formats::TableQuantity;
using nexum::assets::CacheCount;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;

[[nodiscard]] CacheEntry Entry(std::string source, CacheOutcome outcome, std::vector<CacheCount> counts,
                               std::vector<std::string> messages) {
    CacheEntry entry;
    entry.source = std::move(source);
    entry.outcome = outcome;
    entry.counts = std::move(counts);
    entry.messages = std::move(messages);
    return entry;
}

[[nodiscard]] CacheEntry Converted(std::string source, CacheResultKind kind, std::string result,
                                   std::vector<CacheCount> counts, std::vector<std::string> messages) {
    CacheEntry entry =
        Entry(std::move(source), CacheOutcome::Converted, std::move(counts), std::move(messages));
    entry.resultKind = kind;
    entry.result = std::move(result);
    entry.resultSize = 1;
    return entry;
}

// An installation with a file of each outcome, in the order of the listing: a texture refused as the original
// game refuses it, kept from the previous import; a texture; a model that failed, with a warning before its
// reason; a model with a warning; another content; a model kept from the previous import, with a warning and
// a count that this Nexum does not give; and a sound that was checked.
[[nodiscard]] InstallationCheck CheckOfEveryOutcome() {
    InstallationCheck check;
    check.entries = {
        Entry("Interface/Tga.OZJ", CacheOutcome::Refused, {}, {"the bytes after the prefix are not a JPEG"}),
        Converted("Interface/Two.OZT", CacheResultKind::Texture, "textures/interface/two.tga.ktx2", {}, {}),
        Entry("Monster/Broken.bmd", CacheOutcome::Failed, {},
              {"a warning of the opening", "the body is cut"}),
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{"empty bones", 1},
                   {"meshes", 1},
                   {"meshes marked R, or named mu_rgb_lights.jpg", 1},
                   {"models of version 0x0C", 1},
                   {"triangles, the discarded ones included", 1}},
                  {"a name was written with %XX"}),
        Entry("Monster/Table.BMD", CacheOutcome::OtherContent, {}, {}),
        Converted("Player/Kept.bmd", CacheResultKind::Model, "models/player/kept.nxmodel",
                  {{"a name of an older index", 7},
                   {"meshes", 2},
                   {"models of version 0x0A", 1},
                   {"triangles, the discarded ones included", 5}},
                  {"a warning kept in the index"}),
        Entry("Sound/Step.wav", CacheOutcome::Checked, {}, {}),
    };
    check.notOpened = {{"", 1}, {"mp3", 2}, {"txt", 1}};
    check.notFollowed = {"Linked"};
    check.cacheSize = 1'572'864;
    return check;
}

[[nodiscard]] InstallationImport ImportOfEveryOutcome() {
    return InstallationImport{
        .check = CheckOfEveryOutcome(), .kept = {0, 5}, .removed = {"models/old/gone.nxmodel"}};
}

constexpr std::string_view kOutcomes =
    "Outcomes, by extension:\n"
    "  bmd: 2 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 1 "
    "failed\n"
    "  ozj: 0 converted, 0 checked, 0 another content, 1 refused as the original game refuses them, 0 "
    "failed\n"
    "  ozt: 1 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  wav: 0 converted, 1 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  in all: 3 converted, 1 checked, 1 another content, 1 refused as the original game refuses them, 1 "
    "failed\n";

constexpr std::string_view kKept = "  converted in this import: 2\n"
                                   "  kept from the previous import, without converting them again: 2\n"
                                   "  results of the previous import removed: 1\n";

constexpr std::string_view kCounts = "The counts of the models:\n"
                                     "  models of version 0x0A: 1, in 1 file\n"
                                     "  models of version 0x0C: 1, in 1 file\n"
                                     "  meshes: 3, in 2 files\n"
                                     "  meshes with the prefix hid: 0, in 0 files\n"
                                     "  meshes marked R, or named mu_rgb_lights.jpg: 1, in 1 file\n"
                                     "  meshes named mu_rgb_lights.jpg: 0, in 0 files\n"
                                     "  meshes marked H: 0, in 0 files\n"
                                     "  meshes marked N: 0, in 0 files\n"
                                     "  meshes marked S: 0, in 0 files\n"
                                     "  meshes marked DC: 0, in 0 files\n"
                                     "  meshes marked DT: 0, in 0 files\n"
                                     "  triangles, the discarded ones included: 6, in 2 files\n"
                                     "  triangles discarded: 0, in 0 files\n"
                                     "  corners whose vertex and normal have different bones: 0, in 0 files\n"
                                     "  corners with an approximate normal: 0, in 0 files\n"
                                     "  roots after the first: 0, in 0 files\n"
                                     "  empty bones: 1, in 1 file\n"
                                     "  bones with an empty parent: 0, in 0 files\n"
                                     "  bones before their parent: 0, in 0 files\n"
                                     "  bytes after the last bone: 0, in 0 files\n"
                                     "  a name of an older index: 7, in 1 file\n";

constexpr std::string_view kEnded = "Refused and failed files:\n"
                                    "  Interface/Tga.OZJ: refused as the original game refuses it: the bytes "
                                    "after the prefix are not a JPEG\n"
                                    "  Monster/Broken.bmd: failed: the body is cut\n";

// The part of the heights of the maps of an import and of a check without them.
constexpr std::string_view kNoHeightsImported =
    "The heights of the maps, by mode:\n"
    "  8 bits, times 1.5: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  8 bits, times 3.0: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  24 bits: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "The heights of the maps, by bits per cell:\n"
    "  none\n"
    "The warnings of the heights of the maps, by file:\n"
    "  none\n";

constexpr std::string_view kNoHeightsChecked = "The heights of the maps, by mode:\n"
                                               "  8 bits, times 1.5: 0 converted, 0 failed\n"
                                               "  8 bits, times 3.0: 0 converted, 0 failed\n"
                                               "  24 bits: 0 converted, 0 failed\n"
                                               "  in all: 0 converted, 0 failed\n"
                                               "The heights of the maps, by bits per cell:\n"
                                               "  none\n"
                                               "The warnings of the heights of the maps, by file:\n"
                                               "  none\n";

// The part of the attributes of the maps of an installation without them: in the summary of an import, in the
// whole report and in the summary of a check.
constexpr std::string_view kNoAttributesImported =
    "The attributes of the maps, by bytes per cell:\n"
    "  1 byte per cell: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  2 bytes per cell: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n";

constexpr std::string_view kNoAttributesReported =
    "The attributes of the maps, by bytes per cell:\n"
    "  1 byte per cell: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  2 bytes per cell: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "The attributes of each map:\n"
    "  none\n"
    "The warnings of the attributes of the maps, by file:\n"
    "  none\n";

constexpr std::string_view kNoAttributesChecked = "The attributes of the maps, by bytes per cell:\n"
                                                  "  1 byte per cell: 0 converted, 0 failed\n"
                                                  "  2 bytes per cell: 0 converted, 0 failed\n"
                                                  "  in all: 0 converted, 0 failed\n";

// The part of the ground of the maps of an installation without it, in the same three texts.
constexpr std::string_view kNoGroundImported =
    "The ground of the maps:\n"
    "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n";

constexpr std::string_view kNoGroundReported =
    "The ground of the maps:\n"
    "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n"
    "The ground of each map, with the cells of each texture:\n"
    "  none\n"
    "The warnings of the ground of the maps, by file:\n"
    "  none\n";

constexpr std::string_view kNoGroundChecked = "The ground of the maps:\n"
                                              "  in all: 0 converted, 0 failed\n";

[[nodiscard]] std::string Joined(std::initializer_list<std::string_view> parts) {
    std::string text;
    for (const std::string_view part : parts) {
        text += part;
    }
    return text;
}

// The part of the tables of an installation without tables, whose .bmd that are not models and .cws are at
// `withoutProfile`: the titles of a summary, or, with `withLines`, the lists of the whole report.
[[nodiscard]] std::string NoTables(std::initializer_list<std::string_view> withoutProfile, bool withLines) {
    std::string text = "The data tables, by profile and language: 0 the same as their profiles, 0 with "
                       "differences, 0 failed\n";
    if (withLines) {
        text += "  none\n";
    }
    text += muimport::tests::MissingTables({}, withLines);
    text +=
        "The .bmd and .cws without a profile, the models aside: " + std::to_string(withoutProfile.size()) +
        "\n";
    if (withLines) {
        for (const std::string_view path : withoutProfile) {
            text += "  " + std::string(path) + "\n";
        }
        if (withoutProfile.size() == 0) {
            text += "  none\n";
        }
    }
    return text;
}

// The part of the audio files of an installation without them, the same in the summaries and in the whole
// report.
constexpr std::string_view kNoAudio = "The audio files, by kind:\n"
                                      "  WAV of PCM: 0 files\n"
                                      "  WAV of ADPCM: 0 files\n"
                                      "  another WAV: 0 files\n"
                                      "  MP3: 0 files\n"
                                      "  Ogg Vorbis: 0 files\n"
                                      "  another Ogg: 0 files\n"
                                      "  not known: 0 files\n"
                                      "  in all: 0 checked, 0 failed\n"
                                      "The audio files, by channels:\n"
                                      "  none\n"
                                      "The audio files, by sample rate:\n"
                                      "  none\n"
                                      "The warnings of the audio files, by file:\n"
                                      "  none\n"
                                      "The hash of each folder with audio files:\n"
                                      "  none\n";

// The part of the audio files of CheckOfEveryOutcome, whose sound has no kind and no number in the index.
constexpr std::string_view kSoundWithoutKind =
    "The audio files, by kind:\n"
    "  WAV of PCM: 0 files\n"
    "  WAV of ADPCM: 0 files\n"
    "  another WAV: 0 files\n"
    "  MP3: 0 files\n"
    "  Ogg Vorbis: 0 files\n"
    "  another Ogg: 0 files\n"
    "  not known: 0 files\n"
    "  in all: 0 checked, 0 failed, 1 without a kind in the index\n"
    "The audio files, by channels:\n"
    "  not known: 1 file\n"
    "The audio files, by sample rate:\n"
    "  not known: 1 file\n"
    "The warnings of the audio files, by file:\n"
    "  none\n"
    "The hash of each folder with audio files:\n"
    "  none\n";

TEST_CASE(
    "[0003-CA-12] the whole report of an import shows each outcome, count and message, those of the kept "
    "files included") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "7 files opened, 4 not opened, 1 links and other entries not followed\n",
        kOutcomes,
        kKept,
        kCounts,
        "Warnings: 3, in 3 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  Interface/Tga.OZJ: refused as the original game refuses it: the bytes after the prefix are not a "
        "JPEG\n"
        "  Monster/Broken.bmd: warning: a warning of the opening\n"
        "  Monster/Broken.bmd: failed: the body is cut\n"
        "  Monster/Synthetic.bmd: warning: a name was written with %XX\n"
        "  Player/Kept.bmd: warning: a warning kept in the index\n"
        "Files not opened, by extension:\n"
        "  without an extension: 1\n"
        "  mp3: 2\n"
        "  txt: 1\n"
        "Links and other entries not followed:\n"
        "  Linked\n"
        "Results of the previous import removed:\n"
        "  models/old/gone.nxmodel\n",
        kNoHeightsImported,
        kNoAttributesReported,
        kNoGroundReported,
        NoTables({"Monster/Table.BMD"}, true),
        kSoundWithoutKind,
        "The cache has 1572864 bytes (1.5 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfEveryOutcome()) == expected);
}

TEST_CASE("[0003-CA-12] the summary of an import shows the outcomes, the kept files, the counts and each "
          "refusal and failure") {
    const std::string expected = Joined({
        "muimport import: 7 files opened, 4 not opened, 1 links and other entries not followed\n",
        kOutcomes,
        kKept,
        kCounts,
        kEnded,
        "Warnings: 3, in 3 files. The whole report lists them.\n",
        kNoHeightsImported,
        kNoAttributesImported,
        kNoGroundImported,
        NoTables({"Monster/Table.BMD"}, false),
        kSoundWithoutKind,
        "The cache has 1572864 bytes (1.5 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(ImportOfEveryOutcome()) == expected);
}

TEST_CASE("[0003-CA-12] the summary of a check shows the same, without kept files, and the size the cache "
          "would have") {
    const std::string expected = Joined({
        "muimport check: 7 files opened, 4 not opened, 1 links and other entries not followed\n",
        kOutcomes,
        kCounts,
        kEnded,
        "Warnings: 3, in 3 files.\n",
        kNoHeightsChecked,
        kNoAttributesChecked,
        kNoGroundChecked,
        NoTables({"Monster/Table.BMD"}, false),
        kSoundWithoutKind,
        "The cache would have 1572864 bytes (1.5 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(CheckOfEveryOutcome()) == expected);
}

TEST_CASE("[0003-CA-12] the report of an import without files says none in each list") {
    const std::string report = muimport::report::ImportReport(InstallationImport{});
    CHECK(report.starts_with("The report of muimport import, with the conversion version 3\n"
                             "0 files opened, 0 not opened, 0 links and other entries not followed\n"
                             "Outcomes, by extension:\n"
                             "  in all: 0 converted, 0 checked, 0 another content, 0 refused as the original "
                             "game refuses them, 0 failed\n"
                             "  converted in this import: 0\n"
                             "  kept from the previous import, without converting them again: 0\n"
                             "  results of the previous import removed: 0\n"
                             "The counts of the models:\n"
                             "  models of version 0x0A: 0, in 0 files\n"));
    CHECK(report.ends_with(Joined({"  bytes after the last bone: 0, in 0 files\n"
                                   "Warnings: 0, in 0 files.\n"
                                   "Refusals, failures and warnings, by file:\n"
                                   "  none\n"
                                   "Files not opened, by extension:\n"
                                   "  none\n"
                                   "Links and other entries not followed:\n"
                                   "  none\n"
                                   "Results of the previous import removed:\n"
                                   "  none\n",
                                   kNoHeightsImported, kNoAttributesReported, kNoGroundReported,
                                   NoTables({}, true), kNoAudio, "The cache has 0 bytes (0.0 MiB).\n"})));
    CHECK(muimport::report::CheckSummary(InstallationCheck{}).find("Refused and failed files:\n  none\n") !=
          std::string::npos);
}

TEST_CASE("[0003-CA-12] a refused or failed file that a previous index kept without a reason still shows") {
    InstallationImport imported;
    imported.check.entries = {Entry("Monster/Odd.bmd", CacheOutcome::Failed, {}, {})};
    imported.kept = {0};
    CHECK(muimport::report::ImportReport(imported).find(
              "  Monster/Odd.bmd: failed: (the index of the cache has no reason)\n") != std::string::npos);
}

TEST_CASE("[0003-CA-12] the size of the cache shows its bytes and its MiB, with one decimal rounded down") {
    CHECK(muimport::report::SizeText(0) == "0 bytes (0.0 MiB)");
    CHECK(muimport::report::SizeText(1'048'575) == "1048575 bytes (0.9 MiB)");
    CHECK(muimport::report::SizeText(1'048'576) == "1048576 bytes (1.0 MiB)");
    CHECK(muimport::report::SizeText(1'572'864) == "1572864 bytes (1.5 MiB)");
}

// The converted heights of a map, with the count that the index keeps of them.
[[nodiscard]] CacheEntry ConvertedHeights(std::string source, std::string result, std::uint64_t bits,
                                          std::vector<std::string> messages) {
    return Converted(std::move(source), CacheResultKind::HeightField, std::move(result),
                     {{.name = "bits", .value = bits}}, std::move(messages));
}

// An installation with the heights of maps of each mode, in the order of the listing: a model with a count
// named as the bits of the heights, which a previous index kept; in the folders of 8 bits times 1.5, heights
// converted with a warning, heights kept and heights that failed; in the folder of 8 bits times 3.0, heights
// kept with a warning; and in folders of 24 bits, heights converted with two warnings, heights kept with
// their failure and heights that a previous index kept with another outcome.
[[nodiscard]] InstallationImport ImportOfHeights() {
    InstallationImport imported;
    imported.check.entries = {
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{"bits", 3}, {"meshes", 1}}, {}),
        ConvertedHeights("World1/TerrainHeight.OZB", "heights/world1/terrainheight.nxheight", 8,
                         {"the header is not the one of a BMP"}),
        ConvertedHeights("World10/TerrainHeight.OZB", "heights/world10/terrainheight.nxheight", 8, {}),
        Entry("World2/TerrainHeight.OZB", CacheOutcome::Failed, {}, {"the file is cut"}),
        ConvertedHeights("World43/TerrainHeight.OZB", "heights/world43/terrainheight.nxheight", 24,
                         {"bytes after the heights", "a single height"}),
        ConvertedHeights("World56/TerrainHeight.OZB", "heights/world56/terrainheight.nxheight", 8,
                         {"a warning kept in the index"}),
        Entry("World64/TerrainHeight.OZB", CacheOutcome::Failed, {}, {"a failure kept in the index"}),
        Entry("World67/TerrainHeight.OZB", CacheOutcome::OtherContent, {}, {}),
    };
    imported.check.notOpened = {{"ozb", 1}};
    imported.check.cacheSize = 1'048'576;
    imported.kept = {2, 5, 6, 7};
    return imported;
}

// The counts of the models of an installation whose only model has only the count of its mesh. The counts
// with another name come after them.
constexpr std::string_view kCountsOfOneMesh = "The counts of the models:\n"
                                              "  models of version 0x0A: 0, in 0 files\n"
                                              "  models of version 0x0C: 0, in 0 files\n"
                                              "  meshes: 1, in 1 file\n"
                                              "  meshes with the prefix hid: 0, in 0 files\n"
                                              "  meshes marked R, or named mu_rgb_lights.jpg: 0, in 0 files\n"
                                              "  meshes named mu_rgb_lights.jpg: 0, in 0 files\n"
                                              "  meshes marked H: 0, in 0 files\n"
                                              "  meshes marked N: 0, in 0 files\n"
                                              "  meshes marked S: 0, in 0 files\n"
                                              "  meshes marked DC: 0, in 0 files\n"
                                              "  meshes marked DT: 0, in 0 files\n"
                                              "  triangles, the discarded ones included: 0, in 0 files\n"
                                              "  triangles discarded: 0, in 0 files\n"
                                              "  corners whose vertex and normal have different bones: 0, in "
                                              "0 files\n"
                                              "  corners with an approximate normal: 0, in 0 files\n"
                                              "  roots after the first: 0, in 0 files\n"
                                              "  empty bones: 0, in 0 files\n"
                                              "  bones with an empty parent: 0, in 0 files\n"
                                              "  bones before their parent: 0, in 0 files\n"
                                              "  bytes after the last bone: 0, in 0 files\n";

// The other count of the models of ImportOfHeights: the model has the count named "bits", and the heights are
// not among them.
constexpr std::string_view kModelCountNamedBits = "  bits: 3, in 1 file\n";

// The bits per cell and the warnings of the heights of ImportOfHeights, which the check and the import show
// alike.
constexpr std::string_view kHeightBitsAndWarnings =
    "The heights of the maps, by bits per cell:\n"
    "  8 bits: 3 files\n"
    "  24 bits: 1 file\n"
    "The warnings of the heights of the maps, by file:\n"
    "  World1/TerrainHeight.OZB: warning: the header is not the one of a BMP\n"
    "  World43/TerrainHeight.OZB: warning: bytes after the heights\n"
    "  World43/TerrainHeight.OZB: warning: a single height\n"
    "  World56/TerrainHeight.OZB: warning: a warning kept in the index\n";

constexpr std::string_view kHeightsImported =
    "The heights of the maps, by mode:\n"
    "  8 bits, times 1.5: 1 converted in this import, 1 kept from the previous import, 1 failed\n"
    "  8 bits, times 3.0: 0 converted in this import, 1 kept from the previous import, 0 failed\n"
    "  24 bits: 1 converted in this import, 0 kept from the previous import, 1 failed, 1 with another "
    "outcome\n"
    "  in all: 2 converted in this import, 2 kept from the previous import, 2 failed, 1 with another "
    "outcome\n";

constexpr std::string_view kHeightsOutcomes =
    "Outcomes, by extension:\n"
    "  bmd: 1 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  ozb: 4 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 2 "
    "failed\n"
    "  in all: 5 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 2 "
    "failed\n";

constexpr std::string_view kHeightsEnded =
    "Refused and failed files:\n"
    "  World2/TerrainHeight.OZB: failed: the file is cut\n"
    "  World64/TerrainHeight.OZB: failed: a failure kept in the index\n";

TEST_CASE(
    "[0007-CA-06] the whole report shows the heights of each mode converted, kept and failed, their bits "
    "and their warnings, and not among the counts of the models") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "8 files opened, 1 not opened, 0 links and other entries not followed\n",
        kHeightsOutcomes,
        "  converted in this import: 3\n"
        "  kept from the previous import, without converting them again: 4\n"
        "  results of the previous import removed: 0\n",
        kCountsOfOneMesh,
        kModelCountNamedBits,
        "Warnings: 4, in 3 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  World1/TerrainHeight.OZB: warning: the header is not the one of a BMP\n"
        "  World2/TerrainHeight.OZB: failed: the file is cut\n"
        "  World43/TerrainHeight.OZB: warning: bytes after the heights\n"
        "  World43/TerrainHeight.OZB: warning: a single height\n"
        "  World56/TerrainHeight.OZB: warning: a warning kept in the index\n"
        "  World64/TerrainHeight.OZB: failed: a failure kept in the index\n"
        "Files not opened, by extension:\n"
        "  ozb: 1\n"
        "Links and other entries not followed:\n"
        "  none\n"
        "Results of the previous import removed:\n"
        "  none\n",
        kHeightsImported,
        kHeightBitsAndWarnings,
        kNoAttributesReported,
        kNoGroundReported,
        NoTables({}, true),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfHeights()) == expected);
}

TEST_CASE("[0007-CA-06] the summary of an import shows the part of the heights, and the one of a check the "
          "same without kept heights") {
    const InstallationImport imported = ImportOfHeights();
    const std::string summary = Joined({
        "muimport import: 8 files opened, 1 not opened, 0 links and other entries not followed\n",
        kHeightsOutcomes,
        "  converted in this import: 3\n"
        "  kept from the previous import, without converting them again: 4\n"
        "  results of the previous import removed: 0\n",
        kCountsOfOneMesh,
        kModelCountNamedBits,
        kHeightsEnded,
        "Warnings: 4, in 3 files. The whole report lists them.\n",
        kHeightsImported,
        kHeightBitsAndWarnings,
        kNoAttributesImported,
        kNoGroundImported,
        NoTables({}, false),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 8 files opened, 1 not opened, 0 links and other entries not followed\n",
        kHeightsOutcomes,
        kCountsOfOneMesh,
        kModelCountNamedBits,
        kHeightsEnded,
        "Warnings: 4, in 3 files.\n"
        "The heights of the maps, by mode:\n"
        "  8 bits, times 1.5: 2 converted, 1 failed\n"
        "  8 bits, times 3.0: 1 converted, 0 failed\n"
        "  24 bits: 1 converted, 1 failed, 1 with another outcome\n"
        "  in all: 4 converted, 2 failed, 1 with another outcome\n",
        kHeightBitsAndWarnings,
        kNoAttributesChecked,
        kNoGroundChecked,
        NoTables({}, false),
        kNoAudio,
        "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

// The differences of the tables of ImportOfTables, as the check of each one gives them.
constexpr std::string_view kGateDifference = "the file has 7167 bytes, and the profile Gate has 7168";
constexpr std::string_view kChecksumDifference =
    "the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the key 0xA2F1 is "
    "0x659DDA96";
constexpr std::string_view kNegativeDifference =
    "the header has n = -1, and the profile movereq has the counts from 0 to 50";

// The 14 counts of the Mix of the plan, whose sum is 99.
[[nodiscard]] std::vector<TableQuantity> PlanMixCounts() {
    return {
        {.name = "count 1", .value = 80}, {.name = "count 2", .value = 1},  {.name = "count 3", .value = 1},
        {.name = "count 4", .value = 1},  {.name = "count 5", .value = 2},  {.name = "count 6", .value = 2},
        {.name = "count 7", .value = 1},  {.name = "count 8", .value = 1},  {.name = "count 9", .value = 4},
        {.name = "count 10", .value = 1}, {.name = "count 11", .value = 1}, {.name = "count 12", .value = 1},
        {.name = "count 13", .value = 2}, {.name = "count 14", .value = 1}};
}

// An import with the tables of each case, in the order of the listing: a Gate with a difference in the size;
// a BuffEffect kept from the previous import; two minimaps of the same language; a Skill with the records of
// 108 bytes; a Mix kept from the previous import, whose 14 counts only its check has; an ItemSetOption with a
// difference in the checksum; a movereq with a negative count; a pet that failed, so has no check; a model
// with a count named as a count of the tables, which a previous index kept; a .bmd of another content; the
// path of the camera, kept from the previous import; and a .cws without a profile. The checks are the ones of
// the files of the tests, and one more points at no entry.
[[nodiscard]] InstallationImport ImportOfTables() {
    InstallationImport imported;
    imported.check.entries = {
        Entry("Gate.bmd", CacheOutcome::Checked, {}, {std::string(kGateDifference)}),
        Entry("Local/Eng/BuffEffect_Eng.bmd", CacheOutcome::Checked,
              {{.name = "checksum", .value = 0x47AA9693U}, {.name = "records", .value = 158}}, {}),
        Entry("Local/Eng/Minimap/Minimap_World10_Eng.bmd", CacheOutcome::Checked,
              {{.name = "checksum", .value = 0x0000002AU}}, {}),
        Entry("Local/Eng/Minimap/Minimap_World1_Eng.bmd", CacheOutcome::Checked,
              {{.name = "checksum", .value = 0x00000001U}}, {}),
        Entry("Local/Eng/Skill_Eng.bmd", CacheOutcome::Checked, {{.name = "checksum", .value = 0x0BADF00DU}},
              {}),
        Entry("Local/Mix.bmd", CacheOutcome::Checked, {{.name = "records", .value = 99}}, {}),
        Entry("Local/Por/ItemSetOption_Por.bmd", CacheOutcome::Checked, {{.name = "checksum", .value = 0}},
              {std::string(kChecksumDifference)}),
        Entry("Local/Spn/movereq_Spn.bmd", CacheOutcome::Checked, {}, {std::string(kNegativeDifference)}),
        Entry("Local/pet.bmd", CacheOutcome::Failed, {}, {"the file cannot be read"}),
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{.name = "checksum", .value = 3}, {.name = "meshes", .value = 1}}, {}),
        Entry("Monster/Table.BMD", CacheOutcome::OtherContent, {}, {}),
        Entry("World74/CWScript74.cws", CacheOutcome::Checked, {{.name = "records", .value = 10}}, {}),
        Entry("World78/CWScript78.cws", CacheOutcome::OtherContent, {}, {}),
    };
    imported.check.tables = {
        {.entry = 0,
         .check = {.size = 7'167,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = std::nullopt,
                   .computedChecksum = std::nullopt,
                   .warnings = {std::string(kGateDifference)}}},
        {.entry = 1,
         .check = {.size = 24'972,
                   .quantities = {{.name = "N", .value = 158}},
                   .records = 158,
                   .recordSize = std::nullopt,
                   .storedChecksum = 0x47AA9693U,
                   .computedChecksum = 0x47AA9693U,
                   .warnings = {}}},
        {.entry = 2,
         .check = {.size = 11'649,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = 0x0000002AU,
                   .computedChecksum = 0x0000002AU,
                   .warnings = {}}},
        {.entry = 3,
         .check = {.size = 11'649,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = 0x00000001U,
                   .computedChecksum = 0x00000001U,
                   .warnings = {}}},
        {.entry = 4,
         .check = {.size = 70'204,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = 108,
                   .storedChecksum = 0x0BADF00DU,
                   .computedChecksum = 0x0BADF00DU,
                   .warnings = {}}},
        {.entry = 5,
         .check = {.size = 65'000,
                   .quantities = PlanMixCounts(),
                   .records = 99,
                   .recordSize = std::nullopt,
                   .storedChecksum = std::nullopt,
                   .computedChecksum = std::nullopt,
                   .warnings = {}}},
        {.entry = 6,
         .check = {.size = 7'044,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = 0,
                   .computedChecksum = 0x659DDA96U,
                   .warnings = {std::string(kChecksumDifference)}}},
        {.entry = 7,
         .check = {.size = 4'204,
                   .quantities = {{.name = "n", .value = -1}},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = std::nullopt,
                   .computedChecksum = std::nullopt,
                   .warnings = {std::string(kNegativeDifference)}}},
        {.entry = 11,
         .check = {.size = 288,
                   .quantities = {{.name = "n", .value = 10}},
                   .records = 10,
                   .recordSize = std::nullopt,
                   .storedChecksum = std::nullopt,
                   .computedChecksum = std::nullopt,
                   .warnings = {}}},
        {.entry = 13,
         .check = {.size = 1,
                   .quantities = {},
                   .records = std::nullopt,
                   .recordSize = std::nullopt,
                   .storedChecksum = std::nullopt,
                   .computedChecksum = std::nullopt,
                   .warnings = {}}},
    };
    imported.check.cacheSize = 1'048'576;
    imported.kept = {1, 5, 11};
    return imported;
}

// The tables of ImportOfTables, each by profile and language, which only the whole report lists.
constexpr std::string_view kTablesFound =
    "The data tables, by profile and language: 6 the same as their profiles, 3 with differences, 1 failed\n"
    "  Gate: Gate.bmd, 7167 bytes, 1 difference:\n"
    "    the file has 7167 bytes, and the profile Gate has 7168\n"
    "  ItemSetOption, Por: Local/Por/ItemSetOption_Por.bmd, 7044 bytes, the stored checksum 0x00000000, the "
    "computed checksum 0x659DDA96, 1 difference:\n"
    "    the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the key 0xA2F1 is "
    "0x659DDA96\n"
    "  Mix: Local/Mix.bmd, 65000 bytes, count 1 = 80, count 2 = 1, count 3 = 1, count 4 = 1, count 5 = 2, "
    "count "
    "6 = 2, count 7 = 1, count 8 = 1, count 9 = 4, count 10 = 1, count 11 = 1, count 12 = 1, count 13 = 2, "
    "count "
    "14 = 1, 99 records, the same as its profile\n"
    "  pet: Local/pet.bmd, failed, so it was not checked\n"
    "  Skill, Eng: Local/Eng/Skill_Eng.bmd, 70204 bytes, records of 108 bytes, the stored checksum "
    "0x0BADF00D, "
    "the computed checksum 0x0BADF00D, the same as its profile\n"
    "  movereq, Spn: Local/Spn/movereq_Spn.bmd, 4204 bytes, n = -1, 1 difference:\n"
    "    the header has n = -1, and the profile movereq has the counts from 0 to 50\n"
    "  Minimap, Eng: Local/Eng/Minimap/Minimap_World10_Eng.bmd, 11649 bytes, the stored checksum 0x0000002A, "
    "the "
    "computed checksum 0x0000002A, the same as its profile\n"
    "  Minimap, Eng: Local/Eng/Minimap/Minimap_World1_Eng.bmd, 11649 bytes, the stored checksum 0x00000001, "
    "the "
    "computed checksum 0x00000001, the same as its profile\n"
    "  CWScript: World74/CWScript74.cws, 288 bytes, n = 10, 10 records, the same as its profile\n"
    "  BuffEffect, Eng: Local/Eng/BuffEffect_Eng.bmd, 24972 bytes, N = 158, 158 records, the stored checksum "
    "0x47AA9693, the computed checksum 0x47AA9693, the same as its profile\n";

// The profiles of the tables of ImportOfTables, which are not without a file; the minimaps are never.
[[nodiscard]] std::string MissingOfTables(bool withLines) {
    return muimport::tests::MissingTables({"Gate", "ItemSetOption, Por", "Mix", "pet", "Skill, Eng",
                                           "movereq, Spn", "CWScript", "BuffEffect, Eng"},
                                          withLines);
}

// The titles of the part of the tables of ImportOfTables, as the summaries show them.
[[nodiscard]] std::string TableTitles() {
    return "The data tables, by profile and language: 6 the same as their profiles, 3 with differences, 1 "
           "failed\n" +
           MissingOfTables(false) + "The .bmd and .cws without a profile, the models aside: 2\n";
}

TEST_CASE("[0007-CA-08] the whole report shows each table by profile and language, with the numbers and the "
          "differences of its check, the profiles without a file and the files without a profile") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "13 files opened, 0 not opened, 0 links and other entries not followed\n"
        "Outcomes, by extension:\n"
        "  bmd: 1 converted, 8 checked, 1 another content, 0 refused as the original game refuses them, 1 "
        "failed\n"
        "  cws: 0 converted, 1 checked, 1 another content, 0 refused as the original game refuses them, 0 "
        "failed\n"
        "  in all: 1 converted, 9 checked, 2 another content, 0 refused as the original game refuses them, 1 "
        "failed\n"
        "  converted in this import: 1\n"
        "  kept from the previous import, without converting them again: 3\n"
        "  results of the previous import removed: 0\n",
        // Only the model has counts among the counts of the models, the one named as a count of the tables
        // included.
        kCountsOfOneMesh,
        "  checksum: 3, in 1 file\n"
        "Warnings: 3, in 3 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  Gate.bmd: warning: the file has 7167 bytes, and the profile Gate has 7168\n"
        "  Local/Por/ItemSetOption_Por.bmd: warning: the checksum stored in the 4 last bytes is 0x00000000, "
        "and "
        "the one computed with the key 0xA2F1 is 0x659DDA96\n"
        "  Local/Spn/movereq_Spn.bmd: warning: the header has n = -1, and the profile movereq has the "
        "counts from 0 to 50\n"
        "  Local/pet.bmd: failed: the file cannot be read\n"
        "Files not opened, by extension:\n"
        "  none\n"
        "Links and other entries not followed:\n"
        "  none\n"
        "Results of the previous import removed:\n"
        "  none\n",
        kNoHeightsImported,
        kNoAttributesReported,
        kNoGroundReported,
        kTablesFound,
        MissingOfTables(true),
        "The .bmd and .cws without a profile, the models aside: 2\n"
        "  Monster/Table.BMD\n"
        "  World78/CWScript78.cws\n",
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfTables()) == expected);
}

TEST_CASE("[0007-CA-08] the summaries of an import and of a check show the counts of the part of the tables, "
          "without its lists") {
    const InstallationImport imported = ImportOfTables();
    const std::string summary = muimport::report::ImportSummary(imported);
    CHECK(summary.find(Joined({" The whole report lists them.\n", kNoHeightsImported, kNoAttributesImported,
                               kNoGroundImported, TableTitles(), kNoAudio,
                               "The cache has 1048576 bytes (1.0 MiB).\n"})) != std::string::npos);
    const std::string checked = muimport::report::CheckSummary(imported.check);
    CHECK(checked.find(Joined({"Warnings: 3, in 3 files.\n", kNoHeightsChecked, kNoAttributesChecked,
                               kNoGroundChecked, TableTitles(), kNoAudio,
                               "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n"})) !=
          std::string::npos);
    for (const std::string& text : {summary, checked}) {
        CHECK(text.find("  Gate: ") == std::string::npos);
        CHECK(text.find("  Monster/Table.BMD") == std::string::npos);
        CHECK(text.find("  records: ") == std::string::npos);
    }
}

TEST_CASE("[0007-CA-08] a profile and language without a file lists the path of its profile, and the part of "
          "the tables of an installation with no table lists every profile but the minimaps") {
    const std::string report = muimport::report::ImportReport(InstallationImport{});
    std::string lines;
    for (const std::string_view line : muimport::tests::kMissingTableLines) {
        lines += line;
    }
    CHECK(report.find("The profiles and languages without a file, the minimaps aside: 60\n" + lines +
                      "The .bmd and .cws without a profile, the models aside: 0\n") != std::string::npos);
    CHECK(report.find("Minimap") == std::string::npos);
}

// The counts of a WAV, as the index keeps them.
[[nodiscard]] std::vector<CacheCount> WavCounts(std::uint64_t kind, std::uint64_t bits,
                                                std::uint64_t channels, std::uint64_t format,
                                                std::uint64_t sampleRate) {
    return {{.name = "audio kind", .value = kind},
            {.name = "bits per sample", .value = bits},
            {.name = "channels", .value = channels},
            {.name = "format of the WAV", .value = format},
            {.name = "samples per second", .value = sampleRate}};
}

// The counts of an MP3.
[[nodiscard]] std::vector<CacheCount> Mp3Counts(std::uint64_t version, std::uint64_t layer,
                                                std::uint64_t channels, std::uint64_t sampleRate) {
    return {{.name = "audio kind", .value = 4},
            {.name = "channels", .value = channels},
            {.name = "layer of the MPEG audio", .value = layer},
            {.name = "samples per second", .value = sampleRate},
            {.name = "version of the MPEG audio", .value = version}};
}

[[nodiscard]] CacheEntry Audio(std::string source, std::vector<CacheCount> counts,
                               std::vector<std::string> messages) {
    return Entry(std::move(source), CacheOutcome::Checked, std::move(counts), std::move(messages));
}

// A SHA-256 whose bytes are all `value`, for the hash of a folder.
[[nodiscard]] nexum::core::Sha256Digest DigestOf(std::uint8_t value) {
    nexum::core::Sha256Digest digest;
    digest.bytes.fill(std::byte{value});
    return digest;
}

// An import with the audio files of each case, in the order of the listing. In the folder Effects: a WAV with
// its header cut before its numbers; a WAV of PCM of 8 bits kept from the previous import; a WAV of ADPCM; a
// WAV of PCM in a .ogg; a WAV of another format, of 1 bit; and one that was not read, so the folder has no
// hash. Then, an MP3 right in the data folder; a model with a count named as a count of the audio files,
// which a previous index kept; in the folder Music, two more MP3, one of the layer 2 and one of MPEG-2, kept;
// an audio file kept from a previous index with a code that is not the one of a kind, and with a count that
// this Nexum does not give; another Ogg and an Ogg Vorbis; and in the folder Sound, a WAV of PCM of 16 bits
// and a content that is not known.
[[nodiscard]] InstallationImport ImportOfAudio() {
    InstallationImport imported;
    imported.check.entries = {
        Audio("Effects/Cut.wav", {{.name = "audio kind", .value = 3}}, {"the header is cut"}),
        Audio("Effects/Eight.wav", WavCounts(1, 8, 1, 1, 22'050), {}),
        Audio("Effects/Ima.wav", WavCounts(2, 4, 1, 17, 22'050), {}),
        Audio("Effects/Named.ogg", WavCounts(1, 16, 2, 1, 44'100), {"the content is a WAV"}),
        Audio("Effects/OneBit.wav", WavCounts(3, 1, 2, 80, 44'100),
              {"the format is another one", "the reading stops"}),
        Entry("Effects/Unread.wav", CacheOutcome::Failed, {}, {"the file cannot be read"}),
        Audio("Login.mp3", Mp3Counts(1, 3, 2, 44'100), {}),
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{.name = "channels", .value = 3}, {.name = "meshes", .value = 1}}, {}),
        Audio("Music/Layer.mp3", Mp3Counts(1, 2, 2, 48'000), {}),
        Audio("Music/Old.mp3", Mp3Counts(2, 3, 1, 22'050), {}),
        Audio("Music/Older.wav",
              {{.name = "a count of an older index", .value = 2},
               {.name = "audio kind", .value = 8},
               {.name = "channels", .value = 2},
               {.name = "samples per second", .value = 48'000}},
              {}),
        Audio("Music/Opus.ogg", {{.name = "audio kind", .value = 6}}, {"the file is another Ogg"}),
        Audio("Music/Theme.OGG",
              {{.name = "audio kind", .value = 5},
               {.name = "channels", .value = 2},
               {.name = "samples per second", .value = 44'100}},
              {}),
        Audio("Sound/Step.wav", WavCounts(1, 16, 2, 1, 44'100), {}),
        Audio("Sound/Text.wav", {{.name = "audio kind", .value = 7}}, {"the kind is not known"}),
    };
    imported.check.audioFolders = {{.name = "Effects", .hash = std::nullopt},
                                   {.name = "Music", .hash = DigestOf(0xAB)},
                                   {.name = "Sound", .hash = DigestOf(0x01)}};
    imported.check.cacheSize = 1'048'576;
    imported.kept = {1, 9, 10};
    return imported;
}

constexpr std::string_view kAudioOutcomes =
    "Outcomes, by extension:\n"
    "  bmd: 1 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  mp3: 0 converted, 3 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  ogg: 0 converted, 3 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  wav: 0 converted, 7 checked, 0 another content, 0 refused as the original game refuses them, 1 "
    "failed\n"
    "  in all: 1 converted, 13 checked, 0 another content, 0 refused as the original game refuses them, 1 "
    "failed\n";

constexpr std::string_view kAudioKept = "  converted in this import: 1\n"
                                        "  kept from the previous import, without converting them again: 3\n"
                                        "  results of the previous import removed: 0\n";

// The other counts of the models of ImportOfAudio: the model keeps the one named as a count of the audio
// files, and only the name that this Nexum does not give stays here from an audio file.
constexpr std::string_view kCountsWithoutAudio = "  a count of an older index: 2, in 1 file\n"
                                                 "  channels: 3, in 1 file\n";

// The part of the audio files of ImportOfAudio: each of the 14 files counts once in each list.
constexpr std::string_view kAudioFound =
    "The audio files, by kind:\n"
    "  WAV of PCM: 3 files\n"
    "    8 bits per sample: 1 file\n"
    "    16 bits per sample: 2 files\n"
    "  WAV of ADPCM: 1 file\n"
    "    4 bits per sample: 1 file\n"
    "  another WAV: 2 files\n"
    "    1 bit per sample: 1 file\n"
    "    not known: 1 file\n"
    "  MP3: 3 files\n"
    "    MPEG-1, layer 2: 1 file\n"
    "    MPEG-1, layer 3: 1 file\n"
    "    MPEG-2, layer 3: 1 file\n"
    "  Ogg Vorbis: 1 file\n"
    "  another Ogg: 1 file\n"
    "  not known: 1 file\n"
    "  in all: 12 checked, 1 failed, 1 without a kind in the index\n"
    "The audio files, by channels:\n"
    "  1 channel: 3 files\n"
    "  2 channels: 7 files\n"
    "  not known: 4 files\n"
    "The audio files, by sample rate:\n"
    "  22050 Hz: 3 files\n"
    "  44100 Hz: 5 files\n"
    "  48000 Hz: 2 files\n"
    "  not known: 4 files\n"
    "The warnings of the audio files, by file:\n"
    "  Effects/Cut.wav: warning: the header is cut\n"
    "  Effects/Named.ogg: warning: the content is a WAV\n"
    "  Effects/OneBit.wav: warning: the format is another one\n"
    "  Effects/OneBit.wav: warning: the reading stops\n"
    "  Music/Opus.ogg: warning: the file is another Ogg\n"
    "  Sound/Text.wav: warning: the kind is not known\n"
    "The hash of each folder with audio files:\n"
    "  Effects: none, because an audio file of the folder was not read\n"
    "  Music: abababababababababababababababababababababababababababababababab\n"
    "  Sound: 0101010101010101010101010101010101010101010101010101010101010101\n";

TEST_CASE("[0007-CA-09] the whole report shows the audio files by kind, by channels and by sample rate, with "
          "their warnings and the hash of each folder, and not among the counts of the models") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "15 files opened, 0 not opened, 0 links and other entries not followed\n",
        kAudioOutcomes,
        kAudioKept,
        kCountsOfOneMesh,
        kCountsWithoutAudio,
        "Warnings: 6, in 5 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  Effects/Cut.wav: warning: the header is cut\n"
        "  Effects/Named.ogg: warning: the content is a WAV\n"
        "  Effects/OneBit.wav: warning: the format is another one\n"
        "  Effects/OneBit.wav: warning: the reading stops\n"
        "  Effects/Unread.wav: failed: the file cannot be read\n"
        "  Music/Opus.ogg: warning: the file is another Ogg\n"
        "  Sound/Text.wav: warning: the kind is not known\n"
        "Files not opened, by extension:\n"
        "  none\n"
        "Links and other entries not followed:\n"
        "  none\n"
        "Results of the previous import removed:\n"
        "  none\n",
        kNoHeightsImported,
        kNoAttributesReported,
        kNoGroundReported,
        NoTables({}, true),
        kAudioFound,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfAudio()) == expected);
}

TEST_CASE("[0007-CA-09] the summaries of an import and of a check show the same part of the audio files as "
          "the whole report") {
    constexpr std::string_view kAudioEnded = "Refused and failed files:\n"
                                             "  Effects/Unread.wav: failed: the file cannot be read\n";
    const InstallationImport imported = ImportOfAudio();
    const std::string summary = Joined({
        "muimport import: 15 files opened, 0 not opened, 0 links and other entries not followed\n",
        kAudioOutcomes,
        kAudioKept,
        kCountsOfOneMesh,
        kCountsWithoutAudio,
        kAudioEnded,
        "Warnings: 6, in 5 files. The whole report lists them.\n",
        kNoHeightsImported,
        kNoAttributesImported,
        kNoGroundImported,
        NoTables({}, false),
        kAudioFound,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 15 files opened, 0 not opened, 0 links and other entries not followed\n",
        kAudioOutcomes,
        kCountsOfOneMesh,
        kCountsWithoutAudio,
        kAudioEnded,
        "Warnings: 6, in 5 files.\n",
        kNoHeightsChecked,
        kNoAttributesChecked,
        kNoGroundChecked,
        NoTables({}, false),
        kAudioFound,
        "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

// The entries of `other`, with their checks and the places of the kept ones, after the entries of `all`.
void Append(InstallationImport& all, const InstallationImport& other) {
    const std::size_t first = all.check.entries.size();
    all.check.entries.insert(all.check.entries.end(), other.check.entries.begin(), other.check.entries.end());
    for (muimport::app::CheckedTable table : other.check.tables) {
        // One check of ImportOfTables points at no entry, and must not point at one that comes after them.
        if (table.entry < other.check.entries.size()) {
            table.entry += first;
            all.check.tables.push_back(std::move(table));
        }
    }
    for (const std::size_t kept : other.kept) {
        all.kept.push_back(first + kept);
    }
}

// An import with something in every part of the report of slice 7 at once: a refused texture and then the
// entries of ImportOfHeights, of ImportOfTables and of ImportOfAudio, with files not opened, an entry not
// followed and a result removed. It has neither attributes nor ground of maps: ImportOfAttributes and
// ImportOfGround have them.
[[nodiscard]] InstallationImport ImportOfEveryPart() {
    InstallationImport imported;
    imported.check.entries = {
        Entry("Interface/Tga.OZJ", CacheOutcome::Refused, {}, {"the bytes after the prefix are not a JPEG"})};
    Append(imported, ImportOfHeights());
    Append(imported, ImportOfTables());
    Append(imported, ImportOfAudio());
    imported.check.audioFolders = ImportOfAudio().check.audioFolders;
    imported.check.notOpened = {{"", 1}, {"txt", 2}};
    imported.check.notFollowed = {"Linked"};
    imported.check.cacheSize = 1'572'864;
    imported.removed = {"models/old/gone.nxmodel"};
    return imported;
}

constexpr std::string_view kEveryPartOutcomes =
    "Outcomes, by extension:\n"
    "  bmd: 3 converted, 8 checked, 1 another content, 0 refused as the original game refuses them, 1 "
    "failed\n"
    "  cws: 0 converted, 1 checked, 1 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  mp3: 0 converted, 3 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  ogg: 0 converted, 3 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  ozb: 4 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 2 "
    "failed\n"
    "  ozj: 0 converted, 0 checked, 0 another content, 1 refused as the original game refuses them, 0 "
    "failed\n"
    "  wav: 0 converted, 7 checked, 0 another content, 0 refused as the original game refuses them, 1 "
    "failed\n"
    "  in all: 7 converted, 22 checked, 3 another content, 1 refused as the original game refuses them, 4 "
    "failed\n";

constexpr std::string_view kEveryPartKept =
    "  converted in this import: 5\n"
    "  kept from the previous import, without converting them again: 10\n"
    "  results of the previous import removed: 1\n";

constexpr std::string_view kEveryPartCounts =
    "The counts of the models:\n"
    "  models of version 0x0A: 0, in 0 files\n"
    "  models of version 0x0C: 0, in 0 files\n"
    "  meshes: 3, in 3 files\n"
    "  meshes with the prefix hid: 0, in 0 files\n"
    "  meshes marked R, or named mu_rgb_lights.jpg: 0, in 0 files\n"
    "  meshes named mu_rgb_lights.jpg: 0, in 0 files\n"
    "  meshes marked H: 0, in 0 files\n"
    "  meshes marked N: 0, in 0 files\n"
    "  meshes marked S: 0, in 0 files\n"
    "  meshes marked DC: 0, in 0 files\n"
    "  meshes marked DT: 0, in 0 files\n"
    "  triangles, the discarded ones included: 0, in 0 files\n"
    "  triangles discarded: 0, in 0 files\n"
    "  corners whose vertex and normal have different bones: 0, in 0 files\n"
    "  corners with an approximate normal: 0, in 0 files\n"
    "  roots after the first: 0, in 0 files\n"
    "  empty bones: 0, in 0 files\n"
    "  bones with an empty parent: 0, in 0 files\n"
    "  bones before their parent: 0, in 0 files\n"
    "  bytes after the last bone: 0, in 0 files\n"
    "  a count of an older index: 2, in 1 file\n"
    "  bits: 3, in 1 file\n"
    "  channels: 3, in 1 file\n"
    "  checksum: 3, in 1 file\n";

constexpr std::string_view kEveryPartEnded =
    "Refused and failed files:\n"
    "  Interface/Tga.OZJ: refused as the original game refuses it: the bytes after the prefix are not a "
    "JPEG\n"
    "  World2/TerrainHeight.OZB: failed: the file is cut\n"
    "  World64/TerrainHeight.OZB: failed: a failure kept in the index\n"
    "  Local/pet.bmd: failed: the file cannot be read\n"
    "  Effects/Unread.wav: failed: the file cannot be read\n";

constexpr std::string_view kEveryPartMessages =
    "Refusals, failures and warnings, by file:\n"
    "  Interface/Tga.OZJ: refused as the original game refuses it: the bytes after the prefix are not a "
    "JPEG\n"
    "  World1/TerrainHeight.OZB: warning: the header is not the one of a BMP\n"
    "  World2/TerrainHeight.OZB: failed: the file is cut\n"
    "  World43/TerrainHeight.OZB: warning: bytes after the heights\n"
    "  World43/TerrainHeight.OZB: warning: a single height\n"
    "  World56/TerrainHeight.OZB: warning: a warning kept in the index\n"
    "  World64/TerrainHeight.OZB: failed: a failure kept in the index\n"
    "  Gate.bmd: warning: the file has 7167 bytes, and the profile Gate has 7168\n"
    "  Local/Por/ItemSetOption_Por.bmd: warning: the checksum stored in the 4 last bytes is 0x00000000, and "
    "the one computed with the key 0xA2F1 is 0x659DDA96\n"
    "  Local/Spn/movereq_Spn.bmd: warning: the header has n = -1, and the profile movereq has the counts "
    "from 0 to 50\n"
    "  Local/pet.bmd: failed: the file cannot be read\n"
    "  Effects/Cut.wav: warning: the header is cut\n"
    "  Effects/Named.ogg: warning: the content is a WAV\n"
    "  Effects/OneBit.wav: warning: the format is another one\n"
    "  Effects/OneBit.wav: warning: the reading stops\n"
    "  Effects/Unread.wav: failed: the file cannot be read\n"
    "  Music/Opus.ogg: warning: the file is another Ogg\n"
    "  Sound/Text.wav: warning: the kind is not known\n";

TEST_CASE("[0008-CA-01] the whole report with something in every part is the same, byte by byte") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "37 files opened, 3 not opened, 1 links and other entries not followed\n",
        kEveryPartOutcomes,
        kEveryPartKept,
        kEveryPartCounts,
        "Warnings: 13, in 11 files.\n",
        kEveryPartMessages,
        "Files not opened, by extension:\n"
        "  without an extension: 1\n"
        "  txt: 2\n"
        "Links and other entries not followed:\n"
        "  Linked\n"
        "Results of the previous import removed:\n"
        "  models/old/gone.nxmodel\n",
        kHeightsImported,
        kHeightBitsAndWarnings,
        kNoAttributesReported,
        kNoGroundReported,
        kTablesFound,
        MissingOfTables(true),
        "The .bmd and .cws without a profile, the models aside: 2\n"
        "  Monster/Table.BMD\n"
        "  World78/CWScript78.cws\n",
        kAudioFound,
        "The cache has 1572864 bytes (1.5 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfEveryPart()) == expected);
}

TEST_CASE("[0008-CA-01] the summaries with something in every part are the same, byte by byte") {
    const InstallationImport imported = ImportOfEveryPart();
    const std::string summary = Joined({
        "muimport import: 37 files opened, 3 not opened, 1 links and other entries not followed\n",
        kEveryPartOutcomes,
        kEveryPartKept,
        kEveryPartCounts,
        kEveryPartEnded,
        "Warnings: 13, in 11 files. The whole report lists them.\n",
        kHeightsImported,
        kHeightBitsAndWarnings,
        kNoAttributesImported,
        kNoGroundImported,
        TableTitles(),
        kAudioFound,
        "The cache has 1572864 bytes (1.5 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 37 files opened, 3 not opened, 1 links and other entries not followed\n",
        kEveryPartOutcomes,
        kEveryPartCounts,
        kEveryPartEnded,
        "Warnings: 13, in 11 files.\n"
        "The heights of the maps, by mode:\n"
        "  8 bits, times 1.5: 2 converted, 1 failed\n"
        "  8 bits, times 3.0: 1 converted, 0 failed\n"
        "  24 bits: 1 converted, 1 failed, 1 with another outcome\n"
        "  in all: 4 converted, 2 failed, 1 with another outcome\n",
        kHeightBitsAndWarnings,
        kNoAttributesChecked,
        kNoGroundChecked,
        TableTitles(),
        kAudioFound,
        "The cache would have 1572864 bytes (1.5 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

TEST_CASE("[0008-CA-01] the report writes one byte, one record and one channel in the singular, and two "
          "differences in the plural") {
    InstallationImport imported;
    imported.check.entries = {
        Entry("Gate.bmd", CacheOutcome::Checked, {}, {"a difference", "another difference"}),
        Audio("Sound/Step.wav", WavCounts(1, 1, 1, 1, 1), {})};
    imported.check.tables = {{.entry = 0,
                              .check = {.size = 1,
                                        .quantities = {},
                                        .records = 1,
                                        .recordSize = std::nullopt,
                                        .storedChecksum = std::nullopt,
                                        .computedChecksum = std::nullopt,
                                        .warnings = {"a difference", "another difference"}}}};
    const std::string report = muimport::report::ImportReport(imported);
    CHECK(report.find("  Gate: Gate.bmd, 1 byte, 1 record, 2 differences:\n"
                      "    a difference\n"
                      "    another difference\n") != std::string::npos);
    CHECK(report.find("  WAV of PCM: 1 file\n"
                      "    1 bit per sample: 1 file\n") != std::string::npos);
    CHECK(report.find("The audio files, by channels:\n"
                      "  1 channel: 1 file\n") != std::string::npos);
}

// The attribute file of a map with `bytesPerCell` bytes for each cell, 1 or 2, which its size tells. The two
// sizes are written out, and not taken from the reader.
[[nodiscard]] CacheEntry AttributesEntry(std::string source, CacheOutcome outcome, std::uint64_t bytesPerCell,
                                         std::vector<std::string> messages) {
    CacheEntry entry = Entry(std::move(source), outcome, {}, std::move(messages));
    entry.sourceSize = bytesPerCell == 2 ? 131'076 : 65'540;
    return entry;
}

// The cells of a map that the client and the server let be walked on.
struct Walks {
    std::uint64_t client = 0;
    std::uint64_t server = 0;
};

// The converted attributes of a map, with the counts that the index keeps of them: without the ones of
// walking, the entry is of an importer of before them.
[[nodiscard]] CacheEntry ConvertedAttributes(std::string source, std::string result,
                                             std::uint64_t bytesPerCell, std::optional<Walks> walks,
                                             std::vector<std::string> messages) {
    CacheEntry entry =
        AttributesEntry(std::move(source), CacheOutcome::Converted, bytesPerCell, std::move(messages));
    entry.resultKind = CacheResultKind::CellField;
    entry.result = std::move(result);
    entry.resultSize = 1;
    entry.counts = {{.name = "bytes per cell", .value = bytesPerCell}};
    if (walks) {
        entry.counts.push_back({.name = "client walks", .value = walks->client});
        entry.counts.push_back({.name = "server walks", .value = walks->server});
    }
    return entry;
}

// An import with the attributes of maps of each case, in the order of the listing: a model with a warning and
// with counts named as the ones of the attributes, which a previous index kept; attributes of 1 byte per cell
// converted with a warning, kept, and failed; of 2 bytes kept, failed, kept with a warning, converted with
// two warnings, and kept with their failure; a file of another size, which failed; attributes that a previous
// index kept with another outcome; and two files of 1 byte in the same folder, whose numbers are not in the
// order of their paths, the second one with a warning. The attributes of the folder 34 kept with a warning
// have no count of walking, as an importer of before them left, and the ones kept of the folder 11 have more
// cells for the server than for the client, which only an index that came from outside says.
[[nodiscard]] InstallationImport ImportOfAttributes() {
    InstallationImport imported;
    imported.check.entries = {
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{.name = "bytes per cell", .value = 3},
                   {.name = "client walks", .value = 4},
                   {.name = "meshes", .value = 1},
                   {.name = "server walks", .value = 5}},
                  {"a name was written with %XX"}),
        ConvertedAttributes("World1/EncTerrain1.att", "attributes/world1/terrain1.nxcells", 1,
                            Walks{.client = 64'512, .server = 64'505}, {"1 cell has a high byte"}),
        ConvertedAttributes("World10/EncTerrain10.att", "attributes/world10/terrain10.nxcells", 1,
                            Walks{.client = 2, .server = 1}, {}),
        ConvertedAttributes("World11/EncTerrain11.att", "attributes/world11/terrain11.nxcells", 2,
                            Walks{.client = 5, .server = 6}, {}),
        AttributesEntry("World2/EncTerrain2.att", CacheOutcome::Failed, 1, {"the header is another one"}),
        AttributesEntry("World3/EncTerrain3.att", CacheOutcome::Failed, 2, {"a cell is not valid"}),
        ConvertedAttributes("World34/EncTerrain34.att", "attributes/world34/terrain34.nxcells", 2,
                            std::nullopt, {"a warning kept in the index"}),
        ConvertedAttributes("World34/EncTerrain341.att", "attributes/world34/terrain341.nxcells", 2,
                            Walks{.client = 1, .server = 0}, {"another map number", "another control cell"}),
        AttributesEntry("World34/EncTerrain342.att", CacheOutcome::Failed, 2,
                        {"a failure kept in the index"}),
        Entry("World7/EncTerrain7.att", CacheOutcome::Failed, {}, {"the file is cut"}),
        AttributesEntry("World8/EncTerrain8.att", CacheOutcome::OtherContent, 1, {}),
        ConvertedAttributes("World9/EncTerrain10.att", "attributes/world9/terrain10.nxcells", 1,
                            Walks{.client = 65'536, .server = 65'536}, {}),
        ConvertedAttributes("World9/EncTerrain9.att", "attributes/world9/terrain9.nxcells", 1,
                            Walks{.client = 0, .server = 0}, {"another map number"}),
    };
    imported.check.entries[9].sourceSize = 65'539;
    imported.check.notOpened = {{"att", 2}};
    imported.check.cacheSize = 1'048'576;
    imported.kept = {2, 3, 6, 8, 10};
    return imported;
}

constexpr std::string_view kAttributesOutcomes =
    "Outcomes, by extension:\n"
    "  att: 7 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 4 "
    "failed\n"
    "  bmd: 1 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  in all: 8 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 4 "
    "failed\n";

constexpr std::string_view kAttributesKept =
    "  converted in this import: 5\n"
    "  kept from the previous import, without converting them again: 5\n"
    "  results of the previous import removed: 0\n";

// The other counts of the models of ImportOfAttributes: the model has the counts named as the ones of the
// attributes, and the attributes are not among them.
constexpr std::string_view kModelCountsNamedAsTheirs = "  bytes per cell: 3, in 1 file\n"
                                                       "  client walks: 4, in 1 file\n"
                                                       "  server walks: 5, in 1 file\n";

constexpr std::string_view kAttributesEnded =
    "Refused and failed files:\n"
    "  World2/EncTerrain2.att: failed: the header is another one\n"
    "  World3/EncTerrain3.att: failed: a cell is not valid\n"
    "  World34/EncTerrain342.att: failed: a failure kept in the index\n"
    "  World7/EncTerrain7.att: failed: the file is cut\n";

// The totals of the attributes of ImportOfAttributes, which the summary of the import and its whole report
// show alike.
constexpr std::string_view kAttributesImported =
    "The attributes of the maps, by bytes per cell:\n"
    "  1 byte per cell: 3 converted in this import, 1 kept from the previous import, 1 failed, 1 with "
    "another outcome\n"
    "  2 bytes per cell: 1 converted in this import, 2 kept from the previous import, 2 failed\n"
    "  not known: 0 converted in this import, 0 kept from the previous import, 1 failed\n"
    "  in all: 4 converted in this import, 3 kept from the previous import, 4 failed, 1 with another "
    "outcome\n";

TEST_CASE("[0008-CA-09] the whole report shows the attributes by bytes per cell converted, kept and failed, "
          "each map by its numbers, with the cells that each side walks, and the warnings, and not among "
          "the counts of the models") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "13 files opened, 2 not opened, 0 links and other entries not followed\n",
        kAttributesOutcomes,
        kAttributesKept,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheirs,
        "Warnings: 6, in 5 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  Monster/Synthetic.bmd: warning: a name was written with %XX\n"
        "  World1/EncTerrain1.att: warning: 1 cell has a high byte\n"
        "  World2/EncTerrain2.att: failed: the header is another one\n"
        "  World3/EncTerrain3.att: failed: a cell is not valid\n"
        "  World34/EncTerrain34.att: warning: a warning kept in the index\n"
        "  World34/EncTerrain341.att: warning: another map number\n"
        "  World34/EncTerrain341.att: warning: another control cell\n"
        "  World34/EncTerrain342.att: failed: a failure kept in the index\n"
        "  World7/EncTerrain7.att: failed: the file is cut\n"
        "  World9/EncTerrain9.att: warning: another map number\n"
        "Files not opened, by extension:\n"
        "  att: 2\n"
        "Links and other entries not followed:\n"
        "  none\n"
        "Results of the previous import removed:\n"
        "  none\n",
        kNoHeightsImported,
        kAttributesImported,
        "The attributes of each map:\n"
        "  World1/EncTerrain1.att: converted in this import, 1 byte per cell, client walks: 64512 cells, "
        "server walks: 64505 cells, only the client walks: 7 cells\n"
        "  World2/EncTerrain2.att: failed, 1 byte per cell\n"
        "  World3/EncTerrain3.att: failed, 2 bytes per cell\n"
        "  World7/EncTerrain7.att: failed\n"
        "  World8/EncTerrain8.att: with another outcome, 1 byte per cell\n"
        "  World9/EncTerrain9.att: converted in this import, 1 byte per cell, client walks: 0 cells, server "
        "walks: 0 cells, only the client walks: 0 cells\n"
        "  World9/EncTerrain10.att: converted in this import, 1 byte per cell, client walks: 65536 cells, "
        "server walks: 65536 cells, only the client walks: 0 cells\n"
        "  World10/EncTerrain10.att: kept from the previous import, 1 byte per cell, client walks: 2 cells, "
        "server walks: 1 cell, only the client walks: 1 cell\n"
        "  World11/EncTerrain11.att: kept from the previous import, 2 bytes per cell, client walks: 5 cells, "
        "server walks: 6 cells\n"
        "  World34/EncTerrain34.att: kept from the previous import, 2 bytes per cell\n"
        "  World34/EncTerrain341.att: converted in this import, 2 bytes per cell, client walks: 1 cell, "
        "server walks: 0 cells, only the client walks: 1 cell\n"
        "  World34/EncTerrain342.att: failed, 2 bytes per cell\n"
        "The warnings of the attributes of the maps, by file:\n"
        "  World1/EncTerrain1.att: warning: 1 cell has a high byte\n"
        "  World34/EncTerrain34.att: warning: a warning kept in the index\n"
        "  World34/EncTerrain341.att: warning: another map number\n"
        "  World34/EncTerrain341.att: warning: another control cell\n"
        "  World9/EncTerrain9.att: warning: another map number\n",
        kNoGroundReported,
        NoTables({}, true),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfAttributes()) == expected);
}

TEST_CASE("[0008-CA-09] the summary of an import shows the totals of the attributes, and the one of a check "
          "the same without kept attributes") {
    const InstallationImport imported = ImportOfAttributes();
    const std::string summary = Joined({
        "muimport import: 13 files opened, 2 not opened, 0 links and other entries not followed\n",
        kAttributesOutcomes,
        kAttributesKept,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheirs,
        kAttributesEnded,
        "Warnings: 6, in 5 files. The whole report lists them.\n",
        kNoHeightsImported,
        kAttributesImported,
        kNoGroundImported,
        NoTables({}, false),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 13 files opened, 2 not opened, 0 links and other entries not followed\n",
        kAttributesOutcomes,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheirs,
        kAttributesEnded,
        "Warnings: 6, in 5 files.\n",
        kNoHeightsChecked,
        "The attributes of the maps, by bytes per cell:\n"
        "  1 byte per cell: 4 converted, 1 failed, 1 with another outcome\n"
        "  2 bytes per cell: 3 converted, 2 failed\n"
        "  not known: 0 converted, 1 failed\n"
        "  in all: 7 converted, 4 failed, 1 with another outcome\n",
        kNoGroundChecked,
        NoTables({}, false),
        kNoAudio,
        "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

TEST_CASE("[0008-CA-09] the report and the summaries of an installation without any .att show the part with "
          "nothing in it") {
    InstallationImport imported;
    imported.check.entries = {Entry("World1/Text.bmd", CacheOutcome::OtherContent, {}, {})};
    CHECK(muimport::report::ImportReport(imported).find(
              Joined({kNoHeightsImported, kNoAttributesReported, kNoGroundReported,
                      NoTables({"World1/Text.bmd"}, true)})) != std::string::npos);
    CHECK(muimport::report::ImportSummary(imported).find(
              Joined({kNoHeightsImported, kNoAttributesImported, kNoGroundImported,
                      NoTables({"World1/Text.bmd"}, false)})) != std::string::npos);
    CHECK(muimport::report::CheckSummary(imported.check)
              .find(Joined({kNoHeightsChecked, kNoAttributesChecked, kNoGroundChecked,
                            NoTables({"World1/Text.bmd"}, false)})) != std::string::npos);
}

TEST_CASE(
    "[0008-CA-09] two files with the same numbers, which were not read, have a line each, with the path "
    "of each one") {
    InstallationImport imported;
    imported.check.entries = {
        Entry("World1/EncTerrain1.att", CacheOutcome::Failed, {}, {"the same name in the cache"}),
        Entry("world1/encterrain1.ATT", CacheOutcome::Failed, {}, {"the same name in the cache"})};
    CHECK(muimport::report::ImportReport(imported).find(
              "  not known: 0 converted in this import, 0 kept from the previous import, 2 failed\n"
              "  in all: 0 converted in this import, 0 kept from the previous import, 2 failed\n"
              "The attributes of each map:\n"
              "  World1/EncTerrain1.att: failed\n"
              "  world1/encterrain1.ATT: failed\n"
              "The warnings of the attributes of the maps, by file:\n"
              "  none\n") != std::string::npos);
}

// The converted ground of a map, with the counts that the index keeps of it.
[[nodiscard]] CacheEntry ConvertedGround(std::string source, std::string result,
                                         std::vector<CacheCount> counts, std::vector<std::string> messages) {
    return Converted(std::move(source), CacheResultKind::TileField, std::move(result), std::move(counts),
                     std::move(messages));
}

// An import with the ground of maps of each case, in the order of the listing: a model with counts named as
// the ones of the ground, which a previous index kept; a ground converted with a warning, with every kind of
// count; one kept, whose cells have no upper texture; one that failed, and one kept with its failure; one
// that a previous index kept with another outcome; and one kept with two warnings whose index has only one of
// its counts, which only an index that came from outside does. The .map of the folder 8 has another number,
// so it is not of a map, and its count is among the ones of the models.
[[nodiscard]] InstallationImport ImportOfGround() {
    InstallationImport imported;
    imported.check.entries = {
        Converted("Monster/Synthetic.bmd", CacheResultKind::Model, "models/monster/synthetic.nxmodel",
                  {{.name = "lower texture 000", .value = 3},
                   {.name = "meshes", .value = 1},
                   {.name = "mixed cells", .value = 4},
                   {.name = "upper texture 255", .value = 5}},
                  {}),
        ConvertedGround("World1/EncTerrain1.map", "ground/world1.nxtiles",
                        {{.name = "lower texture 000", .value = 53'106},
                         {.name = "lower texture 005", .value = 12'429},
                         {.name = "lower texture 030", .value = 1},
                         {.name = "mixed cells", .value = 20'170},
                         {.name = "upper texture 013", .value = 21'751},
                         {.name = "upper texture 255", .value = 43'785}},
                        {"1 cell has another texture"}),
        ConvertedGround("World10/EncTerrain10.map", "ground/world10.nxtiles",
                        {{.name = "lower texture 255", .value = 65'536},
                         {.name = "mixed cells", .value = 0},
                         {.name = "upper texture 255", .value = 65'536}},
                        {}),
        Entry("World2/EncTerrain2.map", CacheOutcome::Failed, {}, {"the file is cut"}),
        Entry("World3/EncTerrain3.map", CacheOutcome::Failed, {}, {"a failure kept in the index"}),
        Entry("World4/EncTerrain4.map", CacheOutcome::OtherContent, {}, {}),
        ConvertedGround("World5/EncTerrain5.map", "ground/world5.nxtiles",
                        {{.name = "mixed cells", .value = 1}}, {"another version", "another texture"}),
        ConvertedGround("World8/EncTerrain5.map", "ground/world8.nxtiles",
                        {{.name = "mixed cells", .value = 7}}, {"a warning that is not of a map"}),
    };
    imported.check.notOpened = {{"map", 2}};
    imported.check.cacheSize = 1'048'576;
    imported.kept = {2, 4, 5, 6};
    return imported;
}

constexpr std::string_view kGroundOutcomes =
    "Outcomes, by extension:\n"
    "  bmd: 1 converted, 0 checked, 0 another content, 0 refused as the original game refuses them, 0 "
    "failed\n"
    "  map: 4 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 2 "
    "failed\n"
    "  in all: 5 converted, 0 checked, 1 another content, 0 refused as the original game refuses them, 2 "
    "failed\n";

constexpr std::string_view kGroundKept = "  converted in this import: 3\n"
                                         "  kept from the previous import, without converting them again: 4\n"
                                         "  results of the previous import removed: 0\n";

// The other counts of the models of ImportOfGround: the ones of the model and of the .map that is not of a
// map, and none of the ground of a map.
constexpr std::string_view kModelCountsNamedAsTheGround = "  lower texture 000: 3, in 1 file\n"
                                                          "  mixed cells: 11, in 2 files\n"
                                                          "  upper texture 255: 5, in 1 file\n";

constexpr std::string_view kGroundImported =
    "The ground of the maps:\n"
    "  in all: 1 converted in this import, 2 kept from the previous import, 2 failed, 1 with another "
    "outcome\n";

TEST_CASE("[0010-CA-12] the whole report shows the ground converted, kept and failed, each map by its "
          "number, with the cells of each texture in the two layers and the ones where they mix, and the "
          "warnings, and not among the counts of the models") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 3\n"
        "8 files opened, 2 not opened, 0 links and other entries not followed\n",
        kGroundOutcomes,
        kGroundKept,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheGround,
        "Warnings: 4, in 3 files.\n"
        "Refusals, failures and warnings, by file:\n"
        "  World1/EncTerrain1.map: warning: 1 cell has another texture\n"
        "  World2/EncTerrain2.map: failed: the file is cut\n"
        "  World3/EncTerrain3.map: failed: a failure kept in the index\n"
        "  World5/EncTerrain5.map: warning: another version\n"
        "  World5/EncTerrain5.map: warning: another texture\n"
        "  World8/EncTerrain5.map: warning: a warning that is not of a map\n"
        "Files not opened, by extension:\n"
        "  map: 2\n"
        "Links and other entries not followed:\n"
        "  none\n"
        "Results of the previous import removed:\n"
        "  none\n",
        kNoHeightsImported,
        kNoAttributesReported,
        kGroundImported,
        "The ground of each map, with the cells of each texture:\n"
        "  World1/EncTerrain1.map: converted in this import, the two textures mix in 20170 cells\n"
        "    lower layer: texture 0: 53106 cells, texture 5: 12429 cells, texture 30: 1 cell\n"
        "    upper layer: texture 13: 21751 cells, none: 43785 cells\n"
        "  World2/EncTerrain2.map: failed\n"
        "  World3/EncTerrain3.map: failed\n"
        "  World4/EncTerrain4.map: with another outcome\n"
        "  World5/EncTerrain5.map: kept from the previous import, the two textures mix in 1 cell\n"
        "  World10/EncTerrain10.map: kept from the previous import, the two textures mix in 0 cells\n"
        "    lower layer: texture 255: 65536 cells\n"
        "    upper layer: none: 65536 cells\n"
        "The warnings of the ground of the maps, by file:\n"
        "  World1/EncTerrain1.map: warning: 1 cell has another texture\n"
        "  World5/EncTerrain5.map: warning: another version\n"
        "  World5/EncTerrain5.map: warning: another texture\n",
        NoTables({}, true),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportReport(ImportOfGround()) == expected);
}

TEST_CASE("[0010-CA-12] the summary of an import shows the totals of the ground, and the one of a check the "
          "same without kept ground") {
    constexpr std::string_view kGroundEnded =
        "Refused and failed files:\n"
        "  World2/EncTerrain2.map: failed: the file is cut\n"
        "  World3/EncTerrain3.map: failed: a failure kept in the index\n";
    const InstallationImport imported = ImportOfGround();
    const std::string summary = Joined({
        "muimport import: 8 files opened, 2 not opened, 0 links and other entries not followed\n",
        kGroundOutcomes,
        kGroundKept,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheGround,
        kGroundEnded,
        "Warnings: 4, in 3 files. The whole report lists them.\n",
        kNoHeightsImported,
        kNoAttributesImported,
        kGroundImported,
        NoTables({}, false),
        kNoAudio,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 8 files opened, 2 not opened, 0 links and other entries not followed\n",
        kGroundOutcomes,
        kCountsOfOneMesh,
        kModelCountsNamedAsTheGround,
        kGroundEnded,
        "Warnings: 4, in 3 files.\n",
        kNoHeightsChecked,
        kNoAttributesChecked,
        "The ground of the maps:\n"
        "  in all: 3 converted, 2 failed, 1 with another outcome\n",
        NoTables({}, false),
        kNoAudio,
        "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

} // namespace
