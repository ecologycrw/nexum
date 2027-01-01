#include "AttributesPart.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MapFiles.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using nexum::assets::CacheEntry;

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

// The numbers of the path of an attribute file.
[[nodiscard]] std::optional<MapFileNumbers> NumbersOf(std::string_view path) {
    const std::optional<formats::AttributeFileNumbers> numbers = app::AttributeFileNumbersOf(path);
    return numbers ? std::optional(MapFileNumbers(numbers->folder, numbers->file)) : std::nullopt;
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
    for (const MapFile& map : MapFilesOf(check, NumbersOf)) {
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
    const std::vector<MapFile> maps = MapFilesOf(check, NumbersOf);
    std::vector<std::string> lines;
    for (const MapFile& map : ByNumbers(maps)) {
        lines.push_back(MapLine(check.entries[map.entry], IsKept(&kept, map.entry)));
    }
    AddList(text, "The attributes of each map:", lines);
    AddList(text, "The warnings of the attributes of the maps, by file:", WarningsOfMapFiles(check, maps));
}

} // namespace muimport::report
