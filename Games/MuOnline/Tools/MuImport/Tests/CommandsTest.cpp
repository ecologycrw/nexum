// The commands of muimport as the program runs them (CA-12 of slice 3), in synthetic installations of content
// of the Nexum's own: the summary in the output, the whole report in the cache, the same in two caches made
// from nothing and complete for the kept files, and the exit codes: 0 when no file failed, a refusal of the
// original game included; 1 when a file failed, a model of version 0x0E included, when the command did not
// finish and when the installation changed while it ran; and 2 for a wrong command line. And the heights of
// the maps (CA-06 of slice 7): a height that fails ends the check and the import with 1, a warning does not,
// and the written report shows the part of the heights, byte by byte. And a data table different from its
// profile is a warning, which does not change the exit code (CA-07 of slice 7), and the written report shows
// the part of the tables, byte by byte, the same after a second import (CA-08 of slice 7). And the warnings
// of the audio files do not change the exit code, and the written report shows their part, byte by byte, the
// same after a second import (CA-09 of slice 7). And attributes of a map that fail end the check and the
// import with 1, and a warning of theirs does not (CA-08 of slice 8), and the written report shows their
// part, byte by byte, also after a second import, and after one over a cache of before the counts of walking
// (CA-09 of slice 8). And the same with the ground of the maps (CA-12 of slice 10): one that fails ends the
// commands with 1, without stopping the others, and its warnings do not.
#include <cstddef>
#include <filesystem>
#include <functional>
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
#include "MissingTables.hpp"
#include "MuImport/App/Commands.hpp"
#include "MuImport/App/Installation.hpp"
#include "MuImport/App/InstallationCheck.hpp"
#include "MuImport/App/InstallationImport.hpp"
#include "MuImport/App/Options.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "MuImport/Output/CacheFolder.hpp"
#include "MuImport/Report/ImportReport.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "SyntheticModel.hpp"
#include "TableFiles.hpp"

namespace {

namespace fs = std::filesystem;

using Bytes = std::vector<std::byte>;
using muimport::app::kExitFailed;
using muimport::app::kExitFinished;
using muimport::app::kExitUsageError;
using muimport::tests::FileContent;
using muimport::tests::FolderSnapshot;
using muimport::tests::FreshFolder;
using muimport::tests::KnowledgeCenterTgaTexture;
using muimport::tests::WriteInstallationFile;

constexpr std::string_view kStartLine = "The fingerprint of the installation at the start: ";
constexpr std::string_view kRefusalLine =
    "  Interface/Tga.OZJ: refused as the original game refuses it: the bytes "
    "after the prefix are not a JPEG: they start with 00 00, and a JPEG "
    "starts with FF D8\n";

// What a command wrote. When `atStart` is given, it runs once, as the fingerprint of the start is written: so
// a test changes the installation while the command runs.
class KeptOutput final : public muimport::app::CommandOutput {
public:
    std::string output;
    std::string errors;
    std::function<void()> atStart;

    void WriteOutput(std::string_view text) override {
        output += text;
        if (atStart && text.starts_with(kStartLine)) {
            const std::function<void()> action = std::exchange(atStart, nullptr);
            action();
        }
    }

    void WriteError(std::string_view text) override { errors += text; }
};

struct Ran {
    int exitCode = -1;
    std::string output;
    std::string errors;
};

[[nodiscard]] Ran Run(const std::vector<std::string>& arguments, std::function<void()> atStart = nullptr) {
    std::vector<std::string_view> views{"muimport"};
    views.insert(views.end(), arguments.begin(), arguments.end());
    KeptOutput output;
    output.atStart = std::move(atStart);
    const int exitCode = muimport::app::RunCommand(views, output);
    return Ran{.exitCode = exitCode, .output = std::move(output.output), .errors = std::move(output.errors)};
}

// An installation with a model, a texture, a texture that the original game refuses too, a .bmd of another
// content and a file that is not opened, and the place of its cache.
struct Scene {
    fs::path root;
    fs::path data;
    fs::path cache;
};

[[nodiscard]] Scene MakeScene(std::string_view name) {
    const fs::path root = FreshFolder(name);
    Scene scene{.root = root, .data = root / "Data", .cache = root / "Cache"};
    WriteInstallationFile(scene.data, "Monster/Synthetic.bmd",
                          muimport::tests::MapCipherModelFile(muimport::tests::SyntheticModelBody()));
    WriteInstallationFile(scene.data, "Interface/Two.OZT", KnowledgeCenterTgaTexture());
    Bytes refused(muimport::formats::kJpegTexturePrefixSize, std::byte{0});
    const Bytes tga = KnowledgeCenterTgaTexture();
    refused.insert(refused.end(), tga.begin(), tga.end());
    WriteInstallationFile(scene.data, "Interface/Tga.OZJ", refused);
    WriteInstallationFile(scene.data, "Monster/Table.BMD", Bytes{std::byte{'T'}, std::byte{'A'}});
    WriteInstallationFile(scene.data, "readme.txt", Bytes{std::byte{1}});
    return scene;
}

[[nodiscard]] Ran Check(const Scene& scene, std::function<void()> atStart = nullptr) {
    return Run({"check", "--data", scene.data.string()}, std::move(atStart));
}

[[nodiscard]] Ran Import(const Scene& scene, const fs::path& cache, std::function<void()> atStart = nullptr) {
    return Run({"import", "--data", scene.data.string(), "--cache", cache.string()}, std::move(atStart));
}

[[nodiscard]] std::string ReportIn(const fs::path& cache) {
    const Bytes bytes = FileContent(cache / muimport::output::kImportReportName);
    std::string text;
    for (const std::byte unit : bytes) {
        text.push_back(static_cast<char>(unit));
    }
    return text;
}

// The import of the scene into `cache` without the command, as the command runs it.
[[nodiscard]] muimport::app::InstallationImport ImportedInto(const Scene& scene, const fs::path& cache) {
    auto folder = muimport::output::CacheFolder::Check(scene.data, cache);
    REQUIRE(folder.has_value());
    REQUIRE(folder->Create().has_value());
    const auto listing = muimport::app::ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    auto imported = muimport::app::ImportInstallation(scene.data, *listing, *folder);
    REQUIRE_MESSAGE(imported.has_value(), (imported ? std::string{} : imported.error().message));
    return std::move(*imported);
}

void WriteOldModel(const Scene& scene) {
    WriteInstallationFile(scene.data, "Old.bmd",
                          Bytes{std::byte{'B'}, std::byte{'M'}, std::byte{'D'}, std::byte{0x0E}});
}

// A file added to the installation, as if the game were updated while the command ran.
void ChangeInstallation(const Scene& scene) {
    WriteInstallationFile(scene.data, "Added.txt", Bytes{std::byte{2}});
}

constexpr std::string_view kChangedError = "muimport: the installation changed while the command ran: its "
                                           "fingerprint at the end is not the one at the start\n";

TEST_CASE("[0003-CA-12] the check and the import end with 0 when no file failed, a refusal of the original "
          "game included") {
    const Scene scene = MakeScene("commands_finish");
    const auto listing = muimport::app::ListInstallation(scene.data);
    REQUIRE(listing.has_value());
    const auto check = muimport::app::CheckInstallation(scene.data, *listing);
    REQUIRE(check.has_value());

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFinished);
    CHECK(checked.errors.empty());
    CHECK(checked.output.starts_with(kStartLine));
    CHECK(checked.output.find(muimport::report::CheckSummary(*check)) != std::string::npos);
    CHECK(checked.output.find(kRefusalLine) != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFinished);
    CHECK(imported.errors.empty());
    CHECK(imported.output.find("The whole report is import-report.txt, in the cache.\n") !=
          std::string::npos);
    CHECK(imported.output.find("The fingerprint of the installation at the end: ") != std::string::npos);
}

