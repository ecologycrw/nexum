#include "AttributesPart.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using nexum::assets::CacheEntry;
using nexum::assets::CacheOutcome;

// The counts that the index keeps of converted attributes.
constexpr std::array<std::string_view, 3> kAttributeCountNames{convert::kCountAttributeBytesPerCell,
                                                               convert::kCountAttributeClientWalks,
                                                               convert::kCountAttributeServerWalks};

// The bytes of each cell of an attribute file, which its size decides (AttributeFile.hpp), also when the file
// failed. Nothing for another size, the 0 of a file that was not read included.
[[nodiscard]] std::optional<std::uint64_t> BytesPerCellOf(const CacheEntry& entry) {
    if (entry.sourceSize == formats::kOneByteAttributeFileSize) {
        return 1;
    }
    if (entry.sourceSize == formats::kTwoByteAttributeFileSize) {
        return 2;
    }
    return std::nullopt;
}

[[nodiscard]] std::string BytesPerCellText(std::uint64_t bytes) {
    return Counted(bytes, "byte per cell", "bytes per cell");
}

// How the attributes of one map ended in an import, with the words of ConversionOutcomes::Text.
[[nodiscard]] std::string_view EndText(CacheOutcome outcome, bool keptBefore) {
    if (outcome == CacheOutcome::Failed) {
        return "failed";
    }
    if (outcome != CacheOutcome::Converted) {
        return "with another outcome";
    }
    return keptBefore ? "kept from the previous import" : "converted in this import";
}

[[nodiscard]] std::string CellsText(std::string_view name, std::uint64_t cells) {
    return ", " + std::string(name) + ": " + Counted(cells, "cell", "cells");
}

// The cells of a map that each side lets be walked on, and the ones that only the client does. Nothing for an
// entry without the two counts: attributes that failed, or that a cache of before the counts keeps. The
// server lets no cell through that the client does not (Mu/World/MapAttributes.hpp), so the third number is
// the difference; an index that says otherwise, which comes from outside, has only the two that it gives.
[[nodiscard]] std::string WalksText(const CacheEntry& entry) {
    const std::optional<std::uint64_t> client = CountOf(entry, convert::kCountAttributeClientWalks);
    const std::optional<std::uint64_t> server = CountOf(entry, convert::kCountAttributeServerWalks);
    if (!client || !server) {
        return {};
    }
    std::string text = CellsText(convert::kCountAttributeClientWalks, *client) +
                       CellsText(convert::kCountAttributeServerWalks, *server);
    if (*client >= *server) {
        text += CellsText("only the client walks", *client - *server);
    }
    return text;
}

// The line of a map: its file, how it ended, and then each number that is known of it.
[[nodiscard]] std::string MapLine(const CacheEntry& entry, bool keptBefore) {
    std::string line = entry.source + ": " + std::string(EndText(entry.outcome, keptBefore));
    if (const std::optional<std::uint64_t> bytes = BytesPerCellOf(entry)) {
        line += ", " + BytesPerCellText(*bytes);
    }
    return line + WalksText(entry);
}

// The attribute file of a map among the entries, by the numbers of its path.
struct FoundMap {
    formats::AttributeFileNumbers numbers;
    std::size_t entry = 0;
};

// The maps among the entries, in the order of the entries.
[[nodiscard]] std::vector<FoundMap> MapsFound(const InstallationCheck& check) {
    std::vector<FoundMap> maps;
    for (std::size_t at = 0; at < check.entries.size(); ++at) {
        if (const std::optional<formats::AttributeFileNumbers> numbers =
                app::AttributeFileNumbersOf(check.entries[at].source)) {
            maps.push_back(FoundMap{.numbers = *numbers, .entry = at});
        }
    }
    return maps;
}

// A line for each map, by its numbers. Two files with the same ones, whose paths differ only in the case,
// stay in the order of the entries.
[[nodiscard]] std::vector<std::string> MapLines(const InstallationCheck& check, std::vector<FoundMap> maps,
                                                const std::vector<bool>& kept) {
    std::ranges::stable_sort(
        maps, {}, [](const FoundMap& map) { return std::pair(map.numbers.folder, map.numbers.file); });
    std::vector<std::string> lines;
    lines.reserve(maps.size());
    for (const FoundMap& map : maps) {
        lines.push_back(MapLine(check.entries[map.entry], IsKept(&kept, map.entry)));
    }
    return lines;
}

} // namespace

bool IsAttributeCount(const CacheEntry& entry, const nexum::assets::CacheCount& count) {
    return std::ranges::find(kAttributeCountNames, std::string_view(count.name)) !=
               kAttributeCountNames.end() &&
           app::AttributeFileNumbersOf(entry.source).has_value();
}

void AddAttributeTotals(std::string& text, const InstallationCheck& check, const std::vector<bool>* kept) {
    std::map<std::uint64_t, ConversionOutcomes> byBytes{{1, {}}, {2, {}}};
    ConversionOutcomes notKnown;
    ConversionOutcomes all;
    for (const FoundMap& map : MapsFound(check)) {
        const CacheEntry& entry = check.entries[map.entry];
        const std::optional<std::uint64_t> bytes = BytesPerCellOf(entry);
        ConversionOutcomes& ofBytes = bytes ? byBytes[*bytes] : notKnown;
        ofBytes.Add(entry.outcome, IsKept(kept, map.entry));
        all.Add(entry.outcome, IsKept(kept, map.entry));
    }

    const bool import = kept != nullptr;
    AddLine(text, "The attributes of the maps, by bytes per cell:");
    for (const auto& [bytes, outcomes] : byBytes) {
        AddLine(text, "  " + BytesPerCellText(bytes) + ": " + outcomes.Text(import));
    }
    if (notKnown != ConversionOutcomes{}) {
        AddLine(text, "  not known: " + notKnown.Text(import));
    }
    AddLine(text, "  in all: " + all.Text(import));
}

void AddAttributes(std::string& text, const InstallationCheck& check, const std::vector<bool>& kept) {
    AddAttributeTotals(text, check, &kept);
    const std::vector<FoundMap> maps = MapsFound(check);
    std::vector<std::string> warnings;
    for (const FoundMap& map : maps) {
        std::ranges::move(WarningLines(check.entries[map.entry]), std::back_inserter(warnings));
    }
    AddList(text, "The attributes of each map:", MapLines(check, maps, kept));
    AddList(text, "The warnings of the attributes of the maps, by file:", warnings);
}

} // namespace muimport::report
