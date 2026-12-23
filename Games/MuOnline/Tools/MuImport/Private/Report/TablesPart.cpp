#include "TablesPart.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using formats::TableIdentity;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The hexadecimal digits of a checksum, as the warnings of the tables write it.
constexpr std::size_t kChecksumDigits = 8;

// "Gate", or "Skill, Por" for a table of a language.
[[nodiscard]] std::string TableLabel(const TableIdentity& identity) {
    std::string label(formats::TableProfileName(identity.profile));
    if (identity.language) {
        label += ", " + std::string(formats::TableLanguageName(*identity.language));
    }
    return label;
}

// The place of a table in the part of the tables: the order of formats::TableIdentities, by profile and then
// without a language, in Eng, in Por and in Spn.
[[nodiscard]] std::pair<int, int> TableOrder(const TableIdentity& identity) {
    return {static_cast<int>(identity.profile),
            identity.language ? static_cast<int>(*identity.language) : -1};
}

// The numbers of the check of a table, each where the check gives it: its size, the size of its records, the
// quantities of its header, its records, and the stored and the computed checksums.
[[nodiscard]] std::string TableNumbers(const formats::TableCheck& check) {
    std::string text = BytesText(check.size);
    if (check.recordSize) {
        text += ", records of " + Number(*check.recordSize) + " bytes";
    }
    for (const formats::TableQuantity& quantity : check.quantities) {
        text += ", " + std::string(quantity.name) + " = " + std::to_string(quantity.value);
    }
    if (check.records) {
        text += ", " + Counted(*check.records, "record", "records");
    }
    if (check.storedChecksum) {
        text += ", the stored checksum " + HexText(*check.storedChecksum, kChecksumDigits);
    }
    if (check.computedChecksum) {
        text += ", the computed checksum " + HexText(*check.computedChecksum, kChecksumDigits);
    }
    return text;
}

// Whether an entry is a .bmd that is not a model, or a .cws, at a path without a profile.
[[nodiscard]] bool IsWithoutProfile(const CacheEntry& entry) {
    const std::string extension = app::ExtensionOf(entry.source);
    return (extension == "bmd" || extension == "cws") && entry.outcome == CacheOutcome::OtherContent &&
           !formats::TableIdentityOf(entry.source).has_value();
}

// A data table found in the entries, by its path.
struct FoundTable {
    TableIdentity identity;
    std::size_t entry = 0;
};

// The line of a table found, and the line of each of its differences. Without a check, the table was not
// read, and it has failed.
[[nodiscard]] std::vector<std::string> FoundTableLines(const FoundTable& table, const CacheEntry& entry,
                                                       const formats::TableCheck* check) {
    std::string line = "  " + TableLabel(table.identity) + ": " + entry.source + ", ";
    if (check == nullptr) {
        return {line + "failed, so it was not checked"};
    }
    line += TableNumbers(*check);
    if (check->warnings.empty()) {
        return {line + ", the same as its profile"};
    }
    std::vector<std::string> lines{line + ", " +
                                   Counted(check->warnings.size(), "difference:", "differences:")};
    for (const std::string& warning : check->warnings) {
        lines.push_back("    " + warning);
    }
    return lines;
}

// A title with its count, and, when `withItems`, one line for each item, or "none".
void AddCountedList(std::string& text, const std::string& title, const std::vector<std::string>& items,
                    bool withItems) {
    AddLine(text, title);
    if (!withItems) {
        return;
    }
    for (const std::string& item : items) {
        AddLine(text, item);
    }
    if (items.empty()) {
        AddLine(text, "  none");
    }
}

// The check of each entry, and null for an entry without one.
[[nodiscard]] std::vector<const formats::TableCheck*> ChecksByEntry(const InstallationCheck& check) {
    std::vector<const formats::TableCheck*> checks(check.entries.size(), nullptr);
    for (const app::CheckedTable& table : check.tables) {
        if (table.entry < checks.size()) {
            checks[table.entry] = &table.check;
        }
    }
    return checks;
}

// The tables among the entries, in the order of the report. The files of the same profile and language, as
// the minimaps, stay in the order of the entries.
[[nodiscard]] std::vector<FoundTable> TablesFound(const InstallationCheck& check) {
    std::vector<FoundTable> found;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        if (const std::optional<TableIdentity> identity =
                formats::TableIdentityOf(check.entries[at].source)) {
            found.push_back(FoundTable{.identity = *identity, .entry = at});
        }
    }
    std::ranges::stable_sort(found, {}, [](const FoundTable& table) { return TableOrder(table.identity); });
    return found;
}

// The tables found, by the result of their checks.
struct TableResults {
    std::uint64_t same = 0;
    std::uint64_t different = 0;
    std::uint64_t failed = 0;

    // Counts a table by its check, which is null for one that failed.
    void Add(const formats::TableCheck* check) {
        if (check == nullptr) {
            ++failed;
        } else if (check->warnings.empty()) {
            ++same;
        } else {
            ++different;
        }
    }

    [[nodiscard]] std::string Text() const {
        return Number(same) + " the same as their profiles, " + Number(different) + " with differences, " +
               Number(failed) + " failed";
    }
};

// The tables found, with their results in the title.
void AddFoundTables(std::string& text, const InstallationCheck& check, const std::vector<FoundTable>& found,
                    bool withItems) {
    const std::vector<const formats::TableCheck*> checks = ChecksByEntry(check);
    TableResults results;
    std::vector<std::string> lines;
    for (const FoundTable& table : found) {
        results.Add(checks[table.entry]);
        std::ranges::move(FoundTableLines(table, check.entries[table.entry], checks[table.entry]),
                          std::back_inserter(lines));
    }
    AddCountedList(text, "The data tables, by profile and language: " + results.Text(), lines, withItems);
}

// The profiles and languages that no table found has, the minimaps aside.
void AddMissingTables(std::string& text, const std::vector<FoundTable>& found, bool withItems) {
    std::vector<std::string> lines;
    for (const TableIdentity& identity : formats::TableIdentities()) {
        if (identity.profile == formats::TableProfile::Minimap ||
            std::ranges::any_of(
                found, [&identity](const FoundTable& table) { return table.identity == identity; })) {
            continue;
        }
        lines.push_back("  " + TableLabel(identity) + ": " + formats::TableIdentityPath(identity));
    }
    AddCountedList(text,
                   "The profiles and languages without a file, the minimaps aside: " + Number(lines.size()),
                   lines, withItems);
}

// The .bmd that are not models and the .cws at a path without a profile.
void AddFilesWithoutProfile(std::string& text, const InstallationCheck& check, bool withItems) {
    std::vector<std::string> lines;
    for (const CacheEntry& entry : check.entries) {
        if (IsWithoutProfile(entry)) {
            lines.push_back("  " + entry.source);
        }
    }
    AddCountedList(text, "The .bmd and .cws without a profile, the models aside: " + Number(lines.size()),
                   lines, withItems);
}

} // namespace

bool IsTableCount(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return (count.name == convert::kCountTableChecksum || count.name == convert::kCountTableRecords) &&
           formats::TableIdentityOf(entry.source).has_value();
}

void AddTables(std::string& text, const InstallationCheck& check, bool withItems) {
    const std::vector<FoundTable> found = TablesFound(check);
    AddFoundTables(text, check, found, withItems);
    AddMissingTables(text, found, withItems);
    AddFilesWithoutProfile(text, check, withItems);
}

} // namespace muimport::report
