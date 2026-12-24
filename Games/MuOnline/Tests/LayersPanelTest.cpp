// The panel Layers of the map tool (CA-13 of slice 8, the part of the layers), in a shell with the panels
// Map, Maps and Layers, drawn by the GPU (MapShell.hpp): the colors of the panel, which are the ones of the
// map; how many cells each layer has, counted here by hand; each key, clicked as the platform would click it,
// which changes only its cells in the picture; and the cells where only the client walks, over all the
// others. The text is the one that ImGui shows, and the colors are the pixels that the GPU drew.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"

namespace {

using map_shell::ListOfMaps;
using map_shell::MapShell;
using map_test_cache::GridFile;
using mu::assets::AttributeGridNumbers;
using mu::maptool::LayersPanel;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using viewer_shell::Shows;

constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};

[[nodiscard]] Rgba8 PixelAt(const Image& picture, Vec2 place) {
    return picture.At(static_cast<std::uint32_t>(place.x), static_cast<std::uint32_t>(place.y));
}

[[nodiscard]] LayersPanel::LineMiddles MiddlesOf(const MapShell& tool, std::size_t line) {
    const std::optional<LayersPanel::LineMiddles> middles = tool.layers->Middles(line);
    REQUIRE(middles.has_value());
    return *middles;
}

// The pixels in the middle of the cells of a map of `columns` by `rows`, row by row from Y 0, with the
// pointer over none of them.
[[nodiscard]] std::vector<Rgba8> CellsOf(MapShell& tool, int columns, int rows) {
    tool.PointAt(Vec2{640.0F, 5.0F});
    const Image picture = tool.Picture();
    std::vector<Rgba8> cells;
    for (int y = 0; y < rows; ++y) {
        for (int x = 0; x < columns; ++x) {
            cells.push_back(PixelAt(picture, tool.view.MiddleOf(GridCell{.x = x, .y = y})));
        }
    }
    return cells;
}

// The background of the panel Map, beside a map that is smaller than it.
[[nodiscard]] Rgba8 Background(MapShell& tool) {
    const Vec2 corner = tool.view.Area().corner;
    return PixelAt(tool.Picture(), Vec2{corner.x + 2.0F, corner.y + 2.0F});
}

// One cell for each line of the panel but the last, in their order, written from the order of the plan: no
// ground, no passage, water, special height, action, safe zone, and the ground.
const std::vector<std::uint8_t> kOneOfEach{0x08, 0x04, 0x10, 0x40, 0x20, 0x01, 0x00};
constexpr int kOneOfEachColumns = 7;

// Every value that the file of a map may have, once: the cell (x, y) has the value y × 16 + x.
constexpr int kEveryColumns = 16;
constexpr int kEveryRows = 8;

[[nodiscard]] map_test_cache::CacheFile EveryValue(AttributeGridNumbers map) {
    std::vector<std::uint8_t> cells(std::size_t{kEveryColumns} * kEveryRows);
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
        cells[cell] = static_cast<std::uint8_t>(cell);
    }
    return GridFile(map, kEveryColumns, kEveryRows, std::move(cells));
}

// The values up to 127 where only the client walks, written from the description of the knowledge center: the
// mark of a character, the action and the special height, alone or together, with the safe zone or not.
const std::vector<std::size_t> kOnlyClient{2, 3, 32, 33, 34, 35, 64, 65, 66, 67, 96, 97, 98, 99};

} // namespace

