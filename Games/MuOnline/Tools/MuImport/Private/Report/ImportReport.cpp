#include "MuImport/Report/ImportReport.hpp"

#include <cstdint>
#include <string>
#include <vector>

#include "AttributesPart.hpp"
#include "AudioPart.hpp"
#include "CountsPart.hpp"
#include "FilesPart.hpp"
#include "GroundPart.hpp"
#include "HeightsPart.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "ReportText.hpp"
#include "TablesPart.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using app::InstallationImport;

constexpr std::uint64_t kMebibyte = std::uint64_t{1024} * 1024;

} // namespace

std::string SizeText(std::uint64_t bytes) {
    return Number(bytes) + " bytes (" + Number(bytes / kMebibyte) + "." +
           Number(bytes % kMebibyte * 10 / kMebibyte) + " MiB)";
}

std::string CheckSummary(const InstallationCheck& check) {
    std::string text;
    AddLine(text, "muimport check: " + FilesText(check));
    AddOutcomes(text, check);
    AddCounts(text, check);
    AddEnded(text, check);
    AddLine(text, WarningsText(check));
    AddHeights(text, check, nullptr);
    AddAttributeTotals(text, check, nullptr);
    AddGroundTotals(text, check, nullptr);
    AddTables(text, check, false);
    AddAudioFiles(text, check);
    AddLine(text, "The cache would have " + SizeText(check.cacheSize) + ". Nothing was written.");
    return text;
}

std::string ImportSummary(const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::string text;
    AddLine(text, "muimport import: " + FilesText(imported.check));
    AddOutcomes(text, imported.check);
    AddKept(text, imported);
    AddCounts(text, imported.check);
    AddEnded(text, imported.check);
    AddLine(text, WarningsText(imported.check) + " The whole report lists them.");
    AddHeights(text, imported.check, &kept);
    AddAttributeTotals(text, imported.check, &kept);
    AddGroundTotals(text, imported.check, &kept);
    AddTables(text, imported.check, false);
    AddAudioFiles(text, imported.check);
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

std::string ImportReport(const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::string text;
    AddLine(text, "The report of muimport import, with the conversion version " +
                      Number(convert::kConversionVersion));
    AddLine(text, FilesText(imported.check));
    AddOutcomes(text, imported.check);
    AddKept(text, imported);
    AddCounts(text, imported.check);
    AddLine(text, WarningsText(imported.check));
    AddMessages(text, imported.check);
    AddNotOpened(text, imported.check);
    AddList(text, "Links and other entries not followed:", imported.check.notFollowed);
    AddList(text, "Results of the previous import removed:", imported.removed);
    AddHeights(text, imported.check, &kept);
    AddAttributes(text, imported.check, kept);
    AddGround(text, imported.check, kept);
    AddTables(text, imported.check, true);
    AddAudioFiles(text, imported.check);
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

} // namespace muimport::report
