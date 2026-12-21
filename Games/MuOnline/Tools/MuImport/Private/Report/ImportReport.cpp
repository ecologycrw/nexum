#include "MuImport/Report/ImportReport.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using app::InstallationImport;
using formats::HeightMode;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

constexpr std::uint64_t kMebibyte = std::uint64_t{1024} * 1024;

void AddLine(std::string& text, std::string_view line) {
    text += line;
    text += '\n';
}

[[nodiscard]] std::string Number(std::uint64_t value) {
    return std::to_string(value);
}

// "1 file" or "2 files".
[[nodiscard]] std::string Files(std::uint64_t count) {
    return Number(count) + (count == 1 ? " file" : " files");
}

// The sum, which stops at the largest number instead of turning around: the counts of a previous index come
// from outside.
[[nodiscard]] std::uint64_t Plus(std::uint64_t sum, std::uint64_t value) {
    return value > std::numeric_limits<std::uint64_t>::max() - sum ? std::numeric_limits<std::uint64_t>::max()
                                                                   : sum + value;
}

// The extension, or what stands for a file without one.
[[nodiscard]] std::string ExtensionLabel(const std::string& extension) {
    return extension.empty() ? "without an extension" : extension;
}

// How a refused or a failed file ended.
[[nodiscard]] std::string_view EndOf(CacheOutcome outcome) {
    return outcome == CacheOutcome::Refused ? "refused as the original game refuses it" : "failed";
}

[[nodiscard]] bool Ended(const CacheEntry& entry) {
    return entry.outcome == CacheOutcome::Refused || entry.outcome == CacheOutcome::Failed;
}

// The warnings of an entry: every message but the reason of a refusal or of a failure, which comes last.
[[nodiscard]] std::size_t WarningCount(const CacheEntry& entry) {
    if (!Ended(entry)) {
        return entry.messages.size();
    }
    return entry.messages.empty() ? 0 : entry.messages.size() - 1;
}

// The line of a refused or a failed entry, with its reason. A previous index may have kept one without a
// reason.
[[nodiscard]] std::string EndedLine(const CacheEntry& entry) {
    const std::string reason =
        entry.messages.empty() ? "(the index of the cache has no reason)" : entry.messages.back();
    return "  " + entry.source + ": " + std::string(EndOf(entry.outcome)) + ": " + reason;
}

// The files of each outcome.
struct Outcomes {
    std::uint64_t converted = 0;
    std::uint64_t checked = 0;
    std::uint64_t otherContent = 0;
    std::uint64_t refused = 0;
    std::uint64_t failed = 0;

    void Add(CacheOutcome outcome) {
        switch (outcome) {
        case CacheOutcome::Converted:
            ++converted;
            break;
        case CacheOutcome::Checked:
            ++checked;
            break;
        case CacheOutcome::OtherContent:
            ++otherContent;
            break;
        case CacheOutcome::Refused:
            ++refused;
            break;
        case CacheOutcome::Failed:
            ++failed;
            break;
        }
    }

    [[nodiscard]] std::string Text() const {
        return Number(converted) + " converted, " + Number(checked) + " checked, " + Number(otherContent) +
               " another content, " + Number(refused) + " refused as the original game refuses them, " +
               Number(failed) + " failed";
    }
};

[[nodiscard]] std::uint64_t NotOpened(const InstallationCheck& check) {
    std::uint64_t count = 0;
    for (const auto& [extension, files] : check.notOpened) {
        count = Plus(count, files);
    }
    return count;
}

[[nodiscard]] std::string FilesText(const InstallationCheck& check) {
    return Number(check.entries.size()) + " files opened, " + Number(NotOpened(check)) + " not opened, " +
           Number(check.notFollowed.size()) + " links and other entries not followed";
}

void AddOutcomes(std::string& text, const InstallationCheck& check) {
    std::map<std::string, Outcomes> byExtension;
    Outcomes all;
    for (const CacheEntry& entry : check.entries) {
        byExtension[app::ExtensionOf(entry.source)].Add(entry.outcome);
        all.Add(entry.outcome);
    }
    AddLine(text, "Outcomes, by extension:");
    for (const auto& [extension, outcomes] : byExtension) {
        AddLine(text, "  " + ExtensionLabel(extension) + ": " + outcomes.Text());
    }
    AddLine(text, "  in all: " + all.Text());
}