TEST_CASE("[0008-CA-13] the panel Layers has the color, the name and the count of each layer, and its colors "
          "are the ones of the map") {
    // How many cells of each value, in a map of 11 by 3, and the counts by hand.
    const std::vector<std::pair<std::uint8_t, int>> values{
        {0x00, 1}, {0x02, 1}, {0x01, 2}, {0x04, 8}, {0x05, 1}, {0x08, 2}, {0x0C, 1},
        {0x10, 4}, {0x18, 1}, {0x20, 2}, {0x21, 2}, {0x44, 1}, {0x40, 5}, {0x61, 2}};
    std::vector<std::uint8_t> cells;
    for (const auto& [value, count] : values) {
        cells.insert(cells.end(), static_cast<std::size_t>(count), value);
    }
    REQUIRE(cells.size() == 33);
    MapShell tool({GridFile(kFirst, 11, 3, cells), GridFile(kSecond, kOneOfEachColumns, 1, kOneOfEach)},
                  ListOfMaps::WithoutACache);
    CHECK(tool.shell->IsPanelOpen("Layers"));
    tool.Open(kFirst);
    const std::string shown = tool.ShownText();
    INFO(shown);
    CHECK(Shows(shown, "33 células no mapa"));
    // 0x08, 0x0C and 0x18.
    CHECK(Shows(shown, "[x] sem chão |        4"));
    // 0x04, 0x05, 0x0C and 0x44.
    CHECK(Shows(shown, "[x] sem passagem |       11"));
    // 0x10 and 0x18.
    CHECK(Shows(shown, "[x] água |        5"));
    // 0x40, 0x44 and 0x61.
    CHECK(Shows(shown, "[x] altura especial |        8"));
    // 0x20, 0x21 and 0x61.
    CHECK(Shows(shown, "[x] ação |        6"));
    // 0x01, 0x05, 0x21 and 0x61.
    CHECK(Shows(shown, "[x] zona segura |        7"));
    // 0x00 and 0x02.
    CHECK(Shows(shown, "[x] chão |        2"));
    // 0x02, 0x20, 0x21, 0x40 and 0x61.
    CHECK(Shows(shown, "[ ] só o cliente anda |       12"));
    // The counts together are 43, more than the 33 cells, and the panel says why.
    CHECK(Shows(shown,
                "Uma célula com mais de um atributo conta em cada um deles: a soma pode passar do total "
                "do mapa."));

    // The same pixel in the panel and in a cell of the map.
    tool.Open(kSecond);
    const std::vector<Rgba8> onTheMap = CellsOf(tool, kOneOfEachColumns, 1);
    const Image picture = tool.Picture();
    for (std::size_t line = 0; line < onTheMap.size(); ++line) {
        CAPTURE(line);
        CHECK(PixelAt(picture, MiddlesOf(tool, line).color) == onTheMap[line]);
    }
}

TEST_CASE("[0008-CA-13] each key of the panel Layers takes its color from the map, and only its color, and "
          "gives it back") {
    std::vector<std::uint8_t> cells = kOneOfEach;
    // No passage and safe zone.
    cells.push_back(0x05);
    constexpr int kColumns = kOneOfEachColumns + 1;
    constexpr std::size_t kBoth = kOneOfEachColumns;
    constexpr std::size_t kNoPassageLine = 1;
    constexpr std::size_t kSafeZoneLine = 5;
    MapShell tool({GridFile(kFirst, kColumns, 1, cells)}, ListOfMaps::WithoutACache);
    tool.Open(kFirst);
    const std::vector<Rgba8> all = CellsOf(tool, kColumns, 1);
    const Rgba8 ground = all[LayersPanel::kGroundLine];
    const Rgba8 background = Background(tool);
    CHECK(ground != background);
    CHECK(all[kBoth] == all[kNoPassageLine]);

    for (std::size_t line = 0; line <= LayersPanel::kGroundLine; ++line) {
        CAPTURE(line);
        std::vector<Rgba8> expected = all;
        // A cell without its layer is ground, and the ground without its own is nothing at all.
        expected[line] = line == LayersPanel::kGroundLine ? background : ground;
        if (line == kNoPassageLine) {
            expected[kBoth] = all[kSafeZoneLine];
        }
        tool.Click(MiddlesOf(tool, line).key);
        CHECK(CellsOf(tool, kColumns, 1) == expected);
        tool.Click(MiddlesOf(tool, line).key);
        CHECK(CellsOf(tool, kColumns, 1) == all);
    }

    // Every one of them off: nothing of the map is left but its lines.
    for (std::size_t line = 0; line <= LayersPanel::kGroundLine; ++line) {
        tool.Click(MiddlesOf(tool, line).key);
    }
    CHECK(CellsOf(tool, kColumns, 1) == std::vector<Rgba8>(kColumns, background));
}

