// The capture of the map tool with only the map seen from above (CA-17 of slice 8 and CA-18 of slice 9): the
// proof scene, with a map of the Nexum's own and a session on it, in which the character and a monster walk,
// and the image, 1280 x 768 with the five panels, the colors of the map in their places, the marks of the
// objects, and the way and the target of the character. Since slice 10, the scene that MuClient captures, and
// that the visual proof compares, has the ground in front: it is in ProofScenesTest.cpp. The options of the
// command line are in ClientOptionsTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "MapShell.hpp"
#include "WalkingWorld.hpp"

namespace {

using map_shell::Close;
using map_shell::Require;
using mu::maptool::MapProofCenter;
using mu::maptool::MapProofScene;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using walking_world::MiddleAt;
using walking_world::Way;

constexpr std::size_t kLimit = std::size_t{1} << 20U;

[[nodiscard]] nexum::gridrpg::AttributeGrid GridOf(const MapProofScene& scene) {
    const std::string path = mu::assets::AttributeGridCacheName(scene.map.folder, scene.map.grid);
    auto field = Require(nexum::assets::ParseCellField(Require(scene.cache->Read(path, kLimit))));
    return Require(
        nexum::gridrpg::AttributeGrid::FromValues(field.columns, field.rows, std::move(field.cells)));
}

[[nodiscard]] std::vector<std::uint8_t> ValuesOf(const nexum::gridrpg::AttributeGrid& grid) {
    std::vector<std::uint8_t> values;
    for (std::int32_t y = 0; y < grid.Rows(); ++y) {
        for (std::int32_t x = 0; x < grid.Columns(); ++x) {
            values.push_back(*grid.At({.x = x, .y = y}));
        }
    }
    return values;
}

// The moment of the capture, half way from the tick before to this one, and the ways of who walks in it,
// worked out from the rules of the search in the plan of slice 9, without the code of the client. The
// character goes along the safe zone, around the water, and up to the cell of the player; the monster, up and
// to the left.
constexpr int kTick = 38;
constexpr float kAlpha = 0.5F;

[[nodiscard]] Way WayOfTheHero() {
    return {.cells = {{.x = 17, .y = 20}, {.x = 18, .y = 20}, {.x = 19, .y = 20}, {.x = 20, .y = 20},
                      {.x = 21, .y = 20}, {.x = 22, .y = 20}, {.x = 23, .y = 20}, {.x = 24, .y = 20},
                      {.x = 25, .y = 20}, {.x = 26, .y = 20}, {.x = 27, .y = 20}, {.x = 28, .y = 20},
                      {.x = 29, .y = 20}, {.x = 30, .y = 20}, {.x = 31, .y = 21}, {.x = 32, .y = 22},
                      {.x = 33, .y = 23}, {.x = 34, .y = 23}, {.x = 35, .y = 23}, {.x = 36, .y = 24},
                      {.x = 37, .y = 25}},
            .directions = {3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 4, 4, 4, 3, 3, 4, 4}};
}

[[nodiscard]] Way WayOfTheMonster() {
    return {.cells = {{.x = 30, .y = 26},
                      {.x = 29, .y = 26},
                      {.x = 28, .y = 27},
                      {.x = 27, .y = 28},
                      {.x = 26, .y = 29}},
            .directions = {7, 6, 6, 6}};
}

// The cells of the way that the character still has: the one where its step ends, and the ones after it.
[[nodiscard]] std::vector<GridCell> CellsAhead() {
    const Way way = WayOfTheHero();
    return {way.cells.begin() + 5, way.cells.end()};
}

// Where the mark of the character is in the capture, the middle of the panel Map in the default arrangement,
// and where the middle of its cell is: half a cell to the right, because it is half way there.
constexpr std::int32_t kMarkX = 614;
constexpr std::int32_t kPixelsPerCell = 16;
constexpr std::int32_t kMiddleX = kMarkX + (kPixelsPerCell / 2);
constexpr std::int32_t kMiddleY = 395;

// The pixel in the middle of a cell, X to the right and Y up from the character, and then `right` and `down`
// pixels from there.
[[nodiscard]] Rgba8 PixelOf(const Image& picture, GridCell hero, GridCell cell, std::int32_t right = 0,
                            std::int32_t down = 0) {
    return picture.At(static_cast<std::uint32_t>(kMiddleX + ((cell.x - hero.x) * kPixelsPerCell) + right),
                      static_cast<std::uint32_t>(kMiddleY - ((cell.y - hero.y) * kPixelsPerCell) + down));
}

// A rectangle of the capture, from its top-left corner.
struct Area {
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t right = 0;
    std::uint32_t bottom = 0;
};

[[nodiscard]] std::size_t PixelsOf(const Image& picture, const Area& area, Rgba8 color) {
    std::size_t count = 0;
    for (std::uint32_t y = area.top; y < area.bottom; ++y) {
        for (std::uint32_t x = area.left; x < area.right; ++x) {
            count += Close(picture.At(x, y), color) ? 1U : 0U;
        }
    }
    return count;
}

// The place of a point of the map in the capture, from the mark of the character, which is at (22, 20.5).
[[nodiscard]] Vec2 PlaceOf(Vec2 point) {
    return {static_cast<float>(kMarkX) + ((point.x - 22.0F) * static_cast<float>(kPixelsPerCell)),
            static_cast<float>(kMiddleY) - ((point.y - 20.5F) * static_cast<float>(kPixelsPerCell))};
}

[[nodiscard]] Image Capture(nexum::debug::Logger& log) {
    const auto video = Require(nexum::platform::VideoSystem::Start());
    auto device = Require(nexum::render::GpuDevice::Create(video, nexum::render::GpuDeviceOptions{}));
    return Require(mu::maptool::CaptureMapProofScene(device, MapProofCenter::OnlyMap, log));
}

} // namespace

