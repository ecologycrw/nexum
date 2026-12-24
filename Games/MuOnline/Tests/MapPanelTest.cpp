// The panel Map of the map tool (CA-12 of slice 8), in a shell of the authoring tools drawn by the GPU
// (MapShell.hpp): each cell in the color of its attribute, in its place, with sharp edges; the wheel, the
// drag and the pointer, as the platform would send them; the line under the map; and what the panel shows
// without a map. The expected places are worked out here by hand from the place of the panel, and what the
// panel drew is read back from the GPU and from the text of ImGui.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <string>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapImage.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPanel.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"

namespace {

namespace world = mu::world;
using map_shell::MapShell;
using map_test_cache::GridFile;
using map_test_cache::PathOf;
using mu::assets::AttributeGridNumbers;
using mu::maptool::kGroundColor;
using mu::maptool::LayersOn;
using mu::maptool::ScreenArea;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using nexum::render::TextureHandle;
using nexum::render::TextureSize;
using viewer_shell::Shows;

constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};

// The color that the plan gives to an attribute, by its bit.
[[nodiscard]] Rgba8 ColorOf(std::uint8_t bit) {
    for (const mu::maptool::AttributeLayer& layer : mu::maptool::kAttributeLayers) {
        if (layer.bit == bit) {
            return layer.color;
        }
    }
    FAIL("no layer has the bit ", int{bit});
    return {};
}

// Whether two pixels differ by at most one level in each channel, as the GPUs round.
[[nodiscard]] bool Close(Rgba8 actual, Rgba8 expected) {
    return std::abs(int{actual.r} - int{expected.r}) <= 1 && std::abs(int{actual.g} - int{expected.g}) <= 1 &&
           std::abs(int{actual.b} - int{expected.b}) <= 1 && std::abs(int{actual.a} - int{expected.a}) <= 1;
}

[[nodiscard]] Rgba8 PixelAt(const Image& picture, Vec2 place) {
    return picture.At(static_cast<std::uint32_t>(place.x), static_cast<std::uint32_t>(place.y));
}

// The middle of the panel, where the middle of a map that is whole is, rounded as the corner of the map is.
[[nodiscard]] Vec2 MiddleOf(const ScreenArea& area) {
    return Vec2{area.corner.x + (area.size.x / 2.0F), area.corner.y + (area.size.y / 2.0F)};
}

// The first pixel, at the top left, of a cell of a small map of `columns` by `rows` cells, whole in the
// middle of the panel at 32 pixels for each cell.
[[nodiscard]] Vec2 FirstPixelOf(const ScreenArea& area, int columns, int rows, GridCell cell) {
    const Vec2 middle = MiddleOf(area);
    const float left = std::floor(middle.x - (16.0F * static_cast<float>(columns)) + 0.5F);
    const float bottom = std::floor(middle.y + (16.0F * static_cast<float>(rows)) + 0.5F);
    return Vec2{left + (32.0F * static_cast<float>(cell.x)),
                bottom - (32.0F * static_cast<float>(cell.y + 1))};
}

// The texture of the overlay with the size of a map, or nothing when the overlay draws none.
[[nodiscard]] std::optional<TextureHandle> TextureOfMap(const MapShell& tool, TextureSize size) {
    for (const nexum::render::OverlayCommand& command : tool.overlay.Commands()) {
        if (tool.textures.SizeOf(command.texture) == std::optional{size}) {
            return command.texture;
        }
    }
    return std::nullopt;
}

// How many pixels in a row, around `place` and along its line of the picture, have the color.
[[nodiscard]] int WidthOf(const Image& picture, Vec2 place, Rgba8 color) {
    const auto row = static_cast<std::uint32_t>(place.y);
    const auto start = static_cast<std::uint32_t>(place.x);
    int width = 0;
    for (std::uint32_t x = start; x < picture.Width() && Close(picture.At(x, row), color); ++x) {
        ++width;
    }
    for (std::uint32_t x = start; x > 0 && Close(picture.At(x - 1, row), color); --x) {
        ++width;
    }
    return width;
}