TEST_CASE("[0003-CA-12] the import writes the whole report in the cache, and its summary in the output") {
    const Scene scene = MakeScene("commands_report");
    REQUIRE(Import(scene, scene.cache).exitCode == kExitFinished);
    const muimport::app::InstallationImport same = ImportedInto(scene, scene.root / "Same");

    CHECK(ReportIn(scene.cache) == muimport::report::ImportReport(same));
    CHECK(ReportIn(scene.cache).find(kRefusalLine) != std::string::npos);
    // The fingerprint is shown only in the output, never in the report.
    CHECK(ReportIn(scene.cache).find("fingerprint") == std::string::npos);

    SUBCASE("the same in a second cache made from nothing, byte by byte") {
        const fs::path other = scene.root / "Other";
        REQUIRE(Import(scene, other).exitCode == kExitFinished);
        CHECK(FileContent(other / muimport::output::kImportReportName) ==
              FileContent(scene.cache / muimport::output::kImportReportName));
    }
    SUBCASE("a file in the place of the report is replaced") {
        WriteInstallationFile(scene.cache, muimport::output::kImportReportName, Bytes{std::byte{'X'}});
        REQUIRE(Import(scene, scene.cache).exitCode == kExitFinished);
        CHECK(ReportIn(scene.cache).starts_with("The report of muimport import"));
    }
}

TEST_CASE("[0003-CA-12] a second import reports the kept files, with the messages that the index kept") {
    const Scene scene = MakeScene("commands_kept");
    REQUIRE(Import(scene, scene.cache).exitCode == kExitFinished);
    const fs::path same = scene.root / "Same";
    static_cast<void>(ImportedInto(scene, same));

    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFinished);
    const muimport::app::InstallationImport sameAgain = ImportedInto(scene, same);
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(sameAgain));
    CHECK(report.find("  converted in this import: 0\n"
                      "  kept from the previous import, without converting them again: 4\n") !=
          std::string::npos);
    // The refused texture was kept, and its reason came from the index.
    CHECK(report.find(kRefusalLine) != std::string::npos);
    // The counts of the kept model came from the index too.
    CHECK(report.find("  meshes: 1, in 1 file\n") != std::string::npos);
    CHECK(again.output.find("  kept from the previous import, without converting them again: 4\n") !=
          std::string::npos);
}

TEST_CASE("[0003-CA-12] a file that fails, a model of version 0x0E included, ends the check and the import "
          "with 1") {
    const Scene scene = MakeScene("commands_failed");
    WriteOldModel(scene);
    const std::string failure =
        "  Old.bmd: failed: the model has the version 0x0E, which exists in the original "
        "game but the Nexum does not read yet (ADR 0045)\n";

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.errors.empty());
    CHECK(checked.output.find(failure) != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors.empty());
    // The import finished: its index and its report are written, and the report shows the failure.
    CHECK(fs::exists(scene.cache / muimport::output::kCacheIndexName));
    CHECK(ReportIn(scene.cache).find(failure) != std::string::npos);
}

TEST_CASE("[0003-CA-12] an installation that changes while the command runs ends it with 1") {
    const Scene scene = MakeScene("commands_changed");

    const Ran checked = Check(scene, [&scene] { ChangeInstallation(scene); });
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.errors == kChangedError);

    fs::remove(scene.data / "Added.txt");
    const Ran imported = Import(scene, scene.cache, [&scene] { ChangeInstallation(scene); });
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors == kChangedError);

    // Without a change, the same commands end with 0.
    fs::remove(scene.data / "Added.txt");
    CHECK(Check(scene).exitCode == kExitFinished);
    CHECK(Import(scene, scene.cache).exitCode == kExitFinished);
}

