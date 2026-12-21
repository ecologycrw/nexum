// The report of the commands (CA-12 of slice 3), text by text: the summary of the check and of the import,
// and the whole report of the import, with each outcome by extension, the files kept, the counts of the
// models, each refusal, failure and warning with its file, those of the kept files included, the files not
// opened, the entries not followed and the results removed.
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
        "  models/old/gone.nxmodel\n"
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
        "Warnings: 3, in 3 files. The whole report lists them.\n"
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
        "Warnings: 3, in 3 files.\n"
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
    CHECK(report.ends_with("  bytes after the last bone: 0, in 0 files\n"
                           "Warnings: 0, in 0 files.\n"
                           "Refusals, failures and warnings, by file:\n"
                           "  none\n"
                           "Files not opened, by extension:\n"
                           "  none\n"
                           "Links and other entries not followed:\n"
                           "  none\n"
                           "Results of the previous import removed:\n"
                           "  none\n"
                           "The cache has 0 bytes (0.0 MiB).\n"));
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

} // namespace