// A map of ground with one cell of water.
[[nodiscard]] map_test_cache::CacheFile MapWithWater(AttributeGridNumbers map, std::uint16_t columns,
                                                     std::uint16_t rows, GridCell water) {
    std::vector<std::uint8_t> cells(std::size_t{columns} * rows);
    cells[(static_cast<std::size_t>(water.y) * columns) + static_cast<std::size_t>(water.x)] = world::kWater;
    return GridFile(map, columns, rows, std::move(cells));
}

// A map of 4 columns by 3 rows with every attribute, row by row from Y 0. No row and no column is the same
// backwards, so a map that is turned or mirrored shows.
constexpr int kColumns = 4;
constexpr int kRows = 3;
constexpr std::array<std::uint8_t, 12> kEveryAttribute{
    0x01, 0x04, 0x08, 0x10, //
    0x20, 0x40, 0x00, 0x05, //
    0x02, 0x50, 0x18, 0x80,
};

[[nodiscard]] map_test_cache::CacheFile EveryAttributeFile(AttributeGridNumbers map) {
    return GridFile(map, kColumns, kRows,
                    std::vector<std::uint8_t>(kEveryAttribute.begin(), kEveryAttribute.end()));
}

// The color of each cell of kEveryAttribute, written from the order of the plan.
[[nodiscard]] std::array<Rgba8, 12> ColorsOfEveryAttribute() {
    return {ColorOf(world::kSafeZone),
            ColorOf(world::kNoPassage),
            ColorOf(world::kNoGround),
            ColorOf(world::kWater),
            ColorOf(world::kAction),
            ColorOf(world::kSpecialHeight),
            kGroundColor,
            ColorOf(world::kNoPassage),
            kGroundColor,
            ColorOf(world::kWater),
            ColorOf(world::kNoGround),
            kGroundColor};
}

} // namespace

TEST_CASE("[0008-CA-12] the image of a map has a pixel for each cell, with X to the right and Y up") {
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(
        3, 2, std::vector<std::uint8_t>{0x01, 0x04, 0x08, 0x10, 0x20, 0x00});
    REQUIRE(grid.has_value());
    const Image image = mu::maptool::PaintCells(*grid, LayersOn{});
    REQUIRE(image.Width() == 3);
    REQUIRE(image.Height() == 2);
    // The top row of the image is the last one of the map.
    CHECK(image.At(0, 0) == ColorOf(world::kWater));
    CHECK(image.At(1, 0) == ColorOf(world::kAction));
    CHECK(image.At(2, 0) == kGroundColor);
    CHECK(image.At(0, 1) == ColorOf(world::kSafeZone));
    CHECK(image.At(1, 1) == ColorOf(world::kNoPassage));
    CHECK(image.At(2, 1) == ColorOf(world::kNoGround));
}

TEST_CASE("[0008-CA-12] the panel Map draws each cell in the color of its attribute, in its place, with X to "
          "the right, Y up and sharp edges, on a map that is not a square") {
    MapShell tool({EveryAttributeFile(kFirst)});
    CHECK(tool.shell->IsPanelOpen("Map"));
    tool.Open(kFirst);
    const ScreenArea area = tool.view.Area();
    // The panel is the center of the shell, and here all of it.
    CHECK(area.size.x > 600.0F);
    CHECK(area.size.y > 400.0F);
    const Image picture = tool.Picture();
    const std::array<Rgba8, 12> colors = ColorsOfEveryAttribute();
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kColumns; ++x) {
            CAPTURE(x);
            CAPTURE(y);
            const Vec2 first = FirstPixelOf(area, kColumns, kRows, GridCell{.x = x, .y = y});
            const Rgba8 color = colors[static_cast<std::size_t>((y * kColumns) + x)];
            // Every pixel of the cell but the lines at its left and at its top.
            int different = 0;
            for (int row = 1; row < 32; ++row) {
                for (int column = 1; column < 32; ++column) {
                    const Vec2 place{first.x + static_cast<float>(column), first.y + static_cast<float>(row)};
                    different += Close(PixelAt(picture, place), color) ? 0 : 1;
                }
            }
            CHECK(different == 0);
            // The lines are darker than the cell.
            CHECK(PixelAt(picture, Vec2{first.x, first.y + 16.0F}).g < color.g);
            CHECK(PixelAt(picture, Vec2{first.x + 16.0F, first.y}).g < color.g);
        }
    }
    // Around the map, the background of the panel.
    const Rgba8 background = PixelAt(picture, area.corner);
    const Vec2 corner = FirstPixelOf(area, kColumns, kRows, GridCell{.x = 0, .y = kRows - 1});
    CHECK(PixelAt(picture, Vec2{corner.x - 2.0F, corner.y + 16.0F}) == background);
    CHECK(PixelAt(picture, Vec2{corner.x + 16.0F, corner.y - 2.0F}) == background);
    CHECK_FALSE(Close(background, kGroundColor));
}