TEST_CASE("[0003-CA-12] an import that does not finish ends with 1, without a report") {
    const Scene scene = MakeScene("commands_unfinished");
    const Bytes garbage{std::byte{'X'}, std::byte{'Y'}};
    WriteInstallationFile(scene.cache, muimport::output::kCacheIndexName, garbage);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors ==
          "muimport: the import did not finish, and the index of the cache was not written: "
          "the index of the cache is not valid: " +
              nexum::assets::ParseCacheIndex(garbage).error().message +
              "; to start the cache again, delete its folder or choose another one\n");
    CHECK_FALSE(fs::exists(scene.cache / muimport::output::kImportReportName));
}

TEST_CASE("[0003-CA-12] a report that cannot be written ends the import with 1, after its index") {
    const Scene scene = MakeScene("commands_report_folder");
    fs::create_directories(scene.cache / muimport::output::kImportReportName);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors ==
          "muimport: the report of the import could not be written in the cache: the report "
          "of the import is a folder, and the importer removes only files\n");
    CHECK(imported.output.find("The whole report is") == std::string::npos);
    CHECK(fs::exists(scene.cache / muimport::output::kCacheIndexName));
}

TEST_CASE("[0003-CA-12] a wrong command line ends with 2, before anything is read or written") {
    const Scene scene = MakeScene("commands_usage");
    const std::string data = scene.data.string();
    const std::string usage(muimport::app::kUsage);
    struct Case {
        std::vector<std::string> arguments;
        std::string reason;
    };
    const std::vector<Case> cases{
        {{}, "muimport needs a command"},
        {{"convert", "--data", data}, "unknown command 'convert'"},
        {{"check"}, "--data is missing: check needs the folder of the installation"},
        {{"import", "--data", data}, "--cache is missing: import needs the folder of the cache"},
        {{"check", "--data", data, "--cache", (scene.root / "Cache").string()},
         "unknown option '--cache' for check"},
    };
    const auto before = FolderSnapshot(scene.root);
    for (const Case& wrong : cases) {
        CAPTURE(wrong.reason);
        const Ran ran = Run(wrong.arguments);
        CHECK(ran.exitCode == kExitUsageError);
        CHECK(ran.output.empty());
        CHECK(ran.errors == "muimport: " + wrong.reason + "\n" + usage);
    }

    struct Folder {
        std::vector<std::string> arguments;
        std::string error;
    };
    const std::vector<Folder> folders{
        {{"check", "--data", (scene.root / "Missing").string()},
         "muimport: the folder of the installation does not exist\n"},
        {{"import", "--data", data, "--cache", (scene.data / "Cache").string()},
         "muimport: the cache is the folder of the installation or is inside it, and the importer never "
         "writes in the installation\n"},
        {{"import", "--data", data, "--cache", scene.root.string()},
         "muimport: the cache holds the folder of the installation, and the importer never writes in the "
         "installation\n"},
    };
    for (const Folder& wrong : folders) {
        CAPTURE(wrong.error);
        const Ran ran = Run(wrong.arguments);
        CHECK(ran.exitCode == kExitUsageError);
        CHECK(ran.output.empty());
        CHECK(ran.errors == wrong.error);
    }
    CHECK(FolderSnapshot(scene.root) == before);
}

// The warning of the header of the synthetic height files of the knowledge center, whose bytes 4 and 5 are 0.
constexpr std::string_view kNotBmpWarning =
    "warning: the header is not the one of a BMP: the bytes 4 and 5 are "
    "not \"BM\", and the folder alone decides how the file is read\n";

// The scene with the heights of maps of each mode, with the synthetic files of the knowledge center: in the
// folders of 8 bits times 1.5, heights with one value only and, when `withCut`, heights of a single byte,
// which fail; and an .OZB that is not opened.
[[nodiscard]] Scene MakeHeightScene(std::string_view name, bool withCut) {
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "World1/TerrainHeight.OZB", muimport::tests::EightBitVectorFile());
    WriteInstallationFile(scene.data, "World11/TerrainHeight.OZB",
                          muimport::tests::PrefixedFile(muimport::tests::kEightBitSize));
    if (withCut) {
        WriteInstallationFile(scene.data, "World2/TerrainHeight.OZB", Bytes{std::byte{1}});
    }
    WriteInstallationFile(scene.data, "World43/TerrainHeight.OZB",
                          muimport::tests::TwentyFourBitVectorFile());
    WriteInstallationFile(scene.data, "World56/TerrainHeight.OZB", muimport::tests::EightBitVectorFile());
    WriteInstallationFile(scene.data, "World1/Other.OZB", Bytes{std::byte{1}});
    return scene;
}

// The start of the part of the attributes, which comes after the part of the heights, the start of the part
// of the ground, which comes after the attributes, and the start of the part of the tables, which comes after
// the ground.
constexpr std::string_view kAttributesStart = "The attributes of the maps, by bytes per cell:\n";
constexpr std::string_view kGroundStart = "The ground of the maps:\n";
constexpr std::string_view kTablesStart = "The data tables, by profile and language: ";

constexpr std::string_view kCutFailure = "  World2/TerrainHeight.OZB: failed: the file has 1 byte, and a "
                                         "height file of 8 bits needs at least 66620: "
                                         "1084 before the heights and 1 for each of the 65536 cells\n";

// The bits per cell and the warnings of the heights of the scene, which the check and the import show alike.
[[nodiscard]] std::string HeightBitsAndWarnings() {
    return std::string("The heights of the maps, by bits per cell:\n"
                       "  8 bits: 3 files\n"
                       "  24 bits: 1 file\n"
                       "The warnings of the heights of the maps, by file:\n") +
           "  World1/TerrainHeight.OZB: " + std::string(kNotBmpWarning) +
           "  World11/TerrainHeight.OZB: " + std::string(kNotBmpWarning) +
           "  World11/TerrainHeight.OZB: warning: every one of the 65536 cells has the height 0\n" +
           "  World43/TerrainHeight.OZB: " + std::string(kNotBmpWarning) +
           "  World56/TerrainHeight.OZB: " + std::string(kNotBmpWarning);
}

