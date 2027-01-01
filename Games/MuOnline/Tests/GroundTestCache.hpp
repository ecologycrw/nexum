#pragma once

// The files of the ground of a map in a cache of the tests, as the importer would write them: the grid of the
// ground, the one of the attributes, the heights, the image of the light and the textures. The maps are made
// in the tests (INV-17).

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundTextures.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "ViewerTestCache.hpp"

namespace ground_test_cache {

using viewer_test_cache::CacheFile;

// A texture of a map: its number in the game, its image and the size that the image had before it was
// enlarged.
struct TextureOfMap {
    std::uint8_t number = 0;
    nexum::core::Image image;
    nexum::assets::TextureSize original;
};

struct MapOfCache {
    std::uint32_t folder = 1;
    nexum::gridrpg::GridSize size;
    // One for each cell, or for its first corner, row by row from y = 0.
    std::vector<std::uint8_t> lower;
    std::vector<std::uint8_t> upper;
    std::vector<std::uint8_t> blend;
    std::vector<std::uint8_t> attributes;
    std::vector<float> heights;
    std::vector<TextureOfMap> textures;
    nexum::core::Image light;
};

[[nodiscard]] inline std::vector<std::byte> BytesOf(nexum::core::Result<std::vector<std::byte>> written) {
    REQUIRE_MESSAGE(written.has_value(), (written ? "" : written.error().message));
    return *std::move(written);
}

// A square texture of one color, as its file gave it.
[[nodiscard]] inline TextureOfMap PlainTexture(std::uint8_t number, std::uint32_t side,
                                               nexum::core::Rgba8 color) {
    return {.number = number,
            .image = nexum::core::Image(side, side, color),
            .original = {.width = side, .height = side}};
}

// A level map with one texture, the number 0, everywhere, and the whole light.
[[nodiscard]] inline MapOfCache PlainMap(std::uint32_t folder, nexum::gridrpg::GridSize size) {
    const std::size_t cells = size.CellCount();
    MapOfCache map;
    map.folder = folder;
    map.size = size;
    map.lower.resize(cells);
    map.upper.assign(cells, mu::ground::kNoUpperTexture);
    map.blend.resize(cells);
    map.attributes.resize(cells);
    map.heights.assign(cells, 165.0F);
    map.textures = {PlainTexture(0, 4, {.r = 90, .g = 160, .b = 70, .a = 255})};
    map.light = nexum::core::Image(size.columns, size.rows,
                                   nexum::core::Rgba8{.r = 255, .g = 255, .b = 255, .a = 255});
    return map;
}

// A map with hills, four textures in patches of a few cells and a light that is not the same everywhere, so
// each place of it has a picture of its own.
[[nodiscard]] inline MapOfCache HillyMap(std::uint32_t folder, nexum::gridrpg::GridSize size) {
    MapOfCache map = PlainMap(folder, size);
    constexpr std::array<nexum::core::Rgba8, 4> kColors{{{.r = 200, .g = 60, .b = 50, .a = 255},
                                                         {.r = 70, .g = 190, .b = 60, .a = 255},
                                                         {.r = 60, .g = 80, .b = 210, .a = 255},
                                                         {.r = 210, .g = 200, .b = 70, .a = 255}}};
    map.textures.clear();
    for (std::size_t number = 0; number < kColors.size(); ++number) {
        map.textures.push_back(PlainTexture(static_cast<std::uint8_t>(number), 4, kColors.at(number)));
    }
    for (std::int32_t y = 0; y < size.rows; ++y) {
        for (std::int32_t x = 0; x < size.columns; ++x) {
            const std::size_t place = size.PlaceOf({.x = x, .y = y});
            map.lower[place] = static_cast<std::uint8_t>(((x / 3) + ((y / 2) * 3) + (x * y / 40)) % 4);
            map.heights[place] = 165.0F + (60.0F * std::sin(static_cast<float>(x) * 0.7F)) +
                                 (45.0F * std::cos(static_cast<float>(y) * 0.5F));
            const auto shade = static_cast<std::uint8_t>(150 + (((x * 5) + (y * 3)) % 100));
            map.light.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(size.rows - 1 - y)) = {
                .r = shade, .g = shade, .b = shade, .a = 255};
        }
    }
    return map;
}

