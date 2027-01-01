// The view of a map in the map tool (CA-12 of slice 8), with nothing of ImGui and without the GPU: where each
// cell is on the screen, with the numbers of the plan ("Suficiência das descrições"), the two limits of the
// zoom, the zoom around the pointer, the drag, and maps of any size. The expected places are worked out here
// by hand, and not with the functions of the view.
#include <doctest/doctest.h>

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace {

using mu::maptool::AskedMap;
using mu::maptool::AskedMapState;
using mu::maptool::CellRange;
using mu::maptool::MapView;
using mu::maptool::ScreenArea;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;

// An area whose middle is the place (400, 300).
constexpr ScreenArea kArea{.corner = {100.0F, 50.0F}, .size = {600.0F, 500.0F}};

[[nodiscard]] AskedMap OpenMap(std::uint16_t columns, std::uint16_t rows, std::uint64_t opening = 1) {
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(
        columns, rows, std::vector<std::uint8_t>(std::size_t{columns} * rows));
    REQUIRE(grid.has_value());
    AskedMap asked;
    asked.state = AskedMapState::Open;
    asked.opening = opening;
    asked.grid = std::move(*grid);
    return asked;
}

[[nodiscard]] MapView ViewOf(std::uint16_t columns, std::uint16_t rows, ScreenArea area = kArea) {
    MapView view;
    view.Follow(OpenMap(columns, rows));
    view.SetArea(area);
    return view;
}

// Whether a place is the expected one, up to the rounding of the sums, which is not the same on every
// processor: about a thousandth of a pixel at the place 0, where Approx alone has almost no room.
void CheckPlace(Vec2 place, float x, float y) {
    constexpr double kPixels = 100.0;
    CHECK(place.x == doctest::Approx(x).scale(kPixels));
    CHECK(place.y == doctest::Approx(y).scale(kPixels));
}

// Whether a place is where it was expected, up to the rounding to a whole pixel.
void CheckNear(Vec2 place, Vec2 expected) {
    CAPTURE(place.x);
    CAPTURE(place.y);
    CHECK(std::abs(place.x - expected.x) <= 0.6F);
    CHECK(std::abs(place.y - expected.y) <= 0.6F);
}

} // namespace

TEST_CASE("[0008-CA-12] the examples of the plan: at 8 pixels for each cell, with the cell (128, 128) in the "
          "middle, the cell (130, 128) is 16 pixels to the right and the cell (128, 130) 16 pixels above") {
    MapView view = ViewOf(256, 256);
    view.SetPixelsPerCell(8.0F);
    view.CenterOn(GridCell{.x = 128, .y = 128});
    CHECK(view.PixelsPerCell() == 8.0F);
    CheckPlace(view.MiddleOf(GridCell{.x = 128, .y = 128}), 400.0F, 300.0F);
    CheckPlace(view.MiddleOf(GridCell{.x = 130, .y = 128}), 416.0F, 300.0F);
    CheckPlace(view.MiddleOf(GridCell{.x = 128, .y = 130}), 400.0F, 284.0F);
    // The other way round: the 8 × 8 pixels of a cell, from its first to its last.
    CHECK(view.CellAt(Vec2{412.5F, 296.5F}) == std::optional{GridCell{.x = 130, .y = 128}});
    CHECK(view.CellAt(Vec2{419.5F, 303.5F}) == std::optional{GridCell{.x = 130, .y = 128}});
    CHECK(view.CellAt(Vec2{420.5F, 303.5F}) == std::optional{GridCell{.x = 131, .y = 128}});
    CHECK(view.CellAt(Vec2{411.5F, 303.5F}) == std::optional{GridCell{.x = 129, .y = 128}});
    CHECK(view.CellAt(Vec2{412.5F, 295.5F}) == std::optional{GridCell{.x = 130, .y = 129}});
    CHECK(view.CellAt(Vec2{412.5F, 304.5F}) == std::optional{GridCell{.x = 130, .y = 127}});
}