TEST_CASE("[0007-CA-06] a height that fails ends the check and the import with 1, and the written report "
          "shows the heights of each mode, byte by byte") {
    const Scene scene = MakeHeightScene("commands_heights", true);

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.errors.empty());
    CHECK(checked.output.find(kCutFailure) != std::string::npos);
    CHECK(checked.output.find("The heights of the maps, by mode:\n"
                              "  8 bits, times 1.5: 2 converted, 1 failed\n"
                              "  8 bits, times 3.0: 1 converted, 0 failed\n"
                              "  24 bits: 1 converted, 0 failed\n"
                              "  in all: 4 converted, 1 failed\n" +
                              HeightBitsAndWarnings() + std::string(kAttributesStart)) != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors.empty());
    const std::string heights =
        "The heights of the maps, by mode:\n"
        "  8 bits, times 1.5: 2 converted in this import, 0 kept from the previous import, 1 failed\n"
        "  8 bits, times 3.0: 1 converted in this import, 0 kept from the previous import, 0 failed\n"
        "  24 bits: 1 converted in this import, 0 kept from the previous import, 0 failed\n"
        "  in all: 4 converted in this import, 0 kept from the previous import, 1 failed\n" +
        HeightBitsAndWarnings() + std::string(kAttributesStart);
    // The import finished, with its index and its report, which has the same bytes as the report of the same
    // import into a cache made from nothing.
    CHECK(fs::exists(scene.cache / muimport::output::kCacheIndexName));
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(ImportedInto(scene, scene.root / "Same")));
    CHECK(report.find("Results of the previous import removed:\n  none\n" + heights) != std::string::npos);
    CHECK(report.find(kCutFailure) != std::string::npos);
    // The bits of the heights are not among the counts of the models.
    CHECK(report.find("  bits: ") == std::string::npos);
    CHECK(imported.output.find(kCutFailure) != std::string::npos);
    CHECK(imported.output.find(" The whole report lists them.\n" + heights) != std::string::npos);

    // The second import keeps every height, the failed one included, which still fails it.
    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFailed);
    const std::string kept =
        "The heights of the maps, by mode:\n"
        "  8 bits, times 1.5: 0 converted in this import, 2 kept from the previous import, 1 failed\n"
        "  8 bits, times 3.0: 0 converted in this import, 1 kept from the previous import, 0 failed\n"
        "  24 bits: 0 converted in this import, 1 kept from the previous import, 0 failed\n"
        "  in all: 0 converted in this import, 4 kept from the previous import, 1 failed\n" +
        HeightBitsAndWarnings() + std::string(kAttributesStart);
    CHECK(ReportIn(scene.cache).find(kept) != std::string::npos);
}

TEST_CASE(
    "[0007-CA-06] the warnings of the heights do not change the exit code of the check and the import") {
    const Scene scene = MakeHeightScene("commands_heights_warnings", false);

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFinished);
    CHECK(checked.output.find("  in all: 4 converted, 0 failed\n" + HeightBitsAndWarnings()) !=
          std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFinished);
    CHECK(ReportIn(scene.cache)
              .find("  in all: 4 converted in this import, 0 kept from the previous import, 0 failed\n" +
                    HeightBitsAndWarnings()) != std::string::npos);
}

