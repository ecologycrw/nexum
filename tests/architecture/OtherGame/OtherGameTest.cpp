#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/GroundRay.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "OtherGame/OtherGame.hpp"

using nexum::core::DVec3;
using nexum::core::Rgba8;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;

TEST_CASE("another game of the genre works with the engine and the kit alone") {
    CHECK(other_game::DescribeFoundation() == "Nexum GridRpg 0.0.0");
}

TEST_CASE("another game of the genre runs on the tick clock of the engine") {
    other_game::Walker walker;

    // One second in frames of 200 ms: 5 ticks each, 25 in all.
    for (int frame = 0; frame < 5; ++frame) {
        CHECK(walker.Frame(Seconds{0.2}) == 5);
    }
    CHECK(walker.Cell() == 25);
    CHECK(walker.Clock().ElapsedTicks() == 25);
    CHECK(walker.Clock().Alpha() == doctest::Approx(0.0));

    // A frame of one second runs at most 5 ticks: the rest is dropped, as for any game of the engine.
    CHECK(walker.Frame(Seconds{1.0}) == 5);
    CHECK(walker.Cell() == 30);
}

TEST_CASE("[0008-CA-10] another game of the genre walks on the grid of the kit by a rule of its own") {
    // y = 0: dry land, water up to the depth of 3, water of the depth of 4, and grass on dry land.
    // y = 1: grass at the depths of 3 and 4, the deepest water, and water of the depth of 1.
    constexpr std::uint8_t kGrass = other_game::kTallGrass;
    constexpr std::uint8_t kGrassAtThree = other_game::kTallGrass | 3;
    constexpr std::uint8_t kGrassAtFour = other_game::kTallGrass | 4;
    const auto grid = AttributeGrid::FromValues(4, 2, {0, 3, 4, kGrass, kGrassAtThree, kGrassAtFour, 7, 1});
    REQUIRE(grid.has_value());

    const nexum::gridrpg::WalkRule hero = other_game::HeroWalkRule();
    CHECK(grid->IsWalkable({.x = 0, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 1, .y = 0}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 2, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 3, .y = 0}, hero));
    CHECK(grid->IsWalkable({.x = 0, .y = 1}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 1, .y = 1}, hero));
    CHECK_FALSE(grid->IsWalkable({.x = 2, .y = 1}, hero));
    CHECK(grid->IsWalkable({.x = 3, .y = 1}, hero));
    CHECK(grid->CountWalkable(hero) == 5);

    // The kit keeps no rule: the same grid answers a stricter one, of someone who never enters the water.
    CHECK(grid->CountWalkable({.ignoredBits = other_game::kTallGrass, .firstBlocked = 1}) == 2);
}

TEST_CASE("[0009-CA-08] another game of the genre finds paths with the search of the kit and its own costs") {
    // Dry land but for two cells of the row y = 2: grass at the depth of 3 in (1, 2), which the hero wades
    // through, and at the depth of 4 in (2, 2), which stops it.
    std::vector<std::uint8_t> depths(24);
    depths[13] = other_game::kTallGrass | 3;
    depths[14] = other_game::kTallGrass | 4;
    const auto grid = AttributeGrid::FromValues(6, 4, depths);
    REQUIRE(grid.has_value());
    nexum::gridrpg::OccupancyGrid occupancy(grid->Size());
    nexum::gridrpg::PathFinder finder(grid->Size(), other_game::HeroPathRules());
    nexum::gridrpg::PathQuery query{.origin = {.x = 0, .y = 2},
                                    .target = {.x = 4, .y = 2},
                                    .walk = other_game::HeroWalkRule(),
                                    .mostExamined = 24};
    const auto findCells = [&] {
        const nexum::gridrpg::Path path = finder.Find(*grid, occupancy, query);
        return std::vector<GridCell>(path.cells.begin(), path.cells.end());
    };
    // The way through the grass has one corner less than the one over dry land. The costs of this game choose
    // it. With the ones of another game, whose corner costs less than two sides, such as 5 and 7, the path
    // goes over dry land, and another order of the neighbors changes it too.
    const std::vector<GridCell> throughTheGrass{{.x = 0, .y = 2}, {.x = 1, .y = 2}, {.x = 1, .y = 3},
                                                {.x = 2, .y = 3}, {.x = 3, .y = 2}, {.x = 4, .y = 2}};
    const std::vector<GridCell> overDryLand{
        {.x = 0, .y = 2}, {.x = 1, .y = 3}, {.x = 2, .y = 3}, {.x = 3, .y = 2}, {.x = 4, .y = 2}};
    CHECK(findCells() == throughTheGrass);

    // Someone in the grass is in the way, unless the game says that it does not matter.
    occupancy.Mark({.x = 1, .y = 2});
    CHECK(findCells() == overDryLand);
    query.occupiedBlocks = false;
    CHECK(findCells() == throughTheGrass);
}