TEST_CASE("[0008-CA-12] the line under the map says the place of the cell under the pointer, its value and "
          "its attributes in full") {
    MapShell tool({EveryAttributeFile(kFirst)});
    tool.Open(kFirst);
    const ScreenArea area = tool.view.Area();
    CHECK(Shows(tool.ShownText(), "4 × 3 células. Passe o ponteiro sobre uma delas."));

    const auto textOver = [&tool, &area](GridCell cell, float right, float down) {
        const Vec2 first = FirstPixelOf(area, kColumns, kRows, cell);
        tool.PointAt(Vec2{first.x + right, first.y + down});
        return tool.ShownText();
    };
    CHECK(Shows(textOver(GridCell{.x = 0, .y = 0}, 16.0F, 16.0F), "Célula (0, 0), valor 1: zona segura"));
    CHECK(Shows(textOver(GridCell{.x = 3, .y = 1}, 16.0F, 16.0F),
                "Célula (3, 1), valor 5: sem passagem, zona segura"));
    CHECK(Shows(textOver(GridCell{.x = 2, .y = 1}, 16.0F, 16.0F), "Célula (2, 1), valor 0: chão"));
    CHECK(Shows(textOver(GridCell{.x = 0, .y = 2}, 16.0F, 16.0F),
                "Célula (0, 2), valor 2: marca de personagem"));
    // The first and the last pixel of a cell.
    CHECK(Shows(textOver(GridCell{.x = 1, .y = 2}, 0.0F, 0.0F),
                "Célula (1, 2), valor 80: água, altura especial"));
    CHECK(Shows(textOver(GridCell{.x = 1, .y = 2}, 31.0F, 31.0F),
                "Célula (1, 2), valor 80: água, altura especial"));
    // Beside the map, inside the panel, there is no cell.
    const std::string beside = textOver(GridCell{.x = 0, .y = 0}, -1.0F, 16.0F);
    CHECK(Shows(beside, "4 × 3 células."));
    CHECK_FALSE(Shows(beside, "Célula ("));
}

TEST_CASE("[0008-CA-12] the wheel goes nearer and farther around the pointer, between the whole map and 32 "
          "pixels for each cell") {
    constexpr GridCell kWater{.x = 50, .y = 12};
    MapShell tool({MapWithWater(kFirst, 80, 40, kWater)});
    tool.Open(kFirst);
    const ScreenArea area = tool.view.Area();
    const Rgba8 water = ColorOf(world::kWater);
    // The whole map is as wide as the panel.
    const float farthest = area.size.x / 80.0F;
    REQUIRE(farthest < 8.0F);
    const Vec2 middle = MiddleOf(area);
    const Vec2 pointer{std::floor(middle.x + ((50.5F - 40.0F) * farthest)),
                       std::floor(middle.y - ((12.5F - 20.0F) * farthest))};
    CHECK(Close(PixelAt(tool.Picture(), pointer), water));

    // One step: a cell is 1.25 times as wide, and the same cell is under the pointer.
    tool.TurnWheel(pointer, 1.0F);
    Image picture = tool.Picture();
    CHECK(Close(PixelAt(picture, pointer), water));
    CHECK(WidthOf(picture, pointer, water) == doctest::Approx(farthest * 1.25F).epsilon(0.2));
    CHECK(Shows(tool.ShownText(), "Célula (50, 12), valor 16: água"));
    // Up to 32 pixels, one of them the line.
    for (int turn = 0; turn < 20; ++turn) {
        tool.TurnWheel(pointer, 1.0F);
    }
    picture = tool.Picture();
    CHECK(Close(PixelAt(picture, pointer), water));
    CHECK(WidthOf(picture, pointer, water) == 31);
    // The map now goes on under the menu, where the pointer is over no cell.
    tool.PointAt(Vec2{300.0F, 5.0F});
    CHECK(Shows(tool.ShownText(), "80 × 40 células."));
    CHECK_FALSE(Shows(tool.ShownText(), "Célula ("));

    // Back to the whole map, and no farther.
    for (int turn = 0; turn < 20; ++turn) {
        tool.TurnWheel(pointer, -1.0F);
    }
    picture = tool.Picture();
    CHECK(Close(PixelAt(picture, pointer), water));
    CHECK(WidthOf(picture, pointer, water) == doctest::Approx(farthest).epsilon(0.2));
    const float row = middle.y;
    CHECK(Close(PixelAt(picture, Vec2{area.corner.x + 1.0F, row}), kGroundColor));
    CHECK(Close(PixelAt(picture, Vec2{area.corner.x + area.size.x - 2.0F, row}), kGroundColor));

    // Over the menu, outside the map, the wheel changes nothing.
    tool.TurnWheel(Vec2{300.0F, 5.0F}, 3.0F);
    CHECK(tool.Picture().At(static_cast<std::uint32_t>(pointer.x), static_cast<std::uint32_t>(pointer.y)) ==
          PixelAt(picture, pointer));
}