TEST_CASE(
    "[0008-CA-17] the map of the proof scene has a region of each attribute, cells with two of them and "
    "cells where only the client walks, with the character in its middle") {
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene(MapProofCenter::OnlyMap));
    const auto grid = GridOf(scene);
    CHECK(grid.Columns() == (2 * scene.heroCell.x) + 1);
    CHECK(grid.Rows() == (2 * scene.heroCell.y) + 1);

    const std::vector<std::uint8_t> values = ValuesOf(grid);
    for (const mu::maptool::AttributeLayer& layer : mu::maptool::kAttributeLayers) {
        CAPTURE(layer.name);
        CHECK(std::ranges::count(values, layer.bit) >= 40);
    }
    CHECK(std::ranges::count(values, std::uint8_t{0}) > 1000);
    CHECK(std::ranges::count(values, mu::world::kSafeZone | mu::world::kNoPassage) == 4);
    CHECK(std::ranges::count_if(values, mu::world::OnlyClientWalks) == 90);
    CHECK(grid.At(scene.heroCell) == mu::world::kSafeZone);

    // The F, by its corners: the stem at the left, the bar at the top, which is the longer one, and the one
    // in the middle, with nothing at the lower right.
    for (const GridCell cell :
         {GridCell{.x = 4, .y = 13}, GridCell{.x = 4, .y = 35}, GridCell{.x = 14, .y = 35},
          GridCell{.x = 14, .y = 33}, GridCell{.x = 11, .y = 26}, GridCell{.x = 11, .y = 24}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        CHECK(grid.At(cell) == mu::world::kNoPassage);
    }
    for (const GridCell cell :
         {GridCell{.x = 3, .y = 24}, GridCell{.x = 15, .y = 34}, GridCell{.x = 12, .y = 25},
          GridCell{.x = 9, .y = 30}, GridCell{.x = 9, .y = 23}, GridCell{.x = 14, .y = 13}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        CHECK(grid.At(cell) == std::uint8_t{0});
    }

    const auto index = Require(
        nexum::assets::ParseCacheIndex(Require(scene.cache->Read(nexum::assets::kCacheIndexName, kLimit))));
    CHECK(index.entries.size() == 4);
}

TEST_CASE("[0008-CA-17] the session of the proof scene has the character, another player, a monster that "
          "stands and one that walks, with names of the scene") {
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene(MapProofCenter::OnlyMap));
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    mu::world::WorldView world(log);
    for (const std::vector<mu::world::WorldEvent>& said : {scene.entry, scene.walks}) {
        for (const mu::world::WorldEvent& event : said) {
            world.Apply(event);
        }
    }
    const mu::world::Hero& hero = world.HeroState();
    REQUIRE(hero.loaded);
    // The tool opens the map of the character by itself.
    CHECK(mu::world::MapFolderOf(hero.map) == scene.map.folder);
    CHECK(scene.map.grid == scene.map.folder);

    int players = 0;
    int standing = 0;
    int walking = 0;
    const auto grid = GridOf(scene);
    for (const mu::world::WorldObject& object : world.Objects()) {
        CHECK(grid.At({.x = object.position.x, .y = object.position.y}).has_value());
        CHECK(grid.At({.x = object.target.x, .y = object.target.y}).has_value());
        if (object.kind == mu::world::ObjectKind::Player) {
            ++players;
            CHECK_FALSE(object.name.Empty());
            continue;
        }
        (object.Walking() ? walking : standing) += 1;
        CHECK(std::ranges::count(scene.characters.monsters, object.typeNumber,
                                 &mu::characters::Monster::number) == 1);
    }
    CHECK(players == 2);
    CHECK(standing == 1);
    CHECK(walking == 1);
}