TEST_CASE("[0010-CA-15] another game of the genre has the ground of the kit with its own heights") {
    // An island of 4 x 3 cells, with the wall of a castle in (2, 1). The heights of its land, in meters:
    //   y = 2:  1  1  1  3
    //   y = 1:  1  2  4  3
    //   y = 0:  0  2  4  1
    std::vector<std::uint8_t> values(12);
    values[6] = other_game::kCastleWall;
    const auto attributes = AttributeGrid::FromValues(4, 3, values);
    REQUIRE(attributes.has_value());
    const auto land = nexum::gridrpg::HeightGrid::FromHeights(
        *attributes, {0, 2, 4, 1, 1, 2, 4, 3, 1, 1, 1, 3}, other_game::kLandHeights);
    REQUIRE(land.has_value());

    // On the land, in the sea on both sides of the island, on the wall, and near the last beach. With the
    // numbers of another game, each of them would be another height: a cell of 100, the height 0 before the
    // map, another one after it and over the special cells, another bit for them, and a last column that goes
    // on into the first one.
    CHECK(land->HeightAt({3.0F, 1.0F}) == 3.0F);
    CHECK(land->HeightAt({-1.0F, 1.0F}) == -5.0F);
    CHECK(land->HeightAt({8.0F, 1.0F}) == -5.0F);
    CHECK(land->HeightAt({5.0F, 3.0F}) == 12.0F);
    CHECK(land->HeightAt({7.0F, 1.0F}) == 2.0F);

    // An arrow flies level over the island at 4.5 m, above all of its land, and hits the foot of the wall.
    const auto hit = nexum::gridrpg::FindGround(*land, {.start = {-1.0, 1.0, 4.5}, .end = {9.0, 1.0, 4.5}});
    REQUIRE(hit.has_value());
    CHECK(hit->cell == GridCell{.x = 1, .y = 0});
    CHECK(hit->point.x == doctest::Approx(2.5));
    CHECK(hit->point.z == doctest::Approx(4.5));
}

TEST_CASE("[0010-CA-13] another game of the genre has the camera of the kit with its own numbers") {
    // The hero stands on the wall of a castle. The expected numbers were worked out apart from the kit, from
    // what its header says of the camera. With any number of another game in the place of the one of this
    // game, at least one of them would be another: the two angles, how high the eye is for its distance, how
    // wide it sees and in which image, the two planes and the three numbers of the zoom.
    constexpr DVec3 kHero{5.0, 3.0, 12.0};
    constexpr nexum::gridrpg::ImageSize kWindow{.width = 1600, .height = 900};
    nexum::gridrpg::CameraZoom zoom(other_game::kCameraZoom);
    CHECK(zoom.DistanceAt(1.0F) == 16.0);
    const nexum::gridrpg::AerialCamera camera(other_game::kHeroCamera, kHero, zoom.DistanceAt(1.0F));
    CHECK(camera.Eye().x == doctest::Approx(-8.856406));
    CHECK(camera.Eye().y == doctest::Approx(-5.0));
    CHECK(camera.Eye().z == doctest::Approx(38.0));

    // Where a flag 4 m to the east of the hero is drawn in the window.
    const nexum::core::DMat4 drawing = camera.Projection(kWindow) * camera.View();
    const DVec3 flag = nexum::core::ProjectPoint(drawing, kHero + DVec3{4.0, 0.0, 0.0});
    CHECK((1.0 + flag.x) * 800.0 == doctest::Approx(870.390905));
    CHECK((1.0 - flag.y) * 450.0 == doctest::Approx(413.710980));

    // What the mouse sees 60 m ahead, and where the drawing under it starts and ends.
    const auto seenAt = [&](double depth) {
        return camera.PointSeenAt({400.0F, 300.0F}, kWindow, depth).value_or(DVec3{});
    };
    CHECK(seenAt(60.0).x == doctest::Approx(16.032619));
    CHECK(seenAt(60.0).y == doctest::Approx(33.625586));
    CHECK(seenAt(60.0).z == doctest::Approx(-6.630869));
    CHECK(nexum::core::ProjectPoint(drawing, seenAt(0.4)).z < 0.0);
    CHECK(nexum::core::ProjectPoint(drawing, seenAt(0.6)).z > 0.0);
    CHECK(nexum::core::ProjectPoint(drawing, seenAt(89.0)).z < 1.0);
    CHECK(nexum::core::ProjectPoint(drawing, seenAt(91.0)).z > 1.0);

    // The player moves the camera away: half of the way from 16 m to 24 m, and then half of what is left.
    zoom.Step(1);
    zoom.Advance();
    CHECK(zoom.DistanceAt(1.0F) == 20.0);
    zoom.Advance();
    CHECK(zoom.DistanceAt(1.0F) == 22.0);
}