TEST_CASE("[0007-CA-07] a table different from its profile is a warning, and the check and the import end "
          "with 0") {
    const Scene scene = MakeScene("commands_tables");
    WriteInstallationFile(scene.data, "Gate.bmd", muimport::tests::GateFile(7'167));
    WriteInstallationFile(scene.data, "Local/Por/ItemSetOption_Por.bmd",
                          muimport::tests::ItemSetOptionFile(0));
    constexpr std::string_view kGateWarning =
        "  Gate.bmd: warning: the file has 7167 bytes, and the profile Gate has 7168\n";
    constexpr std::string_view kChecksumWarning =
        "  Local/Por/ItemSetOption_Por.bmd: warning: the checksum stored in the 4 last bytes is 0x00000000, "
        "and the one computed with the key 0xA2F1 is 0x659DDA96\n";

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFinished);
    CHECK(checked.errors.empty());
    CHECK(checked.output.find("Warnings: 2, in 2 files.\n") != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFinished);
    CHECK(imported.errors.empty());
    const std::string report = ReportIn(scene.cache);
    CHECK(report.find(kGateWarning) != std::string::npos);
    CHECK(report.find(kChecksumWarning) != std::string::npos);
}

// The scene with the tables of each case: a Gate with a difference in the size, an ItemSetOption with a
// difference in the checksum, and a BuffEffect, the Mix and the pet of the plan and the path of the camera,
// the same as their profiles; and a .cws without a profile, with the .bmd of another content of the scene.
[[nodiscard]] Scene MakeTableScene(std::string_view name) {
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "Gate.bmd", muimport::tests::GateFile(7'167));
    WriteInstallationFile(scene.data, "Local/Eng/BuffEffect_Eng.bmd", muimport::tests::BuffEffectFile());
    WriteInstallationFile(scene.data, "Local/Mix.bmd", muimport::tests::PlanMixFile());
    WriteInstallationFile(scene.data, "Local/Por/ItemSetOption_Por.bmd",
                          muimport::tests::ItemSetOptionFile(0));
    WriteInstallationFile(scene.data, "Local/pet.bmd", muimport::tests::PlanPetFile());
    WriteInstallationFile(scene.data, "World74/CWScript74.cws", muimport::tests::CameraPathFile());
    WriteInstallationFile(scene.data, "World78/CWScript78.cws", muimport::tests::CameraPathFile());
    return scene;
}

// The profiles and languages of the scene of the tables, which are not without a file.
[[nodiscard]] std::string MissingOfTableScene(bool withLines) {
    return muimport::tests::MissingTables(
        {"Gate", "ItemSetOption, Por", "Mix", "pet", "CWScript", "BuffEffect, Eng"}, withLines);
}

// The start of the part of the audio files, which comes after the part of the tables.
constexpr std::string_view kAudioStart = "The audio files, by kind:\n";

constexpr std::string_view kTablesOfSceneTitle =
    "The data tables, by profile and language: 4 the same as their profiles, 2 with differences, 0 failed\n";
constexpr std::string_view kWithoutProfileOfSceneTitle =
    "The .bmd and .cws without a profile, the models aside: 2\n";

TEST_CASE("[0007-CA-08] the written report shows each table by profile and language, the profiles without a "
          "file and the files without a profile, byte by byte, and the same after a second import") {
    const Scene scene = MakeTableScene("commands_table_report");
    const std::string noGround =
        std::string(kGroundStart) +
        "  in all: 0 converted in this import, 0 kept from the previous import, 0 failed\n";
    const std::string titles = std::string(kTablesOfSceneTitle) + MissingOfTableScene(false) +
                               std::string(kWithoutProfileOfSceneTitle);
    const std::string tables =
        std::string(kTablesOfSceneTitle) +
        "  Gate: Gate.bmd, 7167 bytes, 1 difference:\n"
        "    the file has 7167 bytes, and the profile Gate has 7168\n"
        "  ItemSetOption, Por: Local/Por/ItemSetOption_Por.bmd, 7044 bytes, the stored checksum 0x00000000, "
        "the "
        "computed checksum 0x659DDA96, 1 difference:\n"
        "    the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the key 0xA2F1 "
        "is "
        "0x659DDA96\n"
        "  Mix: Local/Mix.bmd, 65000 bytes, count 1 = 80, count 2 = 1, count 3 = 1, count 4 = 1, count 5 = "
        "2, "
        "count 6 = 2, count 7 = 1, count 8 = 1, count 9 = 4, count 10 = 1, count 11 = 1, count 12 = 1, count "
        "13 "
        "= 2, count 14 = 1, 99 records, the same as its profile\n"
        "  pet: Local/pet.bmd, 2512 bytes, A = 50, N = 6, 6 records, the stored checksum 0x9219A107, the "
        "computed "
        "checksum 0x9219A107, the same as its profile\n"
        "  CWScript: World74/CWScript74.cws, 288 bytes, n = 10, 10 records, the same as its profile\n"
        "  BuffEffect, Eng: Local/Eng/BuffEffect_Eng.bmd, 24972 bytes, N = 158, 158 records, the stored "
        "checksum "
        "0x47AA9693, the computed checksum 0x47AA9693, the same as its profile\n" +
        MissingOfTableScene(true) + std::string(kWithoutProfileOfSceneTitle) +
        "  Monster/Table.BMD\n"
        "  World78/CWScript78.cws\n" +
        std::string(kAudioStart);

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFinished);
    CHECK(checked.output.find("  in all: 0 converted, 0 failed\n" + titles + std::string(kAudioStart)) !=
          std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFinished);
    CHECK(imported.output.find(noGround + titles + std::string(kAudioStart)) != std::string::npos);
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(ImportedInto(scene, scene.root / "Same")));
    CHECK(report.find("The warnings of the ground of the maps, by file:\n  none\n" + tables) !=
          std::string::npos);
    // The counts that the index keeps of the tables are not among the counts of the models.
    CHECK(report.find("  checksum: ") == std::string::npos);
    CHECK(report.find("  records: ") == std::string::npos);

    // The second import keeps the entry of every file and checks each table again: the same part, with the
    // counts of the Mix and the A of the pet, which the index does not keep.
    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFinished);
    CHECK(again.output.find("  converted in this import: 0\n"
                            "  kept from the previous import, without converting them again: 11\n") !=
          std::string::npos);
    CHECK(again.output.find(noGround + titles + std::string(kAudioStart)) != std::string::npos);
    CHECK(ReportIn(scene.cache).find("The warnings of the ground of the maps, by file:\n  none\n" + tables) !=
          std::string::npos);
}

