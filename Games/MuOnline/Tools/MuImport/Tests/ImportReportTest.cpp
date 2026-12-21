// The report of the commands (CA-12 of slice 3), text by text: the summary of the check and of the import,
// and the whole report of the import, with each outcome by extension, the files kept, the counts of the
// models, each refusal, failure and warning with its file, those of the kept files included, the files not
// opened, the entries not followed and the results removed; and the part of the heights of the maps (CA-06 of
// slice 7), by mode, with the kept and the failed ones, their bits per cell and their warnings.
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/Report/ImportReport.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

namespace {

using muimport::app::InstallationCheck;
using muimport::app::InstallationImport;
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

[[nodiscard]] std::string Joined(std::initializer_list<std::string_view> parts) {
    std::string text;
    for (const std::string_view part : parts) {
        text += part;
    }
    return text;
}

TEST_CASE(
    "[0003-CA-12] the whole report of an import shows each outcome, count and message, those of the kept "
    "files included") {
    const std::string expected = Joined({
        "The report of muimport import, with the conversion version 2\n"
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
        "The cache would have 1572864 bytes (1.5 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(CheckOfEveryOutcome()) == expected);
}

TEST_CASE("[0003-CA-12] the report of an import without files says none in each list") {
    const std::string report = muimport::report::ImportReport(InstallationImport{});
    CHECK(report.starts_with("The report of muimport import, with the conversion version 2\n"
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
                                   kNoHeightsImported, "The cache has 0 bytes (0.0 MiB).\n"})));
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

// The counts of the models of ImportOfHeights: the model has the count named "bits", and the heights are not
// among them.
constexpr std::string_view kCountsWithoutHeights =
    "The counts of the models:\n"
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
    "  bytes after the last bone: 0, in 0 files\n"
    "  bits: 3, in 1 file\n";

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
        "The report of muimport import, with the conversion version 2\n"
        "8 files opened, 1 not opened, 0 links and other entries not followed\n",
        kHeightsOutcomes,
        "  converted in this import: 3\n"
        "  kept from the previous import, without converting them again: 4\n"
        "  results of the previous import removed: 0\n",
        kCountsWithoutHeights,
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
        kCountsWithoutHeights,
        kHeightsEnded,
        "Warnings: 4, in 3 files. The whole report lists them.\n",
        kHeightsImported,
        kHeightBitsAndWarnings,
        "The cache has 1048576 bytes (1.0 MiB).\n",
    });
    CHECK(muimport::report::ImportSummary(imported) == summary);

    const std::string checked = Joined({
        "muimport check: 8 files opened, 1 not opened, 0 links and other entries not followed\n",
        kHeightsOutcomes,
        kCountsWithoutHeights,
        kHeightsEnded,
        "Warnings: 4, in 3 files.\n"
        "The heights of the maps, by mode:\n"
        "  8 bits, times 1.5: 2 converted, 1 failed\n"
        "  8 bits, times 3.0: 1 converted, 0 failed\n"
        "  24 bits: 1 converted, 1 failed, 1 with another outcome\n"
        "  in all: 4 converted, 2 failed, 1 with another outcome\n",
        kHeightBitsAndWarnings,
        "The cache would have 1048576 bytes (1.0 MiB). Nothing was written.\n",
    });
    CHECK(muimport::report::CheckSummary(imported.check) == checked);
}

} // namespace