// For each entry, whether the import kept it from the previous one.
[[nodiscard]] std::vector<bool> KeptFlags(const InstallationImport& imported) {
    std::vector<bool> kept(imported.check.entries.size(), false);
    for (const std::size_t at : imported.kept) {
        if (at < kept.size()) {
            kept[at] = true;
        }
    }
    return kept;
}

// What the import did with the previous one: the files it converted, the ones it kept and the results it
// removed.
void AddKept(std::string& text, const InstallationImport& imported) {
    const std::vector<bool> kept = KeptFlags(imported);
    std::uint64_t convertedNow = 0;
    for (std::size_t at = 0; at < kept.size(); ++at) {
        if (!kept[at] && imported.check.entries[at].outcome == CacheOutcome::Converted) {
            ++convertedNow;
        }
    }
    AddLine(text, "  converted in this import: " + Number(convertedNow));
    AddLine(text, "  kept from the previous import, without converting them again: " +
                      Number(imported.kept.size()));
    AddLine(text, "  results of the previous import removed: " + Number(imported.removed.size()));
}

// The sum of a count and the files that have it.
struct CountSum {
    std::uint64_t total = 0;
    std::uint64_t files = 0;
};

void AddCountLine(std::string& text, std::string_view name, const CountSum& sum) {
    AddLine(text, "  " + std::string(name) + ": " + Number(sum.total) + ", in " + Files(sum.files));
}

// The mode of the heights of a map, by the folder of its path, and nothing for any other file.
[[nodiscard]] std::optional<HeightMode> HeightModeOfEntry(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = app::SourceKindOf(entry.source);
    return kind ? convert::HeightModeOf(*kind) : std::nullopt;
}

// Whether a count of an entry is the bits of the heights of a map, which the part of the heights shows.
[[nodiscard]] bool IsHeightBits(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return count.name == convert::kCountHeightBits && HeightModeOfEntry(entry).has_value();
}

// Each count of the models, in the order of ModelCounts.hpp, and then any other name that a previous index
// kept, in the order of its bytes. The bits of the heights of the maps are in the part of the heights.
void AddCounts(std::string& text, const InstallationCheck& check) {
    std::map<std::string, CountSum, std::less<>> sums;
    for (const CacheEntry& entry : check.entries) {
        for (const auto& count : entry.counts) {
            if (IsHeightBits(entry, count)) {
                continue;
            }
            CountSum& sum = sums[count.name];
            sum.total = Plus(sum.total, count.value);
            ++sum.files;
        }
    }
    AddLine(text, "The counts of the models:");
    for (const std::string_view name : convert::kModelCountNames) {
        const auto found = sums.find(name);
        AddCountLine(text, name, found == sums.end() ? CountSum{} : found->second);
        if (found != sums.end()) {
            sums.erase(found);
        }
    }
    for (const auto& [name, sum] : sums) {
        AddCountLine(text, name, sum);
    }
}

void AddEnded(std::string& text, const InstallationCheck& check) {
    AddLine(text, "Refused and failed files:");
    bool any = false;
    for (const CacheEntry& entry : check.entries) {
        if (Ended(entry)) {
            AddLine(text, EndedLine(entry));
            any = true;
        }
    }
    if (!any) {
        AddLine(text, "  none");
    }
}

[[nodiscard]] std::string WarningsText(const InstallationCheck& check) {
    std::uint64_t warnings = 0;
    std::uint64_t files = 0;
    for (const CacheEntry& entry : check.entries) {
        const std::size_t count = WarningCount(entry);
        warnings += count;
        if (count > 0) {
            ++files;
        }
    }
    return "Warnings: " + Number(warnings) + ", in " + Files(files) + ".";
}

// Every message of every file, in the order of the files and of their messages.
void AddMessages(std::string& text, const InstallationCheck& check) {
    AddLine(text, "Refusals, failures and warnings, by file:");
    bool any = false;
    for (const CacheEntry& entry : check.entries) {
        const std::size_t warnings = WarningCount(entry);
        for (std::size_t at = 0; at < warnings; ++at) {
            AddLine(text, "  " + entry.source + ": warning: " + entry.messages[at]);
            any = true;
        }
        if (Ended(entry)) {
            AddLine(text, EndedLine(entry));
            any = true;
        }
    }
    if (!any) {
        AddLine(text, "  none");
    }
}