// The scene with six audio files: in Music, an Ogg Vorbis and an MP3; in Sound, the folder of the
// plan, whose contents are not known; and in Voice, a WAV of PCM of 8 bits, and one of 16 bits in a .ogg.
[[nodiscard]] Scene MakeAudioScene(std::string_view name) {
    namespace audio = muimport::tests::audio;
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "Music/Login.ogg", audio::OggVorbis(2, 44'100));
    WriteInstallationFile(scene.data, "Music/Theme.mp3",
                          audio::TwoFrames(audio::kMpeg1Layer3, audio::kMpeg1Layer3FrameSize));
    WriteInstallationFile(scene.data, "Sound/a.wav", audio::Text("a"));
    WriteInstallationFile(scene.data, "Sound/b.wav", audio::Text("b"));
    WriteInstallationFile(scene.data, "Voice/Long.wav",
                          audio::Wav({audio::Pcm(1, 22'050, 8), audio::Data(5)}));
    WriteInstallationFile(scene.data, "Voice/Step.ogg",
                          audio::Wav({audio::Pcm(2, 44'100, 16), audio::Data(8)}));
    return scene;
}

// The part of the audio files of the scene, which the check and the import show alike. The hash of Sound is
// the one of the plan of slice 7, and the ones of Music and of Voice come from an account of their own in
// Python, from the public formats and from the rule of the knowledge center (the commit of T22 of slice 7).
constexpr std::string_view kAudioOfScene =
    "The audio files, by kind:\n"
    "  WAV of PCM: 2 files\n"
    "    8 bits per sample: 1 file\n"
    "    16 bits per sample: 1 file\n"
    "  WAV of ADPCM: 0 files\n"
    "  another WAV: 0 files\n"
    "  MP3: 1 file\n"
    "    MPEG-1, layer 3: 1 file\n"
    "  Ogg Vorbis: 1 file\n"
    "  another Ogg: 0 files\n"
    "  not known: 2 files\n"
    "  in all: 6 checked, 0 failed\n"
    "The audio files, by channels:\n"
    "  1 channel: 1 file\n"
    "  2 channels: 3 files\n"
    "  not known: 2 files\n"
    "The audio files, by sample rate:\n"
    "  22050 Hz: 1 file\n"
    "  44100 Hz: 3 files\n"
    "  not known: 2 files\n"
    "The warnings of the audio files, by file:\n"
    "  Sound/a.wav: warning: the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a "
    "WAV) nor with \"OggS\" (an Ogg), and no frame of MPEG audio with a second header where it ends starts "
    "in its first 65536 bytes (an MP3)\n"
    "  Sound/b.wav: warning: the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a "
    "WAV) nor with \"OggS\" (an Ogg), and no frame of MPEG audio with a second header where it ends starts "
    "in its first 65536 bytes (an MP3)\n"
    "  Voice/Step.ogg: warning: the content is a WAV, and not an Ogg, as its extension .ogg says\n"
    "The hash of each folder with audio files:\n"
    "  Music: 56422ed306d6db5a8905f5e67543c676013a29010045567046bffe9d6f7927e9\n"
    "  Sound: b7430f6b5efd3dc49be40deeb7fcc7001a0a96475667d61d3f60ffd5afca53be\n"
    "  Voice: 78ae6d73eb7beeb7421a8107f41c0e7e37cee4cbdf76d818475aa8ceb9aa4ca4\n";

TEST_CASE("[0007-CA-09] the warnings of the audio files end the check and the import with 0, and the written "
          "report shows the part of the audio files, byte by byte, and the same after a second import") {
    const Scene scene = MakeAudioScene("commands_audio");
    // The end of the part of the tables, before the part of the audio files, and what comes after it.
    const std::string titles =
        "The .bmd and .cws without a profile, the models aside: 1\n" + std::string(kAudioOfScene);
    const std::string part = "The .bmd and .cws without a profile, the models aside: 1\n"
                             "  Monster/Table.BMD\n" +
                             std::string(kAudioOfScene) + "The cache has ";

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFinished);
    CHECK(checked.errors.empty());
    CHECK(checked.output.find("Warnings: 3, in 3 files.\n") != std::string::npos);
    CHECK(checked.output.find(titles + "The cache would have ") != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFinished);
    CHECK(imported.errors.empty());
    CHECK(imported.output.find(titles + "The cache has ") != std::string::npos);
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(ImportedInto(scene, scene.root / "Same")));
    CHECK(report.find(part) != std::string::npos);
    // The counts that the index keeps of the audio files are not among the counts of the models.
    CHECK(report.find("  bytes after the last bone: 0, in 0 files\nWarnings: 3, in 3 files.\n") !=
          std::string::npos);

    // The second import keeps every file, and what it shows of the audio files comes from the index.
    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFinished);
    CHECK(again.output.find("  converted in this import: 0\n"
                            "  kept from the previous import, without converting them again: 10\n") !=
          std::string::npos);
    CHECK(again.output.find(titles + "The cache has ") != std::string::npos);
    CHECK(ReportIn(scene.cache).find(part) != std::string::npos);
}

TEST_CASE("[0008-CA-08] attributes that fail end the check and the import with 1, and their warnings do "
          "not") {
    const Scene scene = MakeScene("commands_attributes");
    // The file of the map 1 in the folder 7: the reading warns about the number of the map.
    WriteInstallationFile(scene.data, "World7/EncTerrain7.att",
                          muimport::tests::EncryptedAttributes(muimport::tests::PlainVectorAttributes(1)));
    CHECK(Check(scene).exitCode == kExitFinished);
    CHECK_FALSE(fs::exists(scene.cache));
    CHECK(Import(scene, scene.cache).exitCode == kExitFinished);
    CHECK(ReportIn(scene.cache)
              .find("  World7/EncTerrain7.att: warning: the header gives the map number 1, and the folder "
                    "gives 7: the original game closes on this file\n") != std::string::npos);

    WriteInstallationFile(scene.data, "World8/EncTerrain8.att", Bytes{std::byte{1}});
    const std::string failure =
        "  World8/EncTerrain8.att: failed: the file has 1 byte, and an attribute file "
        "has 65540, with 1 for each cell, or 131076, with 2\n";
    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.output.find(failure) != std::string::npos);
    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.output.find(failure) != std::string::npos);
    // The import finished: the grid of the other map is in the cache.
    CHECK(fs::exists(scene.cache / "attributes" / "world7" / "terrain7.nxcells"));
}

// The scene with the attributes of maps of each case, from the synthetic file of the map 1 of the knowledge
// center: in the folder 1, the file with 1 byte per cell; in the folder 10, the one with 2, whose header has
// another map number, with cells where only the client walks; in the folder 2, a file of a single byte, which
// fails; and in the folder 6, a file with 2 bytes per cell and another version in its header, which fails
// too.
[[nodiscard]] Scene MakeAttributeScene(std::string_view name) {
    using muimport::tests::EncryptedAttributes;
    using muimport::tests::PlainVectorAttributes;
    Scene scene = MakeScene(name);
    WriteInstallationFile(scene.data, "World1/EncTerrain1.att",
                          EncryptedAttributes(PlainVectorAttributes(1)));
    WriteInstallationFile(scene.data, "World10/EncTerrain10.att",
                          EncryptedAttributes(muimport::tests::PlainAttributesOfEachRule(2)));
    WriteInstallationFile(scene.data, "World2/EncTerrain2.att", Bytes{std::byte{1}});
    Bytes otherVersion = PlainVectorAttributes(2);
    otherVersion[0] = std::byte{1};
    WriteInstallationFile(scene.data, "World6/EncTerrain6.att", EncryptedAttributes(std::move(otherVersion)));
    return scene;
}

TEST_CASE("[0008-CA-09] the written report shows the attributes of each map, byte by byte, and after a "
          "second import the kept ones") {
    const Scene scene = MakeAttributeScene("commands_attribute_report");
    const std::string start = std::string(kAttributesStart);
    const std::string end = std::string(kGroundStart);
    const std::string warnings =
        "The warnings of the attributes of the maps, by file:\n"
        "  World10/EncTerrain10.att: warning: the header gives the map number 1, and the folder gives 10: "
        "the original game closes on this file\n" +
        end;

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.output.find(start +
                              "  1 byte per cell: 1 converted, 0 failed\n"
                              "  2 bytes per cell: 1 converted, 1 failed\n"
                              "  not known: 0 converted, 1 failed\n"
                              "  in all: 2 converted, 2 failed\n" +
                              end) != std::string::npos);

    const std::string totals =
        start + "  1 byte per cell: 1 converted in this import, 0 kept from the previous import, 0 failed\n"
                "  2 bytes per cell: 1 converted in this import, 0 kept from the previous import, 1 failed\n"
                "  not known: 0 converted in this import, 0 kept from the previous import, 1 failed\n"
                "  in all: 2 converted in this import, 0 kept from the previous import, 2 failed\n";
    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.output.find(totals + end) != std::string::npos);
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(ImportedInto(scene, scene.root / "Same")));
    CHECK(report.find(totals +
                      "The attributes of each map:\n"
                      "  World1/EncTerrain1.att: converted in this import, 1 byte per cell, client walks: "
                      "64515 cells, server walks: 64515 cells, only the client walks: 0 cells\n"
                      "  World2/EncTerrain2.att: failed\n"
                      "  World6/EncTerrain6.att: failed, 2 bytes per cell\n"
                      "  World10/EncTerrain10.att: converted in this import, 2 bytes per cell, client walks: "
                      "64512 cells, server walks: 64505 cells, only the client walks: 7 cells\n" +
                      warnings) != std::string::npos);
    // The counts that the index keeps of the attributes are not among the counts of the models, in any of the
    // texts.
    for (const std::string& text : {checked.output, imported.output, report}) {
        CHECK(text.find("  bytes per cell: ") == std::string::npos);
        CHECK(text.find("  client walks: ") == std::string::npos);
        CHECK(text.find("  server walks: ") == std::string::npos);
    }

    // The second import keeps the attributes of every map, the failed ones included, which still fail it.
    const std::string keptTotals =
        start + "  1 byte per cell: 0 converted in this import, 1 kept from the previous import, 0 failed\n"
                "  2 bytes per cell: 0 converted in this import, 1 kept from the previous import, 1 failed\n"
                "  not known: 0 converted in this import, 0 kept from the previous import, 1 failed\n"
                "  in all: 0 converted in this import, 2 kept from the previous import, 2 failed\n";
    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFailed);
    CHECK(again.output.find(keptTotals + end) != std::string::npos);
    CHECK(ReportIn(scene.cache)
              .find(keptTotals +
                    "The attributes of each map:\n"
                    "  World1/EncTerrain1.att: kept from the previous import, 1 byte per cell, client walks: "
                    "64515 cells, server walks: 64515 cells, only the client walks: 0 cells\n"
                    "  World2/EncTerrain2.att: failed\n"
                    "  World6/EncTerrain6.att: failed, 2 bytes per cell\n"
                    "  World10/EncTerrain10.att: kept from the previous import, 2 bytes per cell, client "
                    "walks: 64512 cells, server walks: 64505 cells, only the client walks: 7 cells\n" +
                    warnings) != std::string::npos);
}

