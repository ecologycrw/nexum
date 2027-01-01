// The ground in 3D as the picture that the marks go over (Mu/MapTool/GroundPicture.hpp, CA-21 of slice 10),
// without ImGui and without the GPU: where a point of the map is on the screen, the corners of a cell, the
// cell under a place of the screen, and what has no place. The expected places come from the examples of the
// knowledge center, which the plan of the slice has, and from a camera worked out apart
// (CameraOfThePlan.hpp).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <utility>
#include <vector>

#include "CameraOfThePlan.hpp"
#include "GroundOfTests.hpp"
#include "Mu/MapTool/GroundPicture.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace {

using camera_of_the_plan::Camera;
using ground_of_tests::kMapSize;
using ground_of_tests::MapOfTests;
using mu::maptool::GroundPicture;
using mu::maptool::GroundSight;
using mu::maptool::GroundView;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::HeightGrid;
using nexum::render::ClipRect;
using nexum::render::TargetSize;

constexpr TargetSize kTarget{.width = 1280, .height = 768};
constexpr ClipRect kWhole{.x = 0, .y = 0, .width = 1280, .height = 768};
// Between the panels of the tool, neither in the middle of the target nor of its shape.
constexpr ClipRect kArea{.x = 264, .y = 47, .width = 706, .height = 689};
// The middle of the cell of the examples.
constexpr Vec2 kHero{166.5F, 127.5F};

// The camera of the tool over a point of the map, in cells, at 1,300.
[[nodiscard]] GroundSight SightOver(const HeightGrid& heights, Vec2 point, ClipRect area = kWhole) {
    GroundView view;
    view.StartFrame(kTarget, 1.0F);
    view.LookAt(point);
    return view.See(heights, area);
}

// The one of the plan over the same point, whose ground has this height.
[[nodiscard]] Camera CameraOver(Vec2 point, double height, ClipRect area = kWhole) {
    return {.target = DVec3{point.x * 100.0, point.y * 100.0, height}, .area = area};
}

[[nodiscard]] bool Near(Vec2 one, Vec2 other, float room = 0.05F) {
    return std::abs(one.x - other.x) <= room && std::abs(one.y - other.y) <= room;
}

// Hills that hide no cell from the camera.
[[nodiscard]] MapOfTests Hills() {
    MapOfTests map(165.0F);
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            map.SetHeight({.x = x, .y = y}, 165.0F + (60.0F * std::sin(static_cast<float>(x) * 0.7F)) +
                                                (45.0F * std::cos(static_cast<float>(y) * 0.5F)));
        }
    }
    return map;
}

[[nodiscard]] double HeightOf(const MapOfTests& map, GridCell corner) {
    return double{map.Heights().at(kMapSize.PlaceOf(corner))};
}

// The attributes of an open field with one cell of another value.
[[nodiscard]] AttributeGrid CellsWith(GridCell cell, std::uint8_t value) {
    std::vector<std::uint8_t> values(kMapSize.CellCount());
    values.at(kMapSize.PlaceOf(cell)) = value;
    auto grid = AttributeGrid::FromValues(kMapSize.columns, kMapSize.rows, std::move(values));
    REQUIRE(grid.has_value());
    return *std::move(grid);
}

} // namespace

TEST_CASE("[0010-CA-21] the corners and the middle of a cell are on the pixels that the knowledge center "
          "gives, and so is the camera that the tests compare with") {
    const HeightGrid heights = MapOfTests(165.0F).Read();
    const GroundSight sight = SightOver(heights, kHero);
    const GroundPicture picture(sight, heights, nullptr);
    // Around the cell (166, 127), from its corner (16,600, 12,700).
    constexpr std::array<Vec2, 4> kCorners{
        {{582.7F, 383.9F}, {640.0F, 423.1F}, {697.3F, 383.9F}, {640.0F, 347.1F}}};
    const auto cell = picture.CellOnGround({.x = 166, .y = 127});
    REQUIRE(cell.has_value());
    CHECK(cell->count == 4);
    const std::array<DVec3, 4> world{{{16'600.0, 12'700.0, 165.0},
                                      {16'700.0, 12'700.0, 165.0},
                                      {16'700.0, 12'800.0, 165.0},
                                      {16'600.0, 12'800.0, 165.0}}};
    for (std::size_t index = 0; index < kCorners.size(); ++index) {
        CAPTURE(index);
        CHECK(Near(cell->corners.at(index), kCorners.at(index), 0.06F));
        const auto apart = camera_of_the_plan::PlaceOf(CameraOver(kHero, 165.0), world.at(index));
        REQUIRE(apart.has_value());
        CHECK(Near(*apart, kCorners.at(index), 0.06F));
    }
    const auto middle = picture.SeenAt(kHero);
    REQUIRE(middle.has_value());
    CHECK(Near(*middle, {640.0F, 383.9F}, 0.06F));
}

