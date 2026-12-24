// The choice of a cell in the map tool and its inspector (CA-13 of slice 8, the part of the Inspector), in a
// shell with the panel Map and the Inspector, drawn by the GPU (MapShell.hpp): the click that chooses the
// cell under the pointer, the drag that chooses none, the mark around the chosen cell, wherever the zoom and
// the drag put it, what the Inspector says of the cell and of the two rules, and the choice that goes with
// its map. The events are those that the platform would send, the expected places are worked out here by
// hand, and what the tool shows is read from the text of ImGui and from the pixels that the GPU drew.
#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Platform/Application.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"

namespace {

using map_shell::Close;
using map_shell::FirstPixelOf;
using map_shell::HasLine;
using map_shell::MapShell;
using map_shell::MiddleOf;
using map_shell::PixelAt;
using map_test_cache::GridFile;
using mu::assets::AttributeGridNumbers;
using mu::maptool::kChosenCellColor;
using mu::maptool::kChosenCellEdgeColor;
using mu::maptool::ScreenArea;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;

constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};

constexpr const char* kNothing = "Nada foi escolhido.";
constexpr const char* kOfAnotherMap = "A célula escolhida não é do mapa aberto.";

// The cell that is chosen in the map that is open.
[[nodiscard]] std::optional<GridCell> ChosenCell(const MapShell& tool) {
    const auto chosen = tool.choice->Cell(tool.opening.Asked());
    return chosen ? std::optional(chosen->cell) : std::nullopt;
}

// A map of 4 columns by 3 rows, whose cell (x, y) has the value y × 4 + x.
constexpr int kColumns = 4;
constexpr int kRows = 3;

[[nodiscard]] map_test_cache::CacheFile SmallMap(AttributeGridNumbers map) {
    return GridFile(map, kColumns, kRows, {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11});
}

// The middle of a cell of a small map, whole in the panel.
[[nodiscard]] Vec2 MiddleOfCell(const MapShell& tool, GridCell cell) {
    const Vec2 first = FirstPixelOf(tool.view.Area(), kColumns, kRows, cell);
    return Vec2{first.x + 16.0F, first.y + 16.0F};
}

// A map of 100 by 100 cells of ground, with water in one.
constexpr int kLargeSide = 100;
constexpr GridCell kWater{.x = 40, .y = 55};

[[nodiscard]] map_test_cache::CacheFile LargeMap() {
    std::vector<std::uint8_t> cells(std::size_t{kLargeSide} * kLargeSide);
    cells[(static_cast<std::size_t>(kWater.y) * kLargeSide) + static_cast<std::size_t>(kWater.x)] =
        mu::world::kWater;
    return GridFile(kFirst, kLargeSide, kLargeSide, std::move(cells));
}

[[nodiscard]] Rgba8 WaterColor() {
    return mu::maptool::ColorOfCell(mu::world::kWater, mu::maptool::LayersOn{});
}

// The pixels inside the mark, the first and the last ones included.
struct Inside {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;

    [[nodiscard]] int Width() const { return right - left + 1; }
    [[nodiscard]] int Height() const { return bottom - top + 1; }
};

[[nodiscard]] bool IsMark(const Image& picture, int x, int y) {
    return Close(PixelAt(picture, Vec2{static_cast<float>(x), static_cast<float>(y)}), kChosenCellColor);
}

// What the mark has inside, from a place in it: up to the first pixel of the light frame on each side.
[[nodiscard]] Inside InsideOfTheMark(const Image& picture, Vec2 place) {
    const int x = static_cast<int>(place.x);
    const int y = static_cast<int>(place.y);
    const int columns = static_cast<int>(picture.Width());
    const int rows = static_cast<int>(picture.Height());
    REQUIRE_FALSE(IsMark(picture, x, y));
    Inside inside{.left = x, .top = y, .right = x, .bottom = y};
    while (inside.left > 0 && !IsMark(picture, inside.left - 1, y)) {
        --inside.left;
    }
    while (inside.right + 1 < columns && !IsMark(picture, inside.right + 1, y)) {
        ++inside.right;
    }
    while (inside.top > 0 && !IsMark(picture, x, inside.top - 1)) {
        --inside.top;
    }
    while (inside.bottom + 1 < rows && !IsMark(picture, x, inside.bottom + 1)) {
        ++inside.bottom;
    }
    return inside;
}