TEST_CASE(
    "[0009-CA-18] at the moment of the capture, the character of the proof scene is half way between "
    "two cells, with the rest of its way to the target ahead, and the monster in the middle of a step") {
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene(MapProofCenter::OnlyMap));
    walking_world::WalkingWorld walks;
    walks.Tick(scene.entry);
    walks.GiveTheMap(GridOf(scene));
    REQUIRE(walks.client.OrderWalk(scene.target) == mu::online::OrderOutcome::Taken);
    walks.Tick(scene.walks);
    walks.Ticks(scene.walkTicks - 1);
    CHECK(scene.walkTicks == kTick);

    mu::maptool::ObjectPlaces places(walks.client.View(), &walks.client);
    places.SetAlpha(kAlpha);
    const auto placeOf = [&](mu::world::ObjectId id) {
        const auto place = places.PlaceOf(id);
        REQUIRE(place.has_value());
        return *place;
    };
    const mu::maptool::ObjectPlace hero = placeOf(walks.client.View().HeroState().id);
    CHECK(walking_world::SamePoint(hero.middle, MiddleAt(WayOfTheHero(), kTick, kAlpha)));
    // Half a cell, so the edges of the cells of the map are on whole pixels.
    CHECK(walking_world::SamePoint(hero.middle, Vec2{22.0F, 20.5F}));
    CHECK(hero.cell == scene.heroCell);
    CHECK(hero.direction == 3);
    CHECK(hero.goal == scene.target);
    REQUIRE(walks.client.WalkOfHero() != nullptr);
    std::vector<GridCell> ahead{hero.cell};
    const auto asked = walks.client.WalkOfHero()->Walk().CellsAhead();
    const auto toAsk = walks.client.WalkOfHero()->CellsToAsk();
    ahead.insert(ahead.end(), asked.begin(), asked.end());
    ahead.insert(ahead.end(), toAsk.begin(), toAsk.end());
    CHECK(ahead == CellsAhead());

    // Near half of its last step, where nobody takes it for one that stands on a cell.
    const auto& objects = walks.client.View().Objects();
    const auto monster = std::ranges::find_if(objects, &mu::world::WorldObject::Walking);
    REQUIRE(monster != objects.end());
    const mu::maptool::ObjectPlace walker = placeOf(monster->id);
    CHECK(walking_world::SamePoint(walker.middle, MiddleAt(WayOfTheMonster(), kTick, kAlpha)));
    CHECK(walker.cell == GridCell{.x = 26, .y = 29});
    CHECK(walker.direction == 6);
    CHECK(walker.middle.x > 26.8F);
    CHECK(walker.middle.x < 27.2F);
}