TEST_CASE("[0008-CA-12] a map opens whole in the area, in its middle, whatever its two sides") {
    SUBCASE("a square map in a wide area: the height limits it") {
        const MapView view = ViewOf(250, 250);
        CHECK(view.PixelsPerCell() == doctest::Approx(2.0F));
        // 500 pixels in the middle of 600, from the bottom at 550 to the top at 50.
        CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 150.0F, 550.0F);
        CheckPlace(view.PlaceOf(Vec2{250.0F, 250.0F}), 650.0F, 50.0F);
    }
    SUBCASE("a wide map: the width limits it") {
        const MapView view = ViewOf(300, 50);
        CHECK(view.PixelsPerCell() == doctest::Approx(2.0F));
        CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 100.0F, 350.0F);
        CheckPlace(view.PlaceOf(Vec2{300.0F, 50.0F}), 700.0F, 250.0F);
        const CellRange cells = view.CellsInArea();
        CHECK(cells.left == 0);
        CHECK(cells.bottom == 0);
        CHECK(cells.right == 300);
        CHECK(cells.top == 50);
    }
    SUBCASE("a tall map of the largest side") {
        const MapView view = ViewOf(1, 4096);
        CHECK(view.PixelsPerCell() == doctest::Approx(500.0F / 4096.0F));
        CHECK(view.CellAt(Vec2{400.0F, 549.95F}) == std::optional{GridCell{.x = 0, .y = 0}});
        CHECK(view.CellAt(Vec2{400.0F, 50.05F}) == std::optional{GridCell{.x = 0, .y = 4095}});
        CHECK_FALSE(view.CellAt(Vec2{402.0F, 300.0F}).has_value());
    }
    SUBCASE("a small map does not pass the nearest view") {
        const MapView view = ViewOf(3, 2);
        CHECK(view.PixelsPerCell() == 32.0F);
        CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 352.0F, 332.0F);
        CheckPlace(view.PlaceOf(Vec2{3.0F, 2.0F}), 448.0F, 268.0F);
    }
}

TEST_CASE("[0008-CA-12] there is no cell outside the map, however far, nor without a map") {
    const MapView view = ViewOf(3, 2);
    CHECK(view.CellAt(Vec2{352.5F, 331.5F}) == std::optional{GridCell{.x = 0, .y = 0}});
    CHECK(view.CellAt(Vec2{447.5F, 268.5F}) == std::optional{GridCell{.x = 2, .y = 1}});
    CHECK_FALSE(view.CellAt(Vec2{351.5F, 331.5F}).has_value());
    CHECK_FALSE(view.CellAt(Vec2{448.5F, 268.5F}).has_value());
    CHECK_FALSE(view.CellAt(Vec2{352.5F, 332.5F}).has_value());
    CHECK_FALSE(view.CellAt(Vec2{447.5F, 267.5F}).has_value());
    // ImGui gives this place when there is no pointer.
    constexpr float kNowhere = std::numeric_limits<float>::max();
    CHECK_FALSE(view.CellAt(Vec2{-kNowhere, -kNowhere}).has_value());
    CHECK_FALSE(view.CellAt(Vec2{kNowhere, kNowhere}).has_value());

    MapView empty;
    empty.SetArea(kArea);
    empty.ZoomAround(Vec2{400.0F, 300.0F}, 3.0F);
    empty.MoveBy(Vec2{10.0F, 10.0F});
    empty.CenterOn(GridCell{.x = 1, .y = 1});
    empty.SetPixelsPerCell(8.0F);
    CHECK_FALSE(empty.HasMap());
    CHECK_FALSE(empty.CellAt(Vec2{400.0F, 300.0F}).has_value());
    CHECK(empty.CellsInArea().right == 0);
    CHECK(empty.CellsInArea().top == 0);
    // A grid may have no cells, and is then no map.
    CHECK_FALSE(ViewOf(0, 0).HasMap());
    CHECK_FALSE(ViewOf(4, 0).HasMap());
}

TEST_CASE("[0008-CA-12] a zoom keeps the point under the pointer, from the whole map to 32 pixels for each "
          "cell and back") {
    MapView view = ViewOf(256, 256);
    const float farthest = 500.0F / 256.0F;
    CHECK(view.PixelsPerCell() == doctest::Approx(farthest));
    CHECK_FALSE(view.ShowsLines());
    // Away from the middle on both sides, on the first pixel of a cell, where a point that moved would show.
    const Vec2 pointer{251.5F, 141.5F};
    // The map goes from x 150 to 650, so the point is at 101.5 / 1.953125 in X, and from y 550 up in Y.
    const Vec2 point{101.5F / farthest, 408.5F / farthest};
    float before = view.PixelsPerCell();
    int steps = 0;
    while (view.PixelsPerCell() < 32.0F) {
        view.ZoomAround(pointer, 1.0F);
        ++steps;
        REQUIRE(steps < 50);
        CHECK(view.PixelsPerCell() > before);
        CHECK(view.PixelsPerCell() <= before * 1.2501F);
        before = view.PixelsPerCell();
        // However many the steps, the point is less than a pixel away.
        CAPTURE(steps);
        CheckNear(view.PlaceOf(point), pointer);
        CHECK(view.ShowsLines() == (view.PixelsPerCell() >= 8.0F));
    }
    // The nearest view: no further, and nothing moves.
    CHECK(view.PixelsPerCell() == 32.0F);
    const Vec2 nearest = view.PlaceOf(point);
    view.ZoomAround(pointer, 4.0F);
    CHECK(view.PixelsPerCell() == 32.0F);
    CHECK(view.PlaceOf(point) == nearest);
    // And back, to the whole map, in the middle again.
    view.ZoomAround(pointer, -5.0F);
    CHECK(view.PixelsPerCell() == doctest::Approx(32.0F / (1.25F * 1.25F * 1.25F * 1.25F * 1.25F)));
    CheckNear(view.PlaceOf(point), pointer);
    view.ZoomAround(pointer, -100.0F);
    CHECK(view.PixelsPerCell() == doctest::Approx(farthest));
    CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 150.0F, 550.0F);
}