TEST_CASE("[0008-CA-13] \"só o cliente anda\" paints only the cells where the server would refuse the step, "
          "over every other color") {
    MapShell tool({EveryValue(kFirst)}, ListOfMaps::WithoutACache);
    tool.Open(kFirst);
    const std::vector<Rgba8> before = CellsOf(tool, kEveryColumns, kEveryRows);
    CHECK(Shows(tool.ShownText(), "[ ] só o cliente anda |       14"));

    const LayersPanel::LineMiddles line = MiddlesOf(tool, LayersPanel::kOnlyClientWalksLine);
    const Rgba8 color = PixelAt(tool.Picture(), line.color);
    CHECK(std::ranges::find(before, color) == before.end());
    tool.Click(line.key);
    CHECK(Shows(tool.ShownText(), "[x] só o cliente anda |       14"));
    const std::vector<Rgba8> after = CellsOf(tool, kEveryColumns, kEveryRows);
    std::vector<Rgba8> expected = before;
    for (const std::size_t value : kOnlyClient) {
        expected[value] = color;
    }
    CHECK(after == expected);

    // It needs no other layer.
    for (std::size_t other = 0; other <= LayersPanel::kGroundLine; ++other) {
        tool.Click(MiddlesOf(tool, other).key);
    }
    expected.assign(before.size(), Background(tool));
    for (const std::size_t value : kOnlyClient) {
        expected[value] = color;
    }
    CHECK(CellsOf(tool, kEveryColumns, kEveryRows) == expected);
}

TEST_CASE("[0008-CA-13] the layers stay as they were when another map opens, and the counts are the ones of "
          "the new map") {
    constexpr std::size_t kWaterLine = 2;
    MapShell tool({GridFile(kFirst, 2, 1, {0x10, 0x20}), GridFile(kSecond, 3, 1, {0x10, 0x20, 0x10})},
                  ListOfMaps::WithoutACache, map_test_cache::PathOf(kSecond));
    // Without a map, there is nothing to count, and the keys already work.
    tool.Frames(viewer_shell::kSettledFrames);
    std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Sem um mapa aberto, não há o que contar."));
    CHECK_FALSE(Shows(shown, "no mapa"));
    CHECK(Shows(shown, "[x] água"));
    tool.Click(MiddlesOf(tool, kWaterLine).key);
    CHECK(Shows(tool.ShownText(), "[ ] água"));

    tool.Open(kFirst);
    shown = tool.ShownText();
    CHECK(Shows(shown, "2 células no mapa"));
    CHECK(Shows(shown, "[ ] água |        1"));
    std::vector<Rgba8> cells = CellsOf(tool, 2, 1);
    const Image picture = tool.Picture();
    const Rgba8 ground = PixelAt(picture, MiddlesOf(tool, LayersPanel::kGroundLine).color);
    CHECK(cells.front() == ground);
    tool.Click(MiddlesOf(tool, LayersPanel::kOnlyClientWalksLine).key);
    const Rgba8 onlyClient =
        PixelAt(tool.Picture(), MiddlesOf(tool, LayersPanel::kOnlyClientWalksLine).color);

    // While the other map is read, nothing of the one before is counted.
    tool.opening.Open(kSecond);
    tool.cache.WaitForTheHeldReading();
    tool.Frame();
    shown = tool.ShownText();
    CHECK(Shows(shown, "Sem um mapa aberto, não há o que contar."));
    CHECK_FALSE(Shows(shown, "no mapa"));
    CHECK_FALSE(Shows(shown, "        1"));

    tool.cache.gate.open = true;
    tool.WaitForTheMap();
    shown = tool.ShownText();
    CHECK(Shows(shown, "3 células no mapa"));
    CHECK(Shows(shown, "[ ] água |        2"));
    CHECK(Shows(shown, "[x] só o cliente anda |        1"));
    cells = CellsOf(tool, 3, 1);
    CHECK(cells == std::vector<Rgba8>{ground, onlyClient, ground});
}