TEST_CASE(
    "[0008-CA-17] the capture has the map with sharp cells, X to the right and Y up, the three marks and "
    "the five panels, and is the same in every run") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    const Image picture = Capture(log);
    REQUIRE(picture.Width() == 1280);
    REQUIRE(picture.Height() == 768);
    for (const auto& entry : sink.Entries()) {
        CAPTURE(entry.message);
        CHECK(entry.level == nexum::debug::LogLevel::Info);
    }

    // Each cell of the map that the panel shows whole has its color in its middle, but the ones that have
    // something over it: the way of the character, with the target at its end; its mark, over two cells; and
    // the ones of the other player and of the two monsters, whose short lines end in the middle of a cell.
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene(MapProofCenter::OnlyMap));
    const auto grid = GridOf(scene);
    std::vector<GridCell> covered = CellsAhead();
    covered.insert(covered.end(), {{.x = 21, .y = 20},
                                   {.x = 35, .y = 16},
                                   {.x = 34, .y = 16},
                                   {.x = 10, .y = 25},
                                   {.x = 10, .y = 24},
                                   {.x = 26, .y = 29}});
    for (std::int32_t y = 0; y < grid.Rows(); ++y) {
        for (std::int32_t x = 1; x + 1 < grid.Columns(); ++x) {
            const GridCell cell{.x = x, .y = y};
            CAPTURE(cell.x);
            CAPTURE(cell.y);
            const Rgba8 color = mu::maptool::ColorOfCell(*grid.At(cell), mu::maptool::LayersOn{});
            const bool isCovered = std::ranges::find(covered, cell) != covered.end();
            CHECK(Close(PixelOf(picture, scene.heroCell, cell), color) != isCovered);
        }
    }

    // The edge of the water, at the left of the cell (33, 12): the ground up to its last pixel, then the line
    // between the cells, then the water, with nothing between the two colors.
    const Rgba8 water = mu::maptool::ColorOfCell(mu::world::kWater, mu::maptool::LayersOn{});
    const GridCell shore{.x = 33, .y = 12};
    CHECK(Close(PixelOf(picture, scene.heroCell, shore, -9), mu::maptool::kGroundColor));
    CHECK(Close(PixelOf(picture, scene.heroCell, shore, -7), water));

    // The marks, by their colors around the place of each one: of the two that walk, between two cells.
    const auto around = [&](Vec2 point, Rgba8 color) {
        const Vec2 mark = PlaceOf(point);
        const auto x = static_cast<std::uint32_t>(mark.x);
        const auto y = static_cast<std::uint32_t>(mark.y);
        return PixelsOf(picture, Area{.left = x - 8, .top = y - 8, .right = x + 9, .bottom = y + 9}, color);
    };
    CHECK(around(MiddleAt(WayOfTheHero(), kTick, kAlpha), mu::maptool::kHeroMarkColor) > 60);
    CHECK(around({35.5F, 16.5F}, mu::maptool::kOtherPlayerMarkColor) > 40);
    CHECK(around({10.5F, 25.5F}, mu::maptool::kNpcOrMonsterMarkColor) > 20);
    CHECK(around(MiddleAt(WayOfTheMonster(), kTick, kAlpha), mu::maptool::kNpcOrMonsterMarkColor) > 20);

    // The panels at the sides, each with texts, and the panel Layers with the square of each color.
    constexpr Rgba8 kText{.r = 255, .g = 255, .b = 255, .a = 255};
    constexpr Area kMaps{.left = 0, .top = 40, .right = 255, .bottom = 406};
    constexpr Area kLayers{.left = 0, .top = 430, .right = 255, .bottom = 768};
    constexpr Area kInspector{.left = 974, .top = 40, .right = 1280, .bottom = 406};
    constexpr Area kAround{.left = 974, .top = 430, .right = 1280, .bottom = 768};
    CHECK(PixelsOf(picture, kMaps, kText) > 300);
    CHECK(PixelsOf(picture, kLayers, kText) > 1000);
    CHECK(PixelsOf(picture, kInspector, kText) > 700);
    CHECK(PixelsOf(picture, kAround, kText) > 1000);
    std::vector<Rgba8> colors{mu::maptool::kGroundColor, mu::maptool::kOnlyClientWalksColor};
    for (const mu::maptool::AttributeLayer& layer : mu::maptool::kAttributeLayers) {
        colors.push_back(layer.color);
    }
    for (const Rgba8 color : colors) {
        CAPTURE(int{color.r});
        CHECK(PixelsOf(picture, kLayers, color) > 300);
    }

    // Another run, with a video, a GPU and workers of its own.
    CHECK(Capture(log) == picture);
}

