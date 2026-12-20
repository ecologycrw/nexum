#include "MuImport/Report/ImportReport.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using app::InstallationImport;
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

// What the import did with the previous one: the files it converted, the ones it kept and the results it
// removed.
void AddKept(std::string& text, const InstallationImport& imported) {
    std::vector<bool> kept(imported.check.entries.size(), false);
    for (const std::size_t at : imported.kept) {
        if (at < kept.size()) {
            kept[at] = true;
        }
    }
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

// Each count of the models, in the order of ModelCounts.hpp, and then any other name that a previous index
// kept, in the order of its bytes.
void AddCounts(std::string& text, const InstallationCheck& check) {
    std::map<std::string, CountSum, std::less<>> sums;
    for (const CacheEntry& entry : check.entries) {
        for (const auto& count : entry.counts) {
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
    AddLine(text, "The cache would have " + SizeText(check.cacheSize) + ". Nothing was written.");
    return text;
}

std::string ImportSummary(const InstallationImport& imported) {
    std::string text;
    AddLine(text, "muimport import: " + FilesText(imported.check));
    AddOutcomes(text, imported.check);
    AddKept(text, imported);
    AddCounts(text, imported.check);
    AddEnded(text, imported.check);
    AddLine(text, WarningsText(imported.check) + " The whole report lists them.");
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

std::string ImportReport(const InstallationImport& imported) {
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
    AddLine(text, "The cache has " + SizeText(imported.check.cacheSize) + ".");
    return text;
}

} // namespace muimport::report