TEST_CASE("[0008-CA-09] the maps kept from a cache of before the counts of walking have their lines without "
          "them, and a new cache has them") {
    const Scene scene = MakeAttributeScene("commands_attributes_without_walks");
    static_cast<void>(Import(scene, scene.cache));
    // The index as an importer of before the counts left it, of the same conversion version.
    auto index = nexum::assets::ParseCacheIndex(FileContent(scene.cache / "cache.nxindex"));
    REQUIRE(index.has_value());
    for (nexum::assets::CacheEntry& entry : index->entries) {
        std::erase_if(entry.counts, [](const nexum::assets::CacheCount& count) {
            return count.name == "client walks" || count.name == "server walks";
        });
    }
    const auto bytes = nexum::assets::WriteCacheIndex(*index);
    REQUIRE(bytes.has_value());
    WriteInstallationFile(scene.cache, "cache.nxindex", *bytes);

    static_cast<void>(Import(scene, scene.cache));
    const std::string report = ReportIn(scene.cache);
    CHECK(report.find("The attributes of each map:\n"
                      "  World1/EncTerrain1.att: kept from the previous import, 1 byte per cell\n"
                      "  World2/EncTerrain2.att: failed\n"
                      "  World6/EncTerrain6.att: failed, 2 bytes per cell\n"
                      "  World10/EncTerrain10.att: kept from the previous import, 2 bytes per cell\n"
                      "The warnings of the attributes of the maps, by file:\n") != std::string::npos);
    CHECK(report.find(" walks: ") == std::string::npos);

    // A cache made from nothing converts the files again, and has the counts.
    const fs::path other = scene.root / "Other";
    static_cast<void>(Import(scene, other));
    CHECK(
        ReportIn(other).find("  World10/EncTerrain10.att: converted in this import, 2 bytes per cell, client "
                             "walks: 64512 cells, server walks: 64505 cells, only the client walks: 7 "
                             "cells\n") != std::string::npos);
}