TEST_CASE("[0008-CA-12] a drag moves the map with the pointer, and a click does not") {
    constexpr GridCell kWater{.x = 30, .y = 30};
    MapShell tool({MapWithWater(kFirst, 64, 64, kWater)});
    tool.Open(kFirst);
    tool.view.SetPixelsPerCell(16.0F);
    tool.view.CenterOn(kWater);
    tool.Frame();
    const Rgba8 water = ColorOf(world::kWater);
    const Vec2 from = MiddleOf(tool.view.Area());
    tool.PointAt(from);
    const Image before = tool.Picture();
    CHECK(Close(PixelAt(before, from), water));

    // A click, whose pointer moves less than a drag of ImGui, and stays over the same cell: not one pixel
    // changes.
    tool.Drag(from, Vec2{from.x + 3.0F, from.y + 2.0F});
    CHECK(tool.Picture() == before);
    CHECK(Shows(tool.ShownText(), "Célula (30, 30)"));

    // 8 cells to the right and 5 up.
    const Vec2 to{from.x + 128.0F, from.y - 80.0F};
    tool.Drag(from, to);
    const Image picture = tool.Picture();
    CHECK(Close(PixelAt(picture, to), water));
    CHECK(WidthOf(picture, to, water) == 15);
    CHECK(Close(PixelAt(picture, from), kGroundColor));
    CHECK(Shows(tool.ShownText(), "Célula (30, 30), valor 16: água"));

    // The button is up: the pointer moves and the map does not.
    tool.PointAt(from);
    CHECK(Close(PixelAt(tool.Picture(), to), water));
}

TEST_CASE("[0008-CA-12] the lines between the cells show from 8 pixels for each cell on") {
    MapShell tool({GridFile(kFirst, 100, 100, std::vector<std::uint8_t>(std::size_t{100} * 100))});
    tool.Open(kFirst);
    const Vec2 middle = MiddleOf(tool.view.Area());
    // The pixels of 80 in a row that are darker than the ground.
    const auto linesAt = [&tool, middle](float pixels) {
        tool.view.SetPixelsPerCell(pixels);
        tool.view.CenterOn(GridCell{.x = 50, .y = 50});
        tool.Frame();
        const Image picture = tool.Picture();
        int lines = 0;
        for (int column = 0; column < 80; ++column) {
            const Vec2 place{std::floor(middle.x) + static_cast<float>(column), std::floor(middle.y) + 1.0F};
            lines += Close(PixelAt(picture, place), kGroundColor) ? 0 : 1;
        }
        return lines;
    };
    CHECK(linesAt(7.9F) == 0);
    CHECK(linesAt(8.0F) == 10);
    CHECK(linesAt(16.0F) == 5);
}

