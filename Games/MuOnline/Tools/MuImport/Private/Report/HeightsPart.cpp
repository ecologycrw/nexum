#include "HeightsPart.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using formats::HeightMode;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The mode of the heights of a map, by the folder of its path, and nothing for any other file.
[[nodiscard]] std::optional<HeightMode> HeightModeOfEntry(const CacheEntry& entry) {
    const std::optional<convert::SourceKind> kind = app::SourceKindOf(entry.source);
    return kind ? convert::HeightModeOf(*kind) : std::nullopt;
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

// The heights of the maps among the entries, counted for the report, and the lines of their warnings.
struct HeightFiles {
    std::map<HeightMode, HeightOutcomes> byMode;
    HeightOutcomes all;
    std::map<std::uint64_t, std::uint64_t> filesByBits;
    std::vector<std::string> warnings;

    void Add(HeightMode mode, const CacheEntry& entry, bool keptBefore) {
        byMode[mode].Add(entry.outcome, keptBefore);
        all.Add(entry.outcome, keptBefore);
        for (const auto& count : entry.counts) {
            if (count.name == convert::kCountHeightBits) {
                ++filesByBits[count.value];
            }
        }
        std::ranges::move(WarningLines(entry), std::back_inserter(warnings));
    }
};

[[nodiscard]] HeightFiles HeightFilesOf(const InstallationCheck& check, const std::vector<bool>* kept) {
    HeightFiles heights;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        const CacheEntry& entry = check.entries[at];
        if (const std::optional<HeightMode> mode = HeightModeOfEntry(entry)) {
            heights.Add(*mode, entry, kept != nullptr && at < kept->size() && (*kept)[at]);
        }
    }
    return heights;
}

// The heights of each mode and of all, by outcome, in an import or in a check (`import` false).
void AddHeightModes(std::string& text, const HeightFiles& heights, bool import) {
    AddLine(text, "The heights of the maps, by mode:");
    for (const HeightModeName& mode : kHeightModeNames) {
        const auto found = heights.byMode.find(mode.mode);
        const HeightOutcomes outcomes = found == heights.byMode.end() ? HeightOutcomes{} : found->second;
        AddLine(text, "  " + std::string(mode.name) + ": " + outcomes.Text(import));
    }
    AddLine(text, "  in all: " + heights.all.Text(import));
}

// A line for each number of bits per cell, with its files.
[[nodiscard]] std::vector<std::string> HeightBitsLines(const HeightFiles& heights) {
    std::vector<std::string> lines;
    lines.reserve(heights.filesByBits.size());
    for (const auto& [value, files] : heights.filesByBits) {
        lines.push_back(Number(value) + " bits: " + Files(files));
    }
    return lines;
}

} // namespace

bool IsHeightBits(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return count.name == convert::kCountHeightBits && HeightModeOfEntry(entry).has_value();
}

void AddHeights(std::string& text, const InstallationCheck& check, const std::vector<bool>* kept) {
    const HeightFiles heights = HeightFilesOf(check, kept);
    AddHeightModes(text, heights, kept != nullptr);
    AddList(text, "The heights of the maps, by bits per cell:", HeightBitsLines(heights));
    AddList(text, "The warnings of the heights of the maps, by file:", heights.warnings);
}

} // namespace muimport::report