// Whether the mark is whole around what it has inside: two light pixels, then a dark one, on each side and in
// the corners, and then no more of it.
void CheckFrames(const Image& picture, const Inside& inside) {
    const auto colorAt = [&picture](int x, int y) {
        return PixelAt(picture, Vec2{static_cast<float>(x), static_cast<float>(y)});
    };
    const int x = (inside.left + inside.right) / 2;
    const int y = (inside.top + inside.bottom) / 2;
    for (int away = 1; away <= 4; ++away) {
        CAPTURE(away);
        for (const Rgba8 pixel :
             {colorAt(inside.left - away, y), colorAt(inside.right + away, y), colorAt(x, inside.top - away),
              colorAt(x, inside.bottom + away), colorAt(inside.left - away, inside.top - away),
              colorAt(inside.right + away, inside.top - away),
              colorAt(inside.left - away, inside.bottom + away),
              colorAt(inside.right + away, inside.bottom + away)}) {
            CHECK(Close(pixel, kChosenCellColor) == (away <= 2));
            CHECK(Close(pixel, kChosenCellEdgeColor) == (away == 3));
        }
    }
}

// How many pixels of the light frame the panel Map has.
[[nodiscard]] int MarkPixels(MapShell& tool) {
    const Image picture = tool.Picture();
    const ScreenArea area = tool.view.Area();
    int count = 0;
    for (int y = 0; y < static_cast<int>(area.size.y); ++y) {
        for (int x = 0; x < static_cast<int>(area.size.x); ++x) {
            count += IsMark(picture, static_cast<int>(area.corner.x) + x, static_cast<int>(area.corner.y) + y)
                         ? 1
                         : 0;
        }
    }
    return count;
}

} // namespace

TEST_CASE("[0008-CA-13] a click on the map chooses the cell under the pointer, and the Inspector shows it") {
    MapShell tool({SmallMap(kFirst)});
    CHECK(tool.shell->IsPanelOpen("Inspector"));
    tool.Open(kFirst);
    CHECK(HasLine(tool.ShownLines(), kNothing));
    CHECK(MarkPixels(tool) == 0);

    tool.Click(MiddleOfCell(tool, GridCell{.x = 3, .y = 1}));
    CHECK(ChosenCell(tool) == GridCell{.x = 3, .y = 1});
    // The line under the map says the same cell.
    CHECK(viewer_shell::Shows(tool.ShownText(), "Célula (3, 1), valor 7"));
    const std::vector<std::string> shown = tool.ShownLines();
    CHECK(HasLine(shown, "Célula (3, 1)"));
    CHECK(HasLine(shown, "Mapa: World1, grade 1"));
    CHECK(HasLine(shown, "Valor: 7 (0x07)"));
    CHECK_FALSE(HasLine(shown, kNothing));

    // The first and the last pixel of a cell are its own, and the next ones are of the cells around it.
    const Vec2 first = FirstPixelOf(tool.view.Area(), kColumns, kRows, GridCell{.x = 1, .y = 1});
    const auto chosenAt = [&tool, first](float right, float down) {
        tool.Click(Vec2{first.x + right, first.y + down});
        return ChosenCell(tool);
    };
    CHECK(chosenAt(0.0F, 0.0F) == GridCell{.x = 1, .y = 1});
    CHECK(chosenAt(-1.0F, 0.0F) == GridCell{.x = 0, .y = 1});
    CHECK(chosenAt(0.0F, -1.0F) == GridCell{.x = 1, .y = 2});
    CHECK(chosenAt(31.0F, 31.0F) == GridCell{.x = 1, .y = 1});
    CHECK(chosenAt(32.0F, 31.0F) == GridCell{.x = 2, .y = 1});
    CHECK(chosenAt(31.0F, 32.0F) == GridCell{.x = 1, .y = 0});
    // The pointer may be between two pixels: the cell is the one of the pixel, as in the line.
    CHECK(chosenAt(31.9F, 31.9F) == GridCell{.x = 1, .y = 1});

    // A click that starts in a cell and ends in the next one chooses the one where the button goes up, which
    // is the one that the line says then.
    tool.Drag(Vec2{first.x + 30.0F, first.y + 16.0F}, Vec2{first.x + 33.0F, first.y + 16.0F});
    CHECK(ChosenCell(tool) == GridCell{.x = 2, .y = 1});
}