TEST_CASE("[0010-CA-14] another game of the genre has the light of the kit with a sun of its own") {
    // An island of 4 x 3 corners, of sand but for the grass of its last row. The heights of its land, in
    // meters:
    //   y = 2:  1  1  1  3
    //   y = 1:  1  2  4  3
    //   y = 0:  0  2  4  1
    const auto attributes = AttributeGrid::FromValues(4, 3, std::vector<std::uint8_t>(12));
    REQUIRE(attributes.has_value());
    const auto land = nexum::gridrpg::HeightGrid::FromHeights(
        *attributes, {0, 2, 4, 1, 1, 2, 4, 3, 1, 1, 1, 3}, other_game::kLandHeights);
    REQUIRE(land.has_value());
    constexpr Rgba8 kSand{.r = 240, .g = 200, .b = 150, .a = 255};
    constexpr Rgba8 kGrass{.r = 90, .g = 200, .b = 60, .a = 255};
    const std::vector<Rgba8> colors{kSand, kSand, kSand,  kSand,  kSand,  kSand,
                                    kSand, kSand, kGrass, kGrass, kGrass, kGrass};
    auto light = nexum::gridrpg::LightGrid::FromColors(*land, colors, other_game::kWesternSun);
    REQUIRE(light.has_value());
    const auto colorAt = [&](GridCell corner) {
        return nexum::gridrpg::CornerColor(light->BaseAt(corner).value_or(nexum::core::Vec3{}));
    };

    // The expected colors were worked out apart from the kit, from what its header says of the light: a slope
    // that rises to the east, one that falls to the east and rises to the north, the beach at the end of the
    // first row, and the level land in the north. With any number of another game in the place of the one of
    // this game, at least one of them would be another: the sun, what comes from the sky, the side of a cell,
    // the land that goes on level after the last corners, no rule at all, and the first row of the lights at
    // the other end of the map.
    CHECK(colorAt({.x = 1, .y = 0}) == Rgba8{.r = 210, .g = 175, .b = 131, .a = 255});
    CHECK(colorAt({.x = 2, .y = 0}) == Rgba8{.r = 72, .g = 60, .b = 45, .a = 255});
    CHECK(colorAt({.x = 3, .y = 0}) == Rgba8{.r = 108, .g = 90, .b = 68, .a = 255});
    CHECK(colorAt({.x = 0, .y = 2}) == Rgba8{.r = 72, .g = 160, .b = 48, .a = 255});

    // At night there is no sun, and the land has just the light that the game gives it. A sun that stayed in
    // the kit would darken one of these slopes: the first one rises to the east, and the second one falls.
    light->UseSlopes(*land, std::nullopt);
    CHECK(colorAt({.x = 1, .y = 0}) == kSand);
    CHECK(colorAt({.x = 2, .y = 0}) == kSand);
    CHECK(colorAt({.x = 0, .y = 2}) == kGrass);
}

