#include "FilesPart.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using app::InstallationImport;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The extension, or what stands for a file without one.
[[nodiscard]] std::string ExtensionLabel(const std::string& extension) {
    return extension.empty() ? "without an extension" : extension;
}

// How a refused or a failed file ended.
[[nodiscard]] std::string_view EndOf(CacheOutcome outcome) {
    return outcome == CacheOutcome::Refused ? "refused as the original game refuses it" : "failed";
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

} // namespace

std::string FilesText(const InstallationCheck& check) {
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

std::vector<bool> KeptFlags(const InstallationImport& imported) {
    std::vector<bool> kept(imported.check.entries.size(), false);
    for (const std::size_t at : imported.kept) {
        if (at < kept.size()) {
            kept[at] = true;
        }
    }
    return kept;
}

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

std::string WarningsText(const InstallationCheck& check) {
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

void AddMessages(std::string& text, const InstallationCheck& check) {
    AddLine(text, "Refusals, failures and warnings, by file:");
    bool any = false;
    for (const CacheEntry& entry : check.entries) {
        for (const std::string& line : WarningLines(entry)) {
            AddLine(text, "  " + line);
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

void AddNotOpened(std::string& text, const InstallationCheck& check) {
    std::vector<std::string> lines;
    lines.reserve(check.notOpened.size());
    for (const auto& [extension, files] : check.notOpened) {
        lines.push_back(ExtensionLabel(extension) + ": " + Number(files));
    }
    AddList(text, "Files not opened, by extension:", lines);
}

} // namespace muimport::report