TEST_CASE("[0008-CA-13] a click beside the map, or out of the panel, leaves the choice as it was") {
    MapShell tool({SmallMap(kFirst)});
    tool.Open(kFirst);
    const Vec2 first = FirstPixelOf(tool.view.Area(), kColumns, kRows, GridCell{.x = 0, .y = 0});
    const Vec2 beside{first.x - 5.0F, first.y + 16.0F};
    tool.Click(beside);
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    tool.Click(MiddleOfCell(tool, GridCell{.x = 2, .y = 2}));
    REQUIRE(ChosenCell(tool) == GridCell{.x = 2, .y = 2});
    tool.Click(beside);
    CHECK(ChosenCell(tool) == GridCell{.x = 2, .y = 2});
    // The Inspector, at the right of the panel.
    tool.Click(Vec2{800.0F, 300.0F});
    CHECK(ChosenCell(tool) == GridCell{.x = 2, .y = 2});
}

TEST_CASE("[0008-CA-13] a drag moves the map and chooses nothing, however it ends") {
    MapShell tool({LargeMap()});
    tool.Open(kFirst);
    tool.view.SetPixelsPerCell(16.0F);
    tool.view.CenterOn(kWater);
    tool.Frame();
    const Vec2 middle = MiddleOf(tool.view.Area());

    // The map follows the pointer, so the same cell is under it at both ends of the drag.
    tool.Drag(middle, Vec2{middle.x + 80.0F, middle.y - 48.0F});
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    // There and back, to the pixel where it started.
    tool.PointAt(middle);
    tool.Give(viewer_shell::ButtonAt(nexum::platform::EventKind::MouseButtonPressed, middle));
    tool.PointAt(Vec2{middle.x + 40.0F, middle.y});
    tool.PointAt(middle);
    tool.Give(viewer_shell::ButtonAt(nexum::platform::EventKind::MouseButtonReleased, middle));
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    // So quick that the motion and the button that goes up come in the same frame.
    const Vec2 far{middle.x + 60.0F, middle.y + 60.0F};
    tool.PointAt(middle);
    tool.Give(viewer_shell::ButtonAt(nexum::platform::EventKind::MouseButtonPressed, middle));
    static_cast<void>(tool.shell->OnEvent(viewer_shell::PointerAt(far)));
    tool.Give(viewer_shell::ButtonAt(nexum::platform::EventKind::MouseButtonReleased, far));
    tool.Frames(2);
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    // The button goes up over another panel.
    tool.Drag(middle, Vec2{800.0F, 300.0F});
    CHECK_FALSE(tool.shell->Choice().Current().has_value());

    // A press that moves less than a drag of ImGui is a click, also right after a drag, and chooses the cell
    // where the button goes up. Then a drag leaves that choice as it was.
    tool.view.CenterOn(kWater);
    tool.Frame();
    tool.Drag(middle, Vec2{middle.x + 3.0F, middle.y + 2.0F});
    CHECK(ChosenCell(tool) == kWater);
    tool.Drag(middle, Vec2{middle.x + 80.0F, middle.y});
    CHECK(ChosenCell(tool) == kWater);
}

TEST_CASE("[0008-CA-13] the mark is around the chosen cell, with its color in sight, wherever the drag and "
          "the zoom put it") {
    MapShell tool({LargeMap()});
    tool.Open(kFirst);
    tool.view.SetPixelsPerCell(16.0F);
    tool.view.CenterOn(GridCell{.x = 50, .y = 50});
    tool.Frame();
    const Vec2 middle = MiddleOf(tool.view.Area());
    // 10 cells to the left of the middle and 5 above it.
    const Vec2 place{middle.x - 160.0F, middle.y - 80.0F};
    tool.Click(place);
    REQUIRE(ChosenCell(tool) == kWater);

    Image picture = tool.Picture();
    const Inside before = InsideOfTheMark(picture, place);
    CHECK(before.Width() == 16);
    CHECK(before.Height() == 16);
    CHECK(std::abs((static_cast<float>(before.left) + 8.0F) - place.x) <= 1.0F);
    CHECK(std::abs((static_cast<float>(before.top) + 8.0F) - place.y) <= 1.0F);
    CheckFrames(picture, before);
    // Every pixel inside but the lines at the left and at the top has the color of the cell.
    for (int y = before.top + 1; y <= before.bottom; ++y) {
        for (int x = before.left + 1; x <= before.right; ++x) {
            CHECK(Close(PixelAt(picture, Vec2{static_cast<float>(x), static_cast<float>(y)}), WaterColor()));
        }
    }

    // The mark goes with the drag.
    tool.Drag(middle, Vec2{middle.x + 96.0F, middle.y + 41.0F});
    picture = tool.Picture();
    const Vec2 moved{place.x + 96.0F, place.y + 41.0F};
    const Inside after = InsideOfTheMark(picture, moved);
    CHECK(after.left == before.left + 96);
    CHECK(after.top == before.top + 41);
    CHECK(after.Width() == 16);
    CHECK(after.Height() == 16);
    CheckFrames(picture, after);

    // Nearer and farther, around the cell: from 32 pixels to the whole map, the same frames.
    tool.TurnWheel(moved, 20.0F);
    picture = tool.Picture();
    Inside zoomed = InsideOfTheMark(picture, moved);
    CHECK(zoomed.Width() == 32);
    CHECK(zoomed.Height() == 32);
    CheckFrames(picture, zoomed);
    tool.TurnWheel(moved, -40.0F);
    const ScreenArea area = tool.view.Area();
    const float whole = area.size.y / static_cast<float>(kLargeSide);
    REQUIRE(whole < 5.0F);
    // The middle of the cell is 9.5 cells to the left of the middle of the map and 5.5 above it.
    const Vec2 far{std::floor(middle.x - (9.5F * whole)), std::floor(middle.y - (5.5F * whole))};
    picture = tool.Picture();
    zoomed = InsideOfTheMark(picture, far);
    CHECK(std::abs(static_cast<float>(zoomed.Width()) - whole) <= 1.0F);
    CHECK(std::abs(static_cast<float>(zoomed.Height()) - whole) <= 1.0F);
    CHECK(Close(PixelAt(picture, far), WaterColor()));
    CheckFrames(picture, zoomed);
}