TEST_CASE("[0008-CA-12] the image goes to the GPU only when the map or the layers change, and the old one "
          "goes back to the store") {
    MapShell tool({EveryAttributeFile(kFirst), GridFile(kSecond, 2, 5, std::vector<std::uint8_t>(10))});
    tool.Open(kFirst);
    constexpr TextureSize kFirstSize{.width = kColumns, .height = kRows};
    const std::optional<TextureHandle> sent = TextureOfMap(tool, kFirstSize);
    REQUIRE(sent.has_value());
    const std::uint32_t count = tool.textures.Count();
    const Vec2 middle = MiddleOf(tool.view.Area());
    tool.Frames(5);
    tool.TurnWheel(middle, -1.0F);
    tool.Drag(middle, Vec2{middle.x + 40.0F, middle.y});
    CHECK(TextureOfMap(tool, kFirstSize) == sent);
    CHECK(tool.textures.Count() == count);

    // A layer goes off: another image, in which its cells are ground.
    tool.view.SetLayers(LayersOn{.attributes = static_cast<std::uint8_t>(0xFF & ~world::kSafeZone)});
    tool.view.ZoomAround(middle, -1.0F);
    tool.Frame();
    const std::optional<TextureHandle> repainted = TextureOfMap(tool, kFirstSize);
    REQUIRE(repainted.has_value());
    CHECK(repainted != sent);
    CHECK_FALSE(tool.textures.SizeOf(*sent).has_value());
    CHECK(tool.textures.Count() == count);
    const Vec2 safe = FirstPixelOf(tool.view.Area(), kColumns, kRows, GridCell{.x = 0, .y = 0});
    CHECK(Close(PixelAt(tool.Picture(), Vec2{safe.x + 16.0F, safe.y + 16.0F}), kGroundColor));

    // Another map, and then none, when the tool goes.
    tool.Open(kSecond);
    const std::optional<TextureHandle> second = TextureOfMap(tool, TextureSize{.width = 2, .height = 5});
    REQUIRE(second.has_value());
    CHECK_FALSE(tool.textures.SizeOf(*repainted).has_value());
    CHECK(tool.textures.Count() == count);
    tool.shell.reset();
    CHECK_FALSE(tool.textures.SizeOf(*second).has_value());
}

TEST_CASE("[0008-CA-12] while a map is read, the panel shows nothing of the one before") {
    MapShell tool({EveryAttributeFile(kFirst), GridFile(kSecond, 1, 2, {0x10, 0x10})}, PathOf(kSecond));
    CHECK(Shows(tool.ShownText(), "Nenhum mapa aberto."));
    tool.Open(kFirst);
    const std::optional<TextureHandle> before =
        TextureOfMap(tool, TextureSize{.width = kColumns, .height = kRows});
    REQUIRE(before.has_value());
    const Vec2 middle = MiddleOf(tool.view.Area());
    tool.PointAt(middle);

    tool.opening.Open(kSecond);
    tool.cache.WaitForTheHeldReading();
    tool.Frame();
    const std::string reading = tool.ShownText();
    CHECK(Shows(reading, "Lendo o mapa..."));
    CHECK_FALSE(Shows(reading, "élula"));
    tool.Frame();
    CHECK_FALSE(tool.textures.SizeOf(*before).has_value());
    const Image picture = tool.Picture();
    int colored = 0;
    for (const Rgba8 pixel : picture.Pixels()) {
        for (const Rgba8 color : ColorsOfEveryAttribute()) {
            colored += Close(pixel, color) ? 1 : 0;
        }
    }
    CHECK(colored == 0);

    tool.cache.gate.open = true;
    tool.Open(kSecond);
    const Vec2 first = FirstPixelOf(tool.view.Area(), 1, 2, GridCell{.x = 0, .y = 1});
    CHECK(Close(PixelAt(tool.Picture(), Vec2{first.x + 16.0F, first.y + 16.0F}), ColorOf(world::kWater)));
}

TEST_CASE("[0008-CA-12] a map that does not open leaves the reason in the panel, and another one opens") {
    MapShell tool({EveryAttributeFile(kFirst)});
    tool.Open(kSecond);
    const std::string refused = tool.ShownText();
    CHECK(Shows(refused, "O mapa não abriu: could not read the map attributes/world2/terrain2.nxcells"));
    tool.Open(kFirst);
    CHECK(Shows(tool.ShownText(), "4 × 3 células."));
}