TEST_CASE(
    "[0010-CA-12] the written report shows the ground of each map, byte by byte, a ground that fails "
    "ends the check and the import with 1 without stopping the others, and a second import keeps them") {
    using muimport::tests::EncryptedGround;
    using muimport::tests::PlainGroundOfMap;
    const Scene scene = MakeScene("commands_ground");
    WriteInstallationFile(scene.data, "World1/EncTerrain1.map", EncryptedGround(PlainGroundOfMap(1)));
    Bytes otherVersion = PlainGroundOfMap(10);
    otherVersion[0] = std::byte{1};
    WriteInstallationFile(scene.data, "World10/EncTerrain10.map", EncryptedGround(otherVersion));
    // A warning does not change the exit code.
    CHECK(Check(scene).exitCode == kExitFinished);
    CHECK_FALSE(fs::exists(scene.cache));
    CHECK(Import(scene, scene.root / "Warned").exitCode == kExitFinished);

    WriteInstallationFile(scene.data, "World2/EncTerrain2.map", Bytes{std::byte{1}});
    // The ground of the map 1 in the folder of another map, on which the original game closes.
    WriteInstallationFile(scene.data, "World3/EncTerrain3.map", EncryptedGround(PlainGroundOfMap(1)));
    const std::string failures =
        "  World2/EncTerrain2.map: failed: the file has 1 byte, and a ground file has 196610\n"
        "  World3/EncTerrain3.map: failed: the header gives the map number 1, and the folder gives 3: the "
        "original game closes on this file\n";
    const std::string start = std::string(kGroundStart);
    const std::string end = std::string(kTablesStart);

    const Ran checked = Check(scene);
    CHECK(checked.exitCode == kExitFailed);
    CHECK(checked.output.find(failures) != std::string::npos);
    CHECK(checked.output.find(start + "  in all: 2 converted, 2 failed\n" + end) != std::string::npos);

    const Ran imported = Import(scene, scene.cache);
    CHECK(imported.exitCode == kExitFailed);
    CHECK(imported.errors.empty());
    CHECK(imported.output.find(failures) != std::string::npos);
    const std::string totals =
        start + "  in all: 2 converted in this import, 0 kept from the previous import, 2 failed\n";
    CHECK(imported.output.find(totals + end) != std::string::npos);
    CHECK(fs::exists(scene.cache / "ground" / "world1.nxtiles"));
    CHECK(fs::exists(scene.cache / "ground" / "world10.nxtiles"));

    // The two maps have the cells of the same file, whose counts were made apart (KnowledgeCenterGround.hpp).
    const auto mapLines = [](const std::string& map, const std::string& outcome) {
        return "  " + map + ": " + outcome +
               ", the two textures mix in 48769 cells\n"
               "    lower layer: texture 0: 4736 cells, texture 1: 4864 cells, texture 2: 4864 cells, "
               "texture "
               "3: 4864 cells, texture 4: 4736 cells, texture 5: 4608 cells, texture 6: 4608 cells, texture "
               "7: 4608 cells, texture 8: 4608 cells, texture 9: 4608 cells, texture 10: 4608 cells, texture "
               "11: 4608 cells, texture 12: 4608 cells, texture 13: 4608 cells\n"
               "    upper layer: texture 0: 3510 cells, texture 1: 3511 cells, texture 2: 3512 cells, "
               "texture "
               "3: 3512 cells, texture 4: 3512 cells, texture 5: 3511 cells, texture 6: 3511 cells, texture "
               "7: 3511 cells, texture 8: 3511 cells, texture 9: 3511 cells, texture 10: 3510 cells, texture "
               "11: 3510 cells, texture 12: 3510 cells, texture 13: 3510 cells, none: 16384 cells\n";
    };
    const auto maps = [&mapLines, &end](const std::string& outcome) {
        return "The ground of each map, with the cells of each texture:\n" +
               mapLines("World1/EncTerrain1.map", outcome) +
               "  World2/EncTerrain2.map: failed\n"
               "  World3/EncTerrain3.map: failed\n" +
               mapLines("World10/EncTerrain10.map", outcome) +
               "The warnings of the ground of the maps, by file:\n"
               "  World10/EncTerrain10.map: warning: byte 0 of the header, the version, is 1, and a ground "
               "file has 0: the original game ignores it\n" +
               end;
    };
    const std::string report = ReportIn(scene.cache);
    CHECK(report == muimport::report::ImportReport(ImportedInto(scene, scene.root / "Same")));
    CHECK(report.find(totals + maps("converted in this import")) != std::string::npos);
    // The counts that the index keeps of the ground are not among the counts of the models, in any of the
    // texts.
    for (const std::string& text : {checked.output, imported.output, report}) {
        CHECK(text.find("  mixed cells: ") == std::string::npos);
        CHECK(text.find("lower texture 0") == std::string::npos);
        CHECK(text.find("upper texture ") == std::string::npos);
    }

    // The second import keeps the ground of every map, the failed ones included, which still fail it.
    const std::string keptTotals =
        start + "  in all: 0 converted in this import, 2 kept from the previous import, 2 failed\n";
    const Ran again = Import(scene, scene.cache);
    CHECK(again.exitCode == kExitFailed);
    CHECK(again.output.find("  converted in this import: 0\n") != std::string::npos);
    CHECK(again.output.find(keptTotals + end) != std::string::npos);
    CHECK(ReportIn(scene.cache).find(keptTotals + maps("kept from the previous import")) !=
          std::string::npos);
}

} // namespace