TEST_CASE("[0008-CA-13] the mark shows around a cell smaller than a pixel, and never out of the map") {
    constexpr std::uint16_t kMost = 4096;
    MapShell tool({GridFile(kFirst, kMost, 1, std::vector<std::uint8_t>(kMost)),
                   GridFile(kSecond, kLargeSide, kLargeSide,
                            std::vector<std::uint8_t>(std::size_t{kLargeSide} * kLargeSide))});
    tool.Open(kFirst);
    const Vec2 middle = MiddleOf(tool.view.Area());
    REQUIRE(tool.view.PixelsPerCell() < 0.2F);
    // Three cells in a row, of which at most one has the middle of a pixel, near the middle of the panel.
    for (int cell = kMost / 2; cell < (kMost / 2) + 3; ++cell) {
        CAPTURE(cell);
        tool.choice->ChooseCell(tool.opening.Asked().opening, GridCell{.x = cell, .y = 0});
        tool.Frame();
        // 5 by 5 pixels of the light frame, without the one inside.
        CHECK(MarkPixels(tool) == 24);
        const Image picture = tool.Picture();
        int near = 0;
        for (int x = -4; x <= 4; ++x) {
            near += IsMark(picture, static_cast<int>(middle.x) + x, static_cast<int>(middle.y)) ? 1 : 0;
        }
        CHECK(near >= 4);
    }

    // A cell out of the panel has no mark in it.
    tool.Open(kSecond);
    tool.view.SetPixelsPerCell(32.0F);
    constexpr GridCell kCorner{.x = 0, .y = 0};
    tool.choice->ChooseCell(tool.opening.Asked().opening, kCorner);
    tool.view.CenterOn(GridCell{.x = 90, .y = 0});
    tool.Frame();
    CHECK(MarkPixels(tool) == 0);
    tool.view.CenterOn(kCorner);
    tool.Frame();
    CHECK(MarkPixels(tool) > 0);

    // The cell that the last pixels of the panel show, at the right of the text of the line under the map:
    // the mark ends where the map does, and is not over the line.
    tool.view.CenterOn(GridCell{.x = 50, .y = 50});
    tool.Frame();
    const ScreenArea area = tool.view.Area();
    const Vec2 last{area.corner.x + area.size.x - 60.0F, area.corner.y + area.size.y - 1.0F};
    tool.Click(last);
    REQUIRE(ChosenCell(tool).has_value());
    CHECK(MarkPixels(tool) > 0);
    const Image cut = tool.Picture();
    for (int down = 1; down < 16; ++down) {
        for (int x = -40; x <= 40; ++x) {
            const Vec2 place{last.x + static_cast<float>(x), last.y + static_cast<float>(down)};
            CHECK_FALSE(Close(PixelAt(cut, place), kChosenCellColor));
        }
    }
}