TEST_CASE("[0008-CA-12] an image that the store refuses leaves the reason in the panel and in the log, and "
          "the tool goes on") {
    // Room for the letters of ImGui and for one texture, which the test takes.
    MapShell tool({EveryAttributeFile(kFirst)}, {}, 2);
    tool.Frames(viewer_shell::kSettledFrames);
    const auto other = tool.textures.Upload(Image(1, 1));
    REQUIRE_MESSAGE(other.has_value(), (other ? "" : other.error().message));
    const auto refusal = tool.textures.Upload(Image(1, 1));
    REQUIRE_FALSE(refusal.has_value());

    tool.Open(kFirst);
    tool.Frames(5);
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "A placa de vídeo recusou a imagem do mapa: "));
    CHECK_FALSE(Shows(shown, "células."));
    // Asked once, and not at every frame.
    CHECK(tool.cache.Lines() ==
          std::vector<std::string>{
              "the map attributes/world1/terrain1.nxcells is open, with 4 x 3 cells",
              "warning: the image of the map attributes/world1/terrain1.nxcells did not go to the GPU: " +
                  refusal.error().message});

    // With room again, a change of the layers asks for it again.
    CHECK(tool.textures.Release(*other));
    tool.view.SetLayers(LayersOn{.attributes = world::kWater});
    tool.Frames(2);
    CHECK(Shows(tool.ShownText(), "4 × 3 células."));
}

TEST_CASE("[0008-CA-12] a map opened again after another one is shown anew, even when no frame saw the other "
          "one") {
    MapShell tool({MapWithWater(kFirst, 80, 40, GridCell{.x = 1, .y = 1}), EveryAttributeFile(kSecond)});
    tool.Open(kFirst);
    const std::optional<TextureHandle> before = TextureOfMap(tool, TextureSize{.width = 80, .height = 40});
    REQUIRE(before.has_value());
    const float whole = tool.view.PixelsPerCell();
    tool.view.SetPixelsPerCell(20.0F);
    tool.Frame();
    tool.opening.Open(kSecond);
    tool.Open(kFirst);
    const std::optional<TextureHandle> after = TextureOfMap(tool, TextureSize{.width = 80, .height = 40});
    REQUIRE(after.has_value());
    CHECK(after != before);
    CHECK(tool.view.PixelsPerCell() == whole);
}

TEST_CASE("[0008-CA-12] a map of the largest side is whole in the panel, and its last cell can be reached") {
    constexpr std::uint16_t kMost = 4096;
    std::vector<std::uint8_t> cells(kMost);
    cells.back() = world::kWater;
    MapShell tool({GridFile(kFirst, kMost, 1, cells), GridFile(kSecond, 1, kMost, cells)});
    const Rgba8 water = ColorOf(world::kWater);

    tool.Open(kFirst);
    const Vec2 middle = MiddleOf(tool.view.Area());
    CHECK(Shows(tool.ShownText(), "4096 × 1 células."));
    tool.view.SetPixelsPerCell(32.0F);
    tool.view.CenterOn(GridCell{.x = kMost - 1, .y = 0});
    tool.Frame();
    Image picture = tool.Picture();
    CHECK(Close(PixelAt(picture, middle), water));
    CHECK(WidthOf(picture, middle, water) == 31);
    CHECK(Close(PixelAt(picture, Vec2{middle.x - 32.0F, middle.y}), kGroundColor));
    tool.PointAt(middle);
    CHECK(Shows(tool.ShownText(), "Célula (4095, 0), valor 16: água"));

    tool.Open(kSecond);
    tool.view.SetPixelsPerCell(32.0F);
    tool.view.CenterOn(GridCell{.x = 0, .y = kMost - 1});
    tool.Frame();
    picture = tool.Picture();
    CHECK(Close(PixelAt(picture, middle), water));
    CHECK(Close(PixelAt(picture, Vec2{middle.x, middle.y + 32.0F}), kGroundColor));
    CHECK(Shows(tool.ShownText(), "Célula (0, 4095), valor 16: água"));
}

TEST_CASE("[0008-CA-12] a panel with no room for the map draws nothing, and the tool goes on") {
    MapShell tool({EveryAttributeFile(kFirst)});
    tool.Open(kFirst);
    for (const std::uint32_t side : {1U, 20U, 40U, 60U}) {
        CAPTURE(side);
        tool.Frame(nexum::platform::PixelSize{.width = side, .height = side});
    }
    tool.Frames(viewer_shell::kSettledFrames);
    CHECK(Shows(tool.ShownText(), "4 × 3 células."));
}
