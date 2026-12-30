#include "GroundPart.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MapFiles.hpp"
#include "MuImport/App/CacheNames.hpp"
#include "MuImport/Convert/GroundConversion.hpp"
#include "MuImport/Formats/Ground/GroundFile.hpp"
#include "MuImport/Text/MessageText.hpp"
#include "ReportText.hpp"

namespace muimport::report {

namespace {

using app::InstallationCheck;
using convert::GroundLayer;
using convert::GroundTexture;
using nexum::assets::CacheCount;
using nexum::assets::CacheEntry;

// The ground file of a map has the number of its folder.
[[nodiscard]] std::optional<MapFileNumbers> NumbersOf(std::string_view path) {
    const std::optional<std::uint32_t> number = app::GroundFileNumberOf(path);
    return number ? std::optional(MapFileNumbers(*number, *number)) : std::nullopt;
}

[[nodiscard]] std::string CellsText(std::uint64_t cells) {
    return Counted(cells, "cell", "cells");
}

[[nodiscard]] std::string TextureText(GroundTexture texture) {
    if (texture.layer == GroundLayer::Upper && texture.number == formats::kNoUpperGroundTexture) {
        return "none";
    }
    return "texture " + Number(texture.number);
}

// The line of a layer of a map: each texture with its cells, in the order of the counts of the entry, which
// is the one of the numbers. Nothing for an entry without a count of the layer.
void AddLayerLine(std::vector<std::string>& lines, const CacheEntry& entry, GroundLayer layer,
                  std::string_view name) {
    std::string textures;
    for (const CacheCount& count : entry.counts) {
        const std::optional<GroundTexture> texture = convert::GroundTextureOfCount(count.name);
        if (texture && texture->layer == layer) {
            textures +=
                (textures.empty() ? "" : ", ") + TextureText(*texture) + ": " + CellsText(count.value);
        }
    }
    if (!textures.empty()) {
        lines.push_back("  " + std::string(name) + " layer: " + textures);
    }
}

// The lines of a map: its file, how it ended and the cells where its textures mix, and then its layers.
void AddMapLines(std::vector<std::string>& lines, const CacheEntry& entry, bool keptBefore) {
    std::string line = entry.source + ": " + std::string(EndText(entry.outcome, keptBefore));
    if (const std::optional<std::uint64_t> mixed = CountOf(entry, convert::kCountGroundMixedCells)) {
        line += ", the two textures mix in " + CellsText(*mixed);
    }
    lines.push_back(line);
    AddLayerLine(lines, entry, GroundLayer::Lower, "lower");
    AddLayerLine(lines, entry, GroundLayer::Upper, "upper");
}

} // namespace

bool IsGroundCount(const CacheEntry& entry, const CacheCount& count) {
    return (count.name == convert::kCountGroundMixedCells || convert::GroundTextureOfCount(count.name)) &&
           app::GroundFileNumberOf(entry.source).has_value();
}

void AddGroundTotals(std::string& text, const InstallationCheck& check, const std::vector<bool>* kept) {
    ConversionOutcomes all;
    for (const MapFile& map : MapFilesOf(check, NumbersOf)) {
        all.Add(check.entries[map.entry].outcome, IsKept(kept, map.entry));
    }
    AddLine(text, "The ground of the maps:");
    AddLine(text, "  in all: " + all.Text(kept != nullptr));
}

void AddGround(std::string& text, const InstallationCheck& check, const std::vector<bool>& kept) {
    AddGroundTotals(text, check, &kept);
    const std::vector<MapFile> maps = MapFilesOf(check, NumbersOf);
    std::vector<std::string> lines;
    for (const MapFile& map : ByNumbers(maps)) {
        AddMapLines(lines, check.entries[map.entry], IsKept(&kept, map.entry));
    }
    AddList(text, "The ground of each map, with the cells of each texture:", lines);
    AddList(text, "The warnings of the ground of the maps, by file:", WarningsOfMapFiles(check, maps));
}

} // namespace muimport::report