TEST_CASE(
    "[0010-CA-21] on a slope, whoever stands has the height of the ground there, and a cell, the one of "
    "each of its corners, in a part of the target") {
    const MapOfTests map = Hills();
    const HeightGrid heights = map.Read();
    const GroundSight sight = SightOver(heights, kHero, kArea);
    const GroundPicture picture(sight, heights, nullptr);
    const Camera apart = CameraOver(kHero, heights.HeightAt(kHero * 100.0F), kArea);
    float farthest = 0.0F;
    for (std::int32_t y = 122; y <= 133; ++y) {
        for (std::int32_t x = 161; x <= 172; ++x) {
            CAPTURE(x);
            CAPTURE(y);
            const auto cell = picture.CellOnGround({.x = x, .y = y});
            REQUIRE(cell.has_value());
            CHECK(cell->count == 4);
            const std::array<GridCell, 4> around{
                {{.x = x, .y = y}, {.x = x + 1, .y = y}, {.x = x + 1, .y = y + 1}, {.x = x, .y = y + 1}}};
            double mix = 0.0;
            for (std::size_t index = 0; index < around.size(); ++index) {
                const GridCell corner = around.at(index);
                const double height = HeightOf(map, corner);
                mix += height / 4.0;
                const auto place =
                    camera_of_the_plan::PlaceOf(apart, {corner.x * 100.0, corner.y * 100.0, height});
                REQUIRE(place.has_value());
                CHECK(Near(cell->corners.at(index), *place));
            }
            // The height of whoever stands in the middle is the mix of the four corners in equal parts.
            const DVec3 feet{(x * 100.0) + 50.0, (y * 100.0) + 50.0, mix};
            const auto place = camera_of_the_plan::PlaceOf(apart, feet);
            const auto seen = picture.SeenAt({static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F});
            REQUIRE(place.has_value());
            REQUIRE(seen.has_value());
            CHECK(Near(*seen, *place));
            // On level ground it would be somewhere else.
            const auto level = camera_of_the_plan::PlaceOf(apart, {feet.x, feet.y, 165.0});
            REQUIRE(level.has_value());
            farthest = std::max(farthest, std::abs(level->y - seen->y));
        }
    }
    CHECK(farthest > 20.0F);
}

TEST_CASE("[0010-CA-21] where the ground goes down away from the camera, only the triangle of the cell that "
          "faces it is seen") {
    constexpr GridCell kCell{.x = 166, .y = 127};
    // What is left of the cell, by the places of its corners: around it, from (x, y).
    const auto sees = [&](const MapOfTests& map, std::initializer_list<DVec3> corners) {
        const HeightGrid heights = map.Read();
        const GroundSight sight = SightOver(heights, {164.5F, 129.5F});
        const auto cell = GroundPicture(sight, heights, nullptr).CellOnGround(kCell);
        const Camera apart = CameraOver({164.5F, 129.5F}, 165.0);
        REQUIRE(cell.has_value() == (corners.size() > 0));
        REQUIRE((!cell || cell->count == corners.size()));
        std::size_t index = 0;
        for (const DVec3& corner : corners) {
            CAPTURE(index);
            CHECK(Near(cell->corners.at(index++), *camera_of_the_plan::PlaceOf(apart, corner)));
        }
    };
    const DVec3 here{16'600.0, 12'700.0, 165.0};
    const DVec3 alongX{16'700.0, 12'700.0, 165.0};
    const DVec3 across{16'700.0, 12'800.0, 165.0};
    const DVec3 alongY{16'600.0, 12'800.0, 165.0};
    MapOfTests map(165.0F);
    sees(map, {here, alongX, across, alongY});
    // The camera looks towards -X +Y, where the corner (x, y + 1) is: a bank of the height of the one of the
    // river of Lorencia takes the second triangle away.
    map.SetCell(kCell, 165.0F, 165.0F, 165.0F, 22.5F);
    sees(map, {here, alongX, across});
    // The corner (x + 1, y), on the side of the camera, goes up, and hides the first one.
    map.SetCell(kCell, 165.0F, 307.5F, 165.0F, 165.0F);
    sees(map, {here, across, alongY});
    // The whole cell goes down.
    map.SetCell(kCell, 165.0F, 307.5F, 165.0F, 22.5F);
    sees(map, {});
    // And up, towards the camera: it is all seen.
    map.SetCell(kCell, 165.0F, 22.5F, 165.0F, 307.5F);
    sees(map, {here, {16'700.0, 12'700.0, 22.5}, across, {16'600.0, 12'800.0, 307.5}});
}