TEST_CASE("[0008-CA-12] a drag moves the map with the pointer, and never loses it") {
    MapView view = ViewOf(256, 256);
    view.SetPixelsPerCell(8.0F);
    view.CenterOn(GridCell{.x = 100, .y = 100});
    CheckPlace(view.MiddleOf(GridCell{.x = 100, .y = 100}), 400.0F, 300.0F);
    view.MoveBy(Vec2{24.0F, -40.0F});
    CheckPlace(view.MiddleOf(GridCell{.x = 100, .y = 100}), 424.0F, 260.0F);
    CHECK(view.PixelsPerCell() == 8.0F);

    // Far to the right and down: the corner (0, 256) of the map stops in the middle of the area.
    view.MoveBy(Vec2{100'000.0F, 100'000.0F});
    CheckPlace(view.PlaceOf(Vec2{0.0F, 256.0F}), 400.0F, 300.0F);
    view.MoveBy(Vec2{-100'000.0F, -100'000.0F});
    CheckPlace(view.PlaceOf(Vec2{256.0F, 0.0F}), 400.0F, 300.0F);

    // The whole map moves too, and the wheel brings it back to the middle.
    view.ZoomAround(Vec2{400.0F, 300.0F}, -100.0F);
    view.MoveBy(Vec2{30.0F, 0.0F});
    view.SetArea(kArea);
    CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 180.0F, 550.0F);
    view.ZoomAround(Vec2{400.0F, 300.0F}, -1.0F);
    CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 150.0F, 550.0F);
}

TEST_CASE("[0008-CA-12] the middle of the area may be any cell of the map, and the nearest one for a cell "
          "outside it") {
    MapView view = ViewOf(20, 10);
    view.SetPixelsPerCell(32.0F);
    view.CenterOn(GridCell{.x = 0, .y = 9});
    CheckPlace(view.MiddleOf(GridCell{.x = 0, .y = 9}), 400.0F, 300.0F);
    view.CenterOn(GridCell{.x = 500, .y = -500});
    CheckPlace(view.MiddleOf(GridCell{.x = 19, .y = 0}), 400.0F, 300.0F);
}

TEST_CASE("[0008-CA-12] a whole map follows the size of the panel, and a near one keeps its zoom until the "
          "panel shows more than the whole map") {
    constexpr ScreenArea kSmall{.corner = {100.0F, 50.0F}, .size = {300.0F, 250.0F}};
    constexpr ScreenArea kLarge{.corner = {0.0F, 0.0F}, .size = {2560.0F, 2560.0F}};
    MapView view = ViewOf(250, 250);
    view.SetArea(kSmall);
    CHECK(view.PixelsPerCell() == doctest::Approx(1.0F));
    view.SetArea(kArea);
    CHECK(view.PixelsPerCell() == doctest::Approx(2.0F));

    view.SetPixelsPerCell(4.0F);
    view.CenterOn(GridCell{.x = 10, .y = 20});
    view.SetArea(kSmall);
    CHECK(view.PixelsPerCell() == 4.0F);
    // The middle of the small area is the place (250, 175).
    CheckPlace(view.MiddleOf(GridCell{.x = 10, .y = 20}), 250.0F, 175.0F);
    view.SetArea(kLarge);
    CHECK(view.PixelsPerCell() == doctest::Approx(10.24F));
    CheckPlace(view.PlaceOf(Vec2{0.0F, 0.0F}), 0.0F, 2560.0F);
}

TEST_CASE("[0008-CA-12] the edges of the cells are at whole pixels when a cell has a whole number of them") {
    // The middle of the area is not at a whole pixel, and neither is that of a cell of 5 pixels.
    MapView view = ViewOf(64, 64, ScreenArea{.corner = {7.0F, 9.0F}, .size = {201.0F, 99.0F}});
    view.SetPixelsPerCell(5.0F);
    view.CenterOn(GridCell{.x = 30, .y = 31});
    const Vec2 edge = view.PlaceOf(Vec2{30.0F, 31.0F});
    CHECK(edge.x == static_cast<float>(static_cast<int>(edge.x)));
    CHECK(edge.y == static_cast<float>(static_cast<int>(edge.y)));
}