// A title and one line for each item, or "none".
void AddList(std::string& text, std::string_view title, const std::vector<std::string>& items) {
    AddLine(text, title);
    for (const std::string& item : items) {
        AddLine(text, "  " + item);
    }
    if (items.empty()) {
        AddLine(text, "  none");
    }
}

void AddNotOpened(std::string& text, const InstallationCheck& check) {
    std::vector<std::string> lines;
    lines.reserve(check.notOpened.size());
    for (const auto& [extension, files] : check.notOpened) {
        lines.push_back(ExtensionLabel(extension) + ": " + Number(files));
    }
    AddList(text, "Files not opened, by extension:", lines);
}

// The modes of the heights of the maps, in the order of the report, each with its name.
struct HeightModeName {
    HeightMode mode;
    std::string_view name;
};

constexpr std::array<HeightModeName, 3> kHeightModeNames{{
    {.mode = HeightMode::EightBits, .name = "8 bits, times 1.5"},
    {.mode = HeightMode::EightBitsTimesThree, .name = "8 bits, times 3.0"},
    {.mode = HeightMode::TwentyFourBits, .name = "24 bits"},
}};

// The heights of the maps of one mode, or of all (the plan of slice 7, "O relatório"): the ones converted in
// this import, which in a check are all the converted ones; the converted ones kept from the previous import;
// the failed ones, the kept ones included, because a height that failed fails every import until its file
// changes; and the ones with another outcome, which the conversion never gives and only a previous index can
// keep, so that every height counts.
struct HeightOutcomes {
    std::uint64_t converted = 0;
    std::uint64_t kept = 0;
    std::uint64_t failed = 0;
    std::uint64_t other = 0;

    void Add(CacheOutcome outcome, bool keptBefore) {
        if (outcome == CacheOutcome::Failed) {
            ++failed;
        } else if (outcome != CacheOutcome::Converted) {
            ++other;
        } else if (keptBefore) {
            ++kept;
        } else {
            ++converted;
        }
    }

    // The text of an import, with the kept heights, or of a check (`import` false), without them.
    [[nodiscard]] std::string Text(bool import) const {
        std::string text = import ? Number(converted) + " converted in this import, " + Number(kept) +
                                        " kept from the previous import, "
                                  : Number(converted) + " converted, ";
        text += Number(failed) + " failed";
        if (other > 0) {
            text += ", " + Number(other) + " with another outcome";
        }
        return text;
    }
};

// The part of the heights of the maps (the plan of slice 7, "O relatório"): the heights of each mode and of
// all, by outcome; the files of each number of bits per cell that the index keeps (kCountHeightBits); and the
// warnings of each file, in the order of the files. `kept` has a flag for each entry of an import, and is
// null in a check.
void AddHeights(std::string& text, const InstallationCheck& check, const std::vector<bool>* kept) {
    std::map<HeightMode, HeightOutcomes> byMode;
    HeightOutcomes all;
    std::map<std::uint64_t, std::uint64_t> filesByBits;
    std::vector<std::string> warnings;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        const CacheEntry& entry = check.entries[at];
        const std::optional<HeightMode> mode = HeightModeOfEntry(entry);
        if (!mode) {
            continue;
        }
        const bool keptBefore = kept != nullptr && at < kept->size() && (*kept)[at];
        byMode[*mode].Add(entry.outcome, keptBefore);
        all.Add(entry.outcome, keptBefore);
        for (const auto& count : entry.counts) {
            if (count.name == convert::kCountHeightBits) {
                ++filesByBits[count.value];
            }
        }
        const std::size_t warningCount = WarningCount(entry);
        for (std::size_t message = 0; message < warningCount; ++message) {
            warnings.push_back(entry.source + ": warning: " + entry.messages[message]);
        }
    }

    const bool import = kept != nullptr;
    AddLine(text, "The heights of the maps, by mode:");
    for (const HeightModeName& mode : kHeightModeNames) {
        AddLine(text, "  " + std::string(mode.name) + ": " + byMode[mode.mode].Text(import));
    }
    AddLine(text, "  in all: " + all.Text(import));
    std::vector<std::string> bits;
    bits.reserve(filesByBits.size());
    for (const auto& [value, files] : filesByBits) {
        bits.push_back(Number(value) + " bits: " + Files(files));
    }
    AddList(text, "The heights of the maps, by bits per cell:", bits);
    AddList(text, "The warnings of the heights of the maps, by file:", warnings);
}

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
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

} // namespace muimport::report