TEST_CASE(
    "[0010-CA-21] the cell at a place of the screen is the one of the examples of the knowledge center") {
    MapOfTests map(22.5F);
    map.SetCell({.x = 166, .y = 127}, 165.0F, 165.0F, 165.0F, 165.0F);
    const HeightGrid heights = map.Read();
    const GroundSight sight = SightOver(heights, kHero);
    const GroundPicture picture(sight, heights, nullptr);
    CHECK(picture.CellAt({640.0F, 384.0F}) == GridCell{.x = 166, .y = 127});
    CHECK(picture.CellAt({100.0F, 600.0F}) == GridCell{.x = 163, .y = 121});
    CHECK(picture.CellAt({1'200.0F, 300.0F}) == GridCell{.x = 169, .y = 135});
}

TEST_CASE("[0010-CA-21] on a slope, the cell at a place of the screen is the one whose ground is there, on "
          "its two triangles") {
    const MapOfTests map = Hills();
    const HeightGrid heights = map.Read();
    const GroundSight sight = SightOver(heights, kHero, kArea);
    const GroundPicture picture(sight, heights, nullptr);
    const Camera apart = CameraOver(kHero, heights.HeightAt(kHero * 100.0F), kArea);
    int found = 0;
    for (std::int32_t y = 122; y <= 133; ++y) {
        for (std::int32_t x = 161; x <= 172; ++x) {
            CAPTURE(x);
            CAPTURE(y);
            const double corner = HeightOf(map, {.x = x, .y = y});
            const double alongX = HeightOf(map, {.x = x + 1, .y = y});
            const double alongY = HeightOf(map, {.x = x, .y = y + 1});
            const double across = HeightOf(map, {.x = x + 1, .y = y + 1});
            // A point of each triangle, a fifth of a cell away from two edges: on the one with the corner
            // (x + 1, y), and on the one with the corner (x, y + 1).
            const DVec3 first{(x * 100.0) + 80.0, (y * 100.0) + 20.0,
                              corner + ((alongX - corner) * 0.8) + ((across - alongX) * 0.2)};
            const DVec3 second{(x * 100.0) + 20.0, (y * 100.0) + 80.0,
                               corner + ((across - alongY) * 0.2) + ((alongY - corner) * 0.8)};
            for (const DVec3& point : {first, second}) {
                const auto place = camera_of_the_plan::PlaceOf(apart, point);
                REQUIRE(place.has_value());
                const bool isInside =
                    place->x >= 264.0F && place->x < 970.0F && place->y >= 47.0F && place->y < 736.0F;
                if (isInside) {
                    ++found;
                    CHECK(picture.CellAt(*place) == GridCell{.x = x, .y = y});
                }
            }
        }
    }
    CHECK(found > 150);
}

TEST_CASE("[0010-CA-21] no cell is beside the area, beyond the map and beyond the reach of the mouse") {
    const HeightGrid level = MapOfTests(165.0F).Read();
    const GroundSight sight = SightOver(level, kHero, kArea);
    const GroundPicture picture(sight, level, nullptr);
    // The first and the last pixels of the area, and the ones next to them, outside.
    for (const Vec2 inside :
         {Vec2{264.5F, 300.5F}, Vec2{969.5F, 300.5F}, Vec2{600.5F, 47.5F}, Vec2{600.5F, 735.5F}}) {
        CHECK(picture.CellAt(inside).has_value());
    }
    for (const Vec2 outside : {Vec2{263.5F, 300.5F}, Vec2{970.5F, 300.5F}, Vec2{600.5F, 46.5F},
                               Vec2{600.5F, 736.5F}, Vec2{-5.0F, -5.0F}}) {
        CHECK_FALSE(picture.CellAt(outside).has_value());
    }

    // Over the corner of the map with the least X and the most Y, which the camera looks towards: above the
    // middle of the image there is only the background.
    const Vec2 edge{0.5F, 255.5F};
    const Camera apart = CameraOver(edge, 165.0, kArea);
    const GroundSight corner = SightOver(level, edge, kArea);
    const GroundPicture atTheCorner(corner, level, nullptr);
    CHECK_FALSE(atTheCorner.CellAt({617.5F, 100.5F}).has_value());
    CHECK(atTheCorner.CellAt({617.5F, 600.5F}).has_value());
    // The last row has no ground, and the one before it has.
    const auto lastRow = camera_of_the_plan::PlaceOf(apart, {350.0, 25'550.0, 165.0});
    const auto rowBefore = camera_of_the_plan::PlaceOf(apart, {350.0, 25'450.0, 165.0});
    REQUIRE(lastRow.has_value());
    REQUIRE(rowBefore.has_value());
    CHECK_FALSE(atTheCorner.CellAt(*lastRow).has_value());
    CHECK(atTheCorner.CellAt(*rowBefore) == GridCell{.x = 3, .y = 254});

    // The reach of the mouse, 3,000 straight ahead of the camera, as in GroundCameraTest.cpp: the line of
    // sight of this place gets there at the height of -384.2, with the camera over a point at 0.
    for (const float height : {-384.0F, -385.0F}) {
        CAPTURE(height);
        MapOfTests low(height);
        low.SetHeight({.x = 128, .y = 128}, 0.0F);
        const HeightGrid heights = low.Read();
        const GroundSight far = SightOver(heights, {128.0F, 128.0F});
        CHECK(GroundPicture(far, heights, nullptr).CellAt({1'200.0F, 100.0F}).has_value() ==
              (height == -384.0F));
    }
}

TEST_CASE("[0010-CA-21] whoever is behind the camera has no place, where the division would put them on the "
          "screen") {
    // A mountain behind the eye and higher than it. The camera is over (128, 128), on the ground.
    MapOfTests map(0.0F);
    constexpr GridCell kBehind{.x = 141, .y = 114};
    map.SetCell(kBehind, 1'900.0F, 1'900.0F, 1'900.0F, 1'900.0F);
    const HeightGrid heights = map.Read();
    const Vec2 over{128.0F, 128.0F};
    const Vec2 top{141.5F, 114.5F};
    const GroundSight sight = SightOver(heights, over);
    const GroundPicture picture(sight, heights, nullptr);
    const Camera apart = CameraOver(over, 0.0);
    const camera_of_the_plan::Seen seen = camera_of_the_plan::Look(apart, {14'150.0, 11'450.0, 1'900.0});
    REQUIRE(seen.ahead < -20.0);
    const Vec2 wrong = camera_of_the_plan::Divide(apart, seen);
    REQUIRE(wrong.x > 0.0F);
    REQUIRE(wrong.x < 1'280.0F);
    REQUIRE(wrong.y > 0.0F);
    REQUIRE(wrong.y < 768.0F);
    CHECK_FALSE(picture.SeenAt(top).has_value());
    CHECK_FALSE(picture.StepSeenFrom(top, {.x = 1, .y = 0}).has_value());
    CHECK_FALSE(picture.CellOnGround(kBehind).has_value());
    // With the camera over it, the same cell has a place.
    const GroundSight back = SightOver(heights, top);
    const GroundPicture overIt(back, heights, nullptr);
    CHECK(overIt.SeenAt(top).has_value());
    CHECK(overIt.StepSeenFrom(top, {.x = 1, .y = 0}).has_value());
    CHECK(overIt.CellOnGround(kBehind).has_value());

    // Neither has the level ground far behind the camera, nor the one beyond what it draws ahead.
    for (const Vec2 away : {Vec2{150.5F, 105.5F}, Vec2{90.5F, 166.5F}}) {
        CHECK_FALSE(picture.SeenAt(away).has_value());
    }
    // A point beside the image has its place there, outside it.
    const auto beside = picture.SeenAt({140.5F, 140.5F});
    REQUIRE(beside.has_value());
    CHECK(beside->x > 1'280.0F);
}

namespace {

// Whether the camera over `over` has a place for a point of this ground.
[[nodiscard]] bool Sees(const HeightGrid& heights, const AttributeGrid* cells, Vec2 point, Vec2 over) {
    const GroundSight sight = SightOver(heights, over);
    return GroundPicture(sight, heights, cells).SeenAt(point).has_value();
}

} // namespace

TEST_CASE("[0010-CA-21] whoever is in a cell without ground, in one of the special height or outside the map "
          "has no place") {
    constexpr GridCell kCell{.x = 130, .y = 126};
    const Vec2 middle{130.5F, 126.5F};
    // In the cell before it, at the end of a step.
    const Vec2 before{129.9F, 126.5F};
    const Vec2 over{128.5F, 128.5F};
    const HeightGrid level = MapOfTests(165.0F).Read();
    REQUIRE(Sees(level, nullptr, middle, over));

    for (const int value : {0x08, 0x0C, 0xFF}) {
        CAPTURE(value);
        const AttributeGrid cells = CellsWith(kCell, static_cast<std::uint8_t>(value));
        CHECK_FALSE(Sees(level, &cells, middle, over));
        // The point decides, and not the cell where a step ends.
        CHECK(Sees(level, &cells, before, over));
    }
    // Every other attribute has ground under it, and so has a cell whose attributes nobody has.
    const AttributeGrid others = CellsWith(kCell, 0xF7);
    CHECK(Sees(level, &others, middle, over));

    MapOfTests map(165.0F);
    map.SetAttribute(kCell, mu::world::kSpecialHeight);
    const HeightGrid special = map.Read();
    CHECK_FALSE(Sees(special, nullptr, middle, over));
    CHECK(Sees(special, nullptr, before, over));

    const Vec2 first{2.0F, 2.0F};
    CHECK(Sees(level, nullptr, {0.0F, 0.0F}, first));
    CHECK_FALSE(Sees(level, nullptr, {-0.1F, 3.0F}, first));
    CHECK_FALSE(Sees(level, nullptr, {3.0F, -0.1F}, first));
    // The last column and the last row have no ground.
    const Vec2 last{252.0F, 252.0F};
    CHECK(Sees(level, nullptr, {254.5F, 250.5F}, last));
    CHECK_FALSE(Sees(level, nullptr, {255.5F, 250.5F}, last));
    CHECK_FALSE(Sees(level, nullptr, {250.5F, 255.5F}, last));
    CHECK_FALSE(Sees(level, nullptr, {256.5F, 250.5F}, last));
    CHECK_FALSE(Sees(level, nullptr, {1.0e30F, 250.5F}, last));
    CHECK_FALSE(Sees(level, nullptr, {std::nanf(""), 250.5F}, last));
}

TEST_CASE("[0010-CA-21] a step goes on the screen to where the camera sees its cell") {
    const HeightGrid heights = Hills().Read();
    const GroundSight sight = SightOver(heights, kHero, kArea);
    const GroundPicture picture(sight, heights, nullptr);
    const double height = heights.HeightAt(kHero * 100.0F);
    const Camera apart = CameraOver(kHero, height, kArea);
    const DVec3 feet{16'650.0, 12'750.0, height};
    const auto here = camera_of_the_plan::PlaceOf(apart, feet);
    REQUIRE(here.has_value());
    const auto length = [](Vec2 way) { return std::sqrt((way.x * way.x) + (way.y * way.y)); };
    for (const mu::world::CellStep step : mu::world::kDirectionSteps) {
        CAPTURE(int{step.x});
        CAPTURE(int{step.y});
        const auto there =
            camera_of_the_plan::PlaceOf(apart, feet + DVec3{step.x * 50.0, step.y * 50.0, 0.0});
        const auto seen = picture.StepSeenFrom(kHero, step);
        REQUIRE(there.has_value());
        REQUIRE(seen.has_value());
        const Vec2 expected = *there - *here;
        REQUIRE(length(*seen) > 1.0F);
        CHECK(Near(*seen / length(*seen), expected / length(expected), 0.001F));
    }
    // +X goes to the right and down, and +Y, to the right and up.
    const auto alongX = picture.StepSeenFrom(kHero, {.x = 1, .y = 0});
    const auto alongY = picture.StepSeenFrom(kHero, {.x = 0, .y = 1});
    CHECK(alongX->x > 0.0F);
    CHECK(alongX->y > 0.0F);
    CHECK(alongY->x > 0.0F);
    CHECK(alongY->y < 0.0F);
}