TEST_CASE("[0010-CA-18] another game of the genre has the ground of the kit in parts, with textures of its "
          "own, and draws the ones that its own camera sees") {
    // An island of 50 x 40 cells, 1 m above the sea, with a deep bay in its corner, a pond of one cell and
    // the wall of a castle, whose top is at 12 m.
    constexpr nexum::gridrpg::GridSize kIsland{.columns = 50, .rows = 40};
    std::vector<std::uint8_t> values(kIsland.CellCount());
    for (std::int32_t y = 0; y < 16; ++y) {
        for (std::int32_t x = 32; x < kIsland.columns; ++x) {
            values[kIsland.PlaceOf({.x = x, .y = y})] = 7;
        }
    }
    values[kIsland.PlaceOf({.x = 3, .y = 2})] = 2;
    values[kIsland.PlaceOf({.x = 20, .y = 20})] = other_game::kCastleWall;
    const auto attributes = AttributeGrid::FromValues(kIsland.columns, kIsland.rows, values);
    REQUIRE(attributes.has_value());
    const auto land = nexum::gridrpg::HeightGrid::FromHeights(
        *attributes, std::vector<float>(kIsland.CellCount(), 1.0F), other_game::kLandHeights);
    REQUIRE(land.has_value());
    std::vector<nexum::gridrpg::CellSurface> surfaces;
    for (const std::uint8_t value : values) {
        surfaces.push_back(other_game::LandSurfaceOf(value));
    }
    // An image of sand is as large as 2 x 2 cells, and one of the sea, as 8 x 4 of them.
    std::vector<nexum::core::Vec2> steps(32, nexum::core::Vec2{1.0F, 1.0F});
    steps[other_game::kSandTexture] = {0.5F, 0.5F};
    steps[other_game::kSeaTexture] = {0.125F, 0.25F};
    const std::vector<std::uint8_t> alphas(kIsland.CellCount(), 160);
    const auto parts = nexum::gridrpg::MakeGroundParts(
        *land, {.surfaces = surfaces, .topAlphas = alphas, .textureSteps = steps});
    REQUIRE(parts.has_value());

    // Of the 4 x 3 parts, the two of the bay do not exist. With a number of another game hidden in the kit,
    // at least one of these would be another: a cell of 100, another height over the walls, a texture 5 that
    // moves, a sea that moves only over the sea, no texture above 29, or 64 pixels of an image in each cell.
    CHECK(parts->size() == 10);
    const nexum::gridrpg::GroundPart& walled = parts->at(3);
    CHECK(walled.firstCell == GridCell{.x = 16, .y = 16});
    CHECK(walled.box.least == nexum::core::Vec3{32.0F, 32.0F, 1.0F});
    CHECK(walled.box.most == nexum::core::Vec3{64.0F, 64.0F, 12.0F});
    // The pond is in the first part, after 2 rows of 16 cells and 3 cells more.
    const nexum::gridrpg::GroundCorner& pond = parts->front().corners.at(std::size_t{4} * 35);
    CHECK(pond.position == nexum::core::Vec3{6.0F, 4.0F, 1.0F});
    CHECK(pond.baseTexture == other_game::kSandTexture);
    CHECK(pond.topTexture == other_game::kSeaTexture);
    CHECK(pond.baseUv == nexum::core::Vec2{1.5F, 1.0F});
    CHECK(pond.topUv == nexum::core::Vec2{0.375F, 0.5F});
    CHECK(pond.topAlpha == 160);
    CHECK_FALSE(pond.baseMoves);
    CHECK(pond.topMoves);

    // The parts that the camera of this game sees from the west and from near the north of the island, worked
    // out apart from the kit, with each triangle of the land cut by the edges of the image.
    const auto seenFrom = [&parts](const DVec3& hero, double distance) {
        const nexum::gridrpg::AerialCamera camera(other_game::kHeroCamera, hero, distance);
        const nexum::gridrpg::ViewVolume volume(camera.Projection({.width = 1600, .height = 900}) *
                                                camera.View());
        std::vector<GridCell> seen;
        for (const nexum::gridrpg::GroundPart& part : *parts) {
            if (volume.MaySee(part.box)) {
                seen.push_back(part.firstCell);
            }
        }
        return seen;
    };
    const std::vector<GridCell> fromTheWest{
        {.x = 0, .y = 0}, {.x = 16, .y = 0}, {.x = 0, .y = 16}, {.x = 16, .y = 16}, {.x = 0, .y = 32}};
    const std::vector<GridCell> fromTheNorth{
        {.x = 16, .y = 16}, {.x = 32, .y = 16}, {.x = 16, .y = 32}, {.x = 32, .y = 32}};
    CHECK(seenFrom({24.0, 30.0, 1.0}, 16.0) == fromTheWest);
    CHECK(seenFrom({60.0, 50.0, 1.0}, 8.0) == fromTheNorth);
}