TEST_CASE("[0008-CA-12] another opening is shown whole, the same one stays as it was, and a map that is not "
          "open is no map") {
    MapView view = ViewOf(256, 256);
    view.SetPixelsPerCell(16.0F);
    view.CenterOn(GridCell{.x = 3, .y = 4});
    view.SetLayers(mu::maptool::LayersOn{.attributes = 0x04});
    view.Follow(OpenMap(256, 256, 1));
    CHECK(view.PixelsPerCell() == 16.0F);
    CheckPlace(view.MiddleOf(GridCell{.x = 3, .y = 4}), 400.0F, 300.0F);

    // The same map read again, and then another one, with other sides.
    view.Follow(OpenMap(256, 256, 2));
    CHECK(view.PixelsPerCell() == doctest::Approx(500.0F / 256.0F));
    view.SetPixelsPerCell(16.0F);
    view.Follow(OpenMap(100, 20, 3));
    CHECK(view.PixelsPerCell() == doctest::Approx(6.0F));
    CHECK_FALSE(view.CellAt(Vec2{400.0F, 361.0F}).has_value());
    CHECK(view.Layers() == mu::maptool::LayersOn{.attributes = 0x04});

    for (const AskedMapState state : {AskedMapState::None, AskedMapState::Reading, AskedMapState::Refused}) {
        AskedMap asked;
        asked.state = state;
        asked.opening = 4;
        view.Follow(asked);
        CHECK_FALSE(view.HasMap());
        CHECK_FALSE(view.CellAt(Vec2{400.0F, 300.0F}).has_value());
    }
    // The first map again, by its number: it was forgotten, so it opens whole.
    view.Follow(OpenMap(250, 250, 1));
    CHECK(view.PixelsPerCell() == doctest::Approx(2.0F));
}

TEST_CASE("[0008-CA-14] the place of a map without a grid has every cell that the server may say, and a map "
          "that opens later takes it") {
    MapView view;
    CHECK_FALSE(view.Size().Contains(GridCell{.x = 0, .y = 0}));
    view.FollowEmpty(3);
    view.SetArea(kArea);
    CHECK(view.HasMap());
    for (const GridCell cell : {GridCell{.x = 0, .y = 0}, GridCell{.x = 255, .y = 0},
                                GridCell{.x = 0, .y = 255}, GridCell{.x = 255, .y = 255}}) {
        CHECK(view.Size().Contains(cell));
    }
    for (const GridCell cell : {GridCell{.x = 256, .y = 0}, GridCell{.x = 0, .y = 256},
                                GridCell{.x = -1, .y = 0}, GridCell{.x = 0, .y = -1}}) {
        CHECK_FALSE(view.Size().Contains(cell));
    }
    // Whole at first, and then as somebody left it, for the same opening.
    CHECK(view.PixelsPerCell() == doctest::Approx(500.0F / 256.0F));
    view.SetPixelsPerCell(8.0F);
    view.FollowEmpty(3);
    CHECK(view.PixelsPerCell() == 8.0F);

    view.Follow(OpenMap(3, 2, 4));
    CHECK(view.Size().Contains(GridCell{.x = 2, .y = 1}));
    CHECK_FALSE(view.Size().Contains(GridCell{.x = 3, .y = 1}));
    CHECK_FALSE(view.Size().Contains(GridCell{.x = 2, .y = 2}));
    view.Follow(AskedMap{});
    CHECK_FALSE(view.HasMap());
    CHECK_FALSE(view.Size().Contains(GridCell{.x = 0, .y = 0}));
}

TEST_CASE("[0009-CA-15] a point between two cells goes to the middle of the area, and one past the cells at "
          "the edge of the map gives the middle of the nearest of them") {
    MapView view = ViewOf(256, 256);
    view.SetPixelsPerCell(16.0F);
    // The middle of the area is the place (400, 300).
    view.CenterOn(Vec2{100.25F, 60.75F});
    CheckNear(view.PlaceOf({100.25F, 60.75F}), {400.0F, 300.0F});
    view.CenterOn(Vec2{-3.0F, 300.0F});
    CheckNear(view.PlaceOf({0.5F, 255.5F}), {400.0F, 300.0F});
    view.CenterOn(Vec2{256.0F, 0.0F});
    CheckNear(view.PlaceOf({255.5F, 0.5F}), {400.0F, 300.0F});
}