[[nodiscard]] inline std::string GroundPath(std::uint32_t folder) {
    return "ground/world" + std::to_string(folder) + ".nxtiles";
}

[[nodiscard]] inline std::string AttributePath(std::uint32_t folder, std::uint32_t grid) {
    return "attributes/world" + std::to_string(folder) + "/terrain" + std::to_string(grid) + ".nxcells";
}

[[nodiscard]] inline std::string HeightPath(std::uint32_t folder) {
    return "heights/world" + std::to_string(folder) + "/terrainheight.nxheight";
}

[[nodiscard]] inline std::string LightPath(std::uint32_t folder) {
    return "textures/world" + std::to_string(folder) + "/terrainlight.jpg.ktx2";
}

[[nodiscard]] inline CacheFile GroundFile(const MapOfCache& map) {
    return {.name = GroundPath(map.folder),
            .bytes = BytesOf(
                nexum::assets::WriteTileField({.conversionVersion = 3,
                                               .source = viewer_test_cache::SourceOf("the ground of a map"),
                                               .columns = map.size.columns,
                                               .rows = map.size.rows,
                                               .lower = map.lower,
                                               .upper = map.upper,
                                               .blend = map.blend}))};
}

// The attributes of a map in the grid of this number, which is the one of the folder for most maps.
[[nodiscard]] inline CacheFile AttributeFile(const MapOfCache& map, std::uint32_t grid) {
    return {.name = AttributePath(map.folder, grid),
            .bytes = BytesOf(nexum::assets::WriteCellField(
                {.conversionVersion = 3,
                 .source = viewer_test_cache::SourceOf("the attributes of a map"),
                 .columns = map.size.columns,
                 .rows = map.size.rows,
                 .cells = map.attributes}))};
}

[[nodiscard]] inline CacheFile HeightFile(const MapOfCache& map) {
    return {.name = HeightPath(map.folder),
            .bytes = BytesOf(nexum::assets::WriteHeightField(
                {.conversionVersion = 3,
                 .source = viewer_test_cache::SourceOf("the heights of a map"),
                 .columns = map.size.columns,
                 .rows = map.size.rows,
                 .heights = map.heights}))};
}

[[nodiscard]] inline CacheFile ImageFile(std::string path, const nexum::core::Image& image,
                                         nexum::assets::TextureSize original) {
    return {.name = std::move(path),
            .bytes = BytesOf(nexum::assets::WriteTexture(
                {.image = image,
                 .original = original,
                 .logical = original,
                 .hasAlpha = false,
                 .hasHoles = false,
                 .conversionVersion = 3,
                 .source = viewer_test_cache::SourceOf("an image of the ground of a map")}))};
}

[[nodiscard]] inline CacheFile LightFile(const MapOfCache& map) {
    return ImageFile(LightPath(map.folder), map.light,
                     {.width = map.light.Width(), .height = map.light.Height()});
}

[[nodiscard]] inline CacheFile TextureFile(const MapOfCache& map, const TextureOfMap& texture) {
    return ImageFile(mu::ground::GroundTextureCacheName(map.folder, texture.number), texture.image,
                     texture.original);
}

// Every file of a map.
[[nodiscard]] inline std::vector<CacheFile> FilesOf(const MapOfCache& map) {
    std::vector<CacheFile> files{GroundFile(map), AttributeFile(map, map.folder), HeightFile(map),
                                 LightFile(map)};
    for (const TextureOfMap& texture : map.textures) {
        files.push_back(TextureFile(map, texture));
    }
    return files;
}

// The files without the one of this path, which has to be there.
[[nodiscard]] inline std::vector<CacheFile> Without(std::vector<CacheFile> files, std::string_view path) {
    CHECK(std::erase_if(files, [path](const CacheFile& file) { return file.name == path; }) == 1);
    return files;
}

// The files with this one in the place of the one of the same path, which has to be there.
[[nodiscard]] inline std::vector<CacheFile> With(std::vector<CacheFile> files, CacheFile file) {
    files = Without(std::move(files), file.name);
    files.push_back(std::move(file));
    return files;
}

} // namespace ground_test_cache