TEST_CASE("[0008-CA-13] the Inspector says the attributes of a cell in full and what each rule says, on the "
          "14 values of the plan, and warns where only the client walks") {
    struct Expected {
        std::uint8_t value;
        const char* hexadecimal;
        const char* names;
        bool client;
        bool server;
    };
    // The table of the plan ("as duas regras de andar"), and the names of the attributes in their order.
    const std::vector<Expected> table{
        {0, "0x00", "chão", true, true},
        {1, "0x01", "zona segura", true, true},
        {2, "0x02", "marca de personagem", true, false},
        {3, "0x03", "zona segura, marca de personagem", true, false},
        {4, "0x04", "sem passagem", false, false},
        {5, "0x05", "sem passagem, zona segura", false, false},
        {8, "0x08", "sem chão", false, false},
        {16, "0x10", "água", false, false},
        {32, "0x20", "ação", true, false},
        {33, "0x21", "ação, zona segura", true, false},
        {64, "0x40", "altura especial", true, false},
        {65, "0x41", "altura especial, zona segura", true, false},
        {96, "0x60", "altura especial, ação", true, false},
        {68, "0x44", "sem passagem, altura especial", false, false},
    };
    std::vector<std::uint8_t> cells;
    for (const Expected& expected : table) {
        cells.push_back(expected.value);
    }
    const auto columns = static_cast<std::uint16_t>(cells.size());
    MapShell tool({GridFile(kFirst, columns, 1, cells)});
    tool.Open(kFirst);
    // What the Inspector says does not follow the layers of color.
    for (const bool layers : {true, false}) {
        CAPTURE(layers);
        if (!layers) {
            tool.view.SetLayers({.attributes = 0, .ground = false});
        }
        for (std::size_t x = 0; x < table.size(); ++x) {
            const Expected& expected = table[x];
            CAPTURE(int{expected.value});
            const Vec2 first =
                FirstPixelOf(tool.view.Area(), columns, 1, GridCell{.x = static_cast<int>(x), .y = 0});
            tool.Click(Vec2{first.x + 16.0F, first.y + 16.0F});
            const std::vector<std::string> shown = tool.ShownLines();
            CHECK(HasLine(shown, "Célula (" + std::to_string(x) + ", 0)"));
            CHECK(HasLine(shown, "Valor: " + std::to_string(int{expected.value}) + " (" +
                                     expected.hexadecimal + ")"));
            CHECK(HasLine(shown, std::string("Atributos: ") + expected.names));
            const auto answer = [](bool walks) { return walks ? "anda" : "não anda"; };
            CHECK(HasLine(shown, std::string("Regra do cliente: ") + answer(expected.client)));
            CHECK(HasLine(shown, std::string("Regra do servidor: ") + answer(expected.server)));
            CHECK(
                HasLine(shown, "Atenção: só o cliente anda nesta célula, e o servidor recusaria o passo.") ==
                (expected.client && !expected.server));
        }
    }
}

TEST_CASE("[0008-CA-13] the choice of a cell goes with its map: while the next one is read, when it opens, "
          "and when the first one opens again") {
    MapShell tool({SmallMap(kFirst), SmallMap(kSecond)}, map_test_cache::PathOf(kSecond));
    tool.Open(kFirst);
    const GridCell cell{.x = 1, .y = 1};
    const Vec2 place = MiddleOfCell(tool, cell);
    tool.Click(place);
    REQUIRE(ChosenCell(tool) == cell);
    CHECK(MarkPixels(tool) > 0);
    // Asking for the map that is open changes nothing.
    tool.Open(kFirst);
    CHECK(ChosenCell(tool) == cell);

    // The other map is asked for: at once, the Inspector shows nothing of the cell.
    tool.opening.Open(kSecond);
    tool.cache.WaitForTheHeldReading();
    CHECK(viewer_shell::Shows(tool.ShownText(), kOfAnotherMap));
    tool.Frame();
    CHECK(HasLine(tool.ShownLines(), kNothing));
    tool.cache.gate.open = true;
    tool.WaitForTheMap();
    CHECK(HasLine(tool.ShownLines(), kNothing));
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    CHECK(MarkPixels(tool) == 0);
    tool.Click(place);
    CHECK(ChosenCell(tool) == cell);
    CHECK(HasLine(tool.ShownLines(), "Mapa: World2, grade 2"));

    // Read between two frames, so no frame of the tool is without a map.
    tool.opening.Open(kFirst);
    tool.cache.PollUntil([&tool] { return tool.opening.Asked().state == mu::maptool::AskedMapState::Open; });
    CHECK(viewer_shell::Shows(tool.ShownText(), kOfAnotherMap));
    CHECK_FALSE(ChosenCell(tool).has_value());
    tool.Frame();
    CHECK(HasLine(tool.ShownLines(), kNothing));
    CHECK(MarkPixels(tool) == 0);
}
