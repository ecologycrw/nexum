// The capture of the map tool (CA-17 of slice 8): the proof scene, with a map of the Nexum's own and a
// session on it, and the image, 1280 x 768 with the five panels, the colors of the map in their places and
// the marks of the objects. The comparison with the approved image is the visual proof
// visual_proof_0008_map_tool, in tests/visual; the options of the command line are in ClientOptionsTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

namespace {

using mu::maptool::MapProofScene;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::gridrpg::GridCell;

constexpr std::size_t kLimit = std::size_t{1} << 20U;

template <typename Value>
[[nodiscard]] Value Require(nexum::core::Result<Value> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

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

// Where the middle of the cell of the character is in the capture: the middle of the panel Map in the default
// arrangement.
constexpr std::int32_t kMiddleX = 614;
constexpr std::int32_t kMiddleY = 395;
constexpr std::int32_t kPixelsPerCell = 16;

// The pixel in the middle of a cell, X to the right and Y up from the character, and then `right` and `down`
// pixels from there.
[[nodiscard]] Rgba8 PixelOf(const Image& picture, GridCell hero, GridCell cell, std::int32_t right = 0,
                            std::int32_t down = 0) {
    return picture.At(static_cast<std::uint32_t>(kMiddleX + ((cell.x - hero.x) * kPixelsPerCell) + right),
                      static_cast<std::uint32_t>(kMiddleY - ((cell.y - hero.y) * kPixelsPerCell) + down));
}

[[nodiscard]] bool Close(Rgba8 actual, Rgba8 expected) {
    return std::abs(int{actual.r} - int{expected.r}) <= 1 && std::abs(int{actual.g} - int{expected.g}) <= 1 &&
           std::abs(int{actual.b} - int{expected.b}) <= 1 && std::abs(int{actual.a} - int{expected.a}) <= 1;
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

[[nodiscard]] Image Capture(nexum::debug::Logger& log) {
    const auto video = Require(nexum::platform::VideoSystem::Start());
    auto device = Require(nexum::render::GpuDevice::Create(video, nexum::render::GpuDeviceOptions{}));
    return Require(mu::maptool::CaptureMapProofScene(device, log));
}

} // namespace

TEST_CASE(
    "[0008-CA-17] the map of the proof scene has a region of each attribute, cells with two of them and "
    "cells where only the client walks, with the character in its middle") {
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene());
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
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene());
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    mu::world::WorldView world(log);
    for (const mu::world::WorldEvent& event : scene.events) {
        world.Apply(event);
    }
    const mu::world::Hero& hero = world.HeroState();
    REQUIRE(hero.loaded);
    CHECK(GridCell{.x = hero.position.x, .y = hero.position.y} == scene.heroCell);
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

    // Each cell of the map that the panel shows whole, but those under a mark, a line or the frames of the
    // chosen one, has its color.
    const MapProofScene scene = Require(mu::maptool::MakeMapProofScene());
    const auto grid = GridOf(scene);
    int wrong = 0;
    for (std::int32_t y = 0; y < grid.Rows(); ++y) {
        for (std::int32_t x = 1; x + 1 < grid.Columns(); ++x) {
            const GridCell cell{.x = x, .y = y};
            const Rgba8 color = mu::maptool::ColorOfCell(*grid.At(cell), mu::maptool::LayersOn{});
            wrong += Close(PixelOf(picture, scene.heroCell, cell), color) ? 0 : 1;
        }
    }
    // The four marks, their short lines and the line of the monster that walks, which is 9 cells long.
    CHECK(wrong >= 4);
    CHECK(wrong <= 14);

    // The edge of the water, at the left of the cell (33, 12): the ground up to its last pixel, then the line
    // between the cells, then the water, with nothing between the two colors.
    const Rgba8 water = mu::maptool::ColorOfCell(mu::world::kWater, mu::maptool::LayersOn{});
    const GridCell shore{.x = 33, .y = 12};
    CHECK(Close(PixelOf(picture, scene.heroCell, shore, -9), mu::maptool::kGroundColor));
    CHECK(Close(PixelOf(picture, scene.heroCell, shore, -7), water));

    // The marks, by their colors around the middle of each cell.
    const auto around = [&](GridCell cell, Rgba8 color) {
        const auto x = static_cast<std::uint32_t>(kMiddleX + ((cell.x - scene.heroCell.x) * kPixelsPerCell));
        const auto y = static_cast<std::uint32_t>(kMiddleY - ((cell.y - scene.heroCell.y) * kPixelsPerCell));
        return PixelsOf(picture, Area{.left = x - 8, .top = y - 8, .right = x + 9, .bottom = y + 9}, color);
    };
    CHECK(around(scene.heroCell, mu::maptool::kHeroMarkColor) > 60);
    CHECK(around({.x = 35, .y = 16}, mu::maptool::kOtherPlayerMarkColor) > 40);
    CHECK(around({.x = 10, .y = 25}, mu::maptool::kNpcOrMonsterMarkColor) > 20);
    CHECK(around({.x = 26, .y = 29}, mu::maptool::kNpcOrMonsterMarkColor) > 20);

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