TEST_CASE("[0009-CA-18] the capture has the way of the character whole, up to the cross on the target, both "
          "apart from the frame of the chosen cell, and each short line to where the step goes") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    const Image picture = Capture(log);
    constexpr GridCell kHeroCell{.x = 22, .y = 20};
    constexpr Rgba8 kYellow = mu::maptool::kHeroMarkColor;
    constexpr Rgba8 kRed = mu::maptool::kNpcOrMonsterMarkColor;

    // The line passes by the middle of each cell, but the first one, where the mark is, and the last one,
    // where the cross is, and half way between each two. The pixel over the middle is on the line, straight
    // or up to the right, and the ones farther from it, over and under, are beside it.
    const std::vector<GridCell> ahead = CellsAhead();
    for (std::size_t index = 1; index + 1 < ahead.size(); ++index) {
        const GridCell before = ahead[index - 1];
        const GridCell cell = ahead[index];
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        CHECK(Close(PixelOf(picture, kHeroCell, cell, 0, -1), kYellow));
        const std::int32_t left = (cell.x - before.x) * (kPixelsPerCell / 2);
        const std::int32_t down = (cell.y - before.y) * (kPixelsPerCell / 2);
        CHECK(Close(PixelOf(picture, kHeroCell, cell, -left, down - 1), kYellow));
        CHECK_FALSE(Close(PixelOf(picture, kHeroCell, cell, -left, down + 3), kYellow));
        CHECK_FALSE(Close(PixelOf(picture, kHeroCell, cell, -left, down - 5), kYellow));
    }

    // The cross has its four arms, and the color of the ground between them.
    constexpr GridCell kTarget{.x = 37, .y = 25};
    for (const std::int32_t right : {-6, 5}) {
        for (const std::int32_t down : {-6, 5}) {
            CAPTURE(right);
            CAPTURE(down);
            CHECK(Close(PixelOf(picture, kHeroCell, kTarget, right, down), kYellow));
        }
    }
    CHECK(Close(PixelOf(picture, kHeroCell, kTarget, 0, -7), mu::maptool::kGroundColor));
    CHECK(Close(PixelOf(picture, kHeroCell, kTarget, 0, 6), mu::maptool::kGroundColor));
    CHECK(Close(PixelOf(picture, kHeroCell, kTarget, 6, 0), mu::maptool::kGroundColor));

    // The frames of the chosen cell, of other colors, show at its right, over and under the way.
    for (const std::int32_t down : {-6, 5}) {
        CAPTURE(down);
        CHECK(Close(PixelOf(picture, kHeroCell, kHeroCell, 8, down), mu::maptool::kChosenCellColor));
        CHECK(Close(PixelOf(picture, kHeroCell, kHeroCell, 10, down), mu::maptool::kChosenCellEdgeColor));
        CHECK(Close(PixelOf(picture, kHeroCell, kHeroCell, 4, down),
                    mu::maptool::ColorOfCell(mu::world::kSafeZone, mu::maptool::LayersOn{})));
    }

    // The short line of the character goes to the right, wider than the way under it, and not up, where the
    // server had it turned. The one of the monster goes up and to the left, to the cell of its step.
    CHECK(Close(picture.At(kMarkX + 12, kMiddleY - 2), kYellow));
    CHECK(Close(picture.At(kMarkX - 1, kMiddleY - 13),
                mu::maptool::ColorOfCell(mu::world::kSafeZone, mu::maptool::LayersOn{})));
    const Vec2 monster = PlaceOf(MiddleAt(WayOfTheMonster(), kTick, kAlpha));
    CHECK(map_shell::HasColor(picture, monster + Vec2{-9.0F, -9.0F}, kRed));
    for (const Vec2 away : {Vec2{9.0F, 9.0F}, Vec2{-9.0F, 9.0F}, Vec2{9.0F, -9.0F}, Vec2{-13.0F, 0.0F},
                            Vec2{13.0F, 0.0F}, Vec2{0.0F, -13.0F}, Vec2{0.0F, 13.0F}}) {
        CAPTURE(away.x);
        CAPTURE(away.y);
        CHECK_FALSE(map_shell::HasColor(picture, monster + away, kRed));
    }

    // The title of the character in the panel "Em volta" is longer than without a target.
    constexpr Rgba8 kText{.r = 255, .g = 255, .b = 255, .a = 255};
    CHECK(PixelsOf(picture, Area{.left = 1100, .top = 452, .right = 1280, .bottom = 468}, kText) > 50);
}
