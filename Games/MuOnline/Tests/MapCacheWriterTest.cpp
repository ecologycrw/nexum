// Writes the cache of the tests of the map tool of MuClient (CA-15 of slice 8), all of it the Nexum's own,
// into the folder given, whose folders attributes/world1, world10, world31 and world40 exist:
// - attributes/world1/terrain1.nxcells: 48 × 40 cells, with a region of each attribute, a cell with two of
//   them and the shape of an F, which shows a map that is mirrored or upside down;
// - terrain10 of world10, and terrain31 and terrain311 of world31: small maps of one attribute;
// - attributes/world40/terrain40.nxcells: the first half of the bytes of a map, so one that is not valid;
// - cache.nxindex: the index, whose sources are in no order of the maps, with a model that the list leaves
//   out.
//
// muonline_map_test_cache FOLDER

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "CacheWriting.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Result.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace core = nexum::core;
using mu::assets::AttributeGridNumbers;
using nexum::assets::CacheResultKind;
using nexum::assets::CellField;
using viewer_test_cache::CacheFile;

constexpr std::uint32_t kConversionVersion = 2;
constexpr std::uint16_t kColumns = 48;
constexpr std::uint16_t kRows = 40;
constexpr std::uint16_t kSmallSide = 8;

// The cells from (left, bottom), as many as the two sizes say, with one value.
struct Region {
    std::size_t left = 0;
    std::size_t bottom = 0;
    std::size_t columns = 0;
    std::size_t rows = 0;
    std::uint8_t value = 0;
};

[[nodiscard]] CellField FieldOf(std::uint16_t columns, std::uint16_t rows, std::uint8_t value) {
    CellField field;
    field.conversionVersion = kConversionVersion;
    field.source = viewer_test_cache::SourceOf("the attributes of a map of the tests");
    field.columns = columns;
    field.rows = rows;
    field.cells.assign(std::size_t{columns} * rows, value);
    return field;
}

void Paint(CellField& field, const Region& region) {
    for (std::size_t y = region.bottom; y < region.bottom + region.rows; ++y) {
        for (std::size_t x = region.left; x < region.left + region.columns; ++x) {
            field.cells[(y * field.columns) + x] = region.value;
        }
    }
}

[[nodiscard]] CellField FirstMap() {
    using namespace mu::world;
    CellField field = FieldOf(kColumns, kRows, 0);
    constexpr std::uint8_t kBoth = kSafeZone | kNoPassage;
    for (const Region& region : {
             Region{.left = 3, .bottom = 3, .columns = 14, .rows = 10, .value = kSafeZone},
             Region{.left = 8, .bottom = 7, .columns = 3, .rows = 2, .value = kBoth},
             Region{.left = 3, .bottom = 17, .columns = 6, .rows = 5, .value = kAction},
             Region{.left = 11, .bottom = 17, .columns = 6, .rows = 5, .value = kSpecialHeight},
             Region{.left = 3, .bottom = 27, .columns = 14, .rows = 9, .value = kNoGround},
             Region{.left = 41, .bottom = 3, .columns = 4, .rows = 16, .value = kWater},
             // The F: the stem, the bar at the top and the one in the middle.
             Region{.left = 22, .bottom = 6, .columns = 4, .rows = 30, .value = kNoPassage},
             Region{.left = 26, .bottom = 32, .columns = 14, .rows = 4, .value = kNoPassage},
             Region{.left = 26, .bottom = 20, .columns = 9, .rows = 4, .value = kNoPassage},
         }) {
        Paint(field, region);
    }
    return field;
}

struct MapOfCache {
    AttributeGridNumbers numbers;
    CellField field;
    // Whether the file has only the first half of its bytes.
    bool cut = false;
};

// The maps in the order of their sources in the index.
[[nodiscard]] std::vector<MapOfCache> Maps() {
    std::vector<MapOfCache> maps;
    maps.push_back({.numbers = {.folder = 31, .grid = 311},
                    .field = FieldOf(kSmallSide, kSmallSide, mu::world::kNoGround)});
    maps.push_back(
        {.numbers = {.folder = 10, .grid = 10}, .field = FieldOf(kSmallSide, kSmallSide, mu::world::kWater)});
    maps.push_back({.numbers = {.folder = 40, .grid = 40},
                    .field = FieldOf(kSmallSide, kSmallSide, mu::world::kWater),
                    .cut = true});
    maps.push_back({.numbers = {.folder = 1, .grid = 1}, .field = FirstMap()});
    maps.push_back({.numbers = {.folder = 31, .grid = 31},
                    .field = FieldOf(kSmallSide, kSmallSide, mu::world::kSafeZone)});
    return maps;
}

[[nodiscard]] core::Result<std::vector<CacheFile>> CacheFiles() {
    std::vector<CacheFile> files;
    nexum::assets::CacheIndex index;
    index.conversionVersion = kConversionVersion;
    for (const MapOfCache& map : Maps()) {
        auto bytes = nexum::assets::WriteCellField(map.field);
        if (!bytes) {
            return core::MakeError("could not make a map: " + bytes.error().message);
        }
        if (map.cut) {
            bytes->resize(bytes->size() / 2);
        }
        const std::string path = mu::assets::AttributeGridCacheName(map.numbers.folder, map.numbers.grid);
        index.entries.push_back(
            viewer_test_cache::ConvertedEntry("sources/map" + std::to_string(index.entries.size()),
                                              CacheResultKind::CellField, path, bytes->size()));
        files.push_back(CacheFile{.name = path, .bytes = std::move(*bytes)});
    }
    index.entries.push_back(viewer_test_cache::ConvertedEntry("sources/model", CacheResultKind::Model,
                                                              viewer_test_cache::kModelPath, 1));
    auto bytes = nexum::assets::WriteCacheIndex(index);
    if (!bytes) {
        return core::MakeError("could not make the index: " + bytes.error().message);
    }
    files.push_back(
        CacheFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = std::move(*bytes)});
    return files;
}

} // namespace

int main(int argc, char* argv[]) {
    return cache_writing::WriteCache(std::span(argv, static_cast<std::size_t>(argc)),
                                     "muonline_map_test_cache", CacheFiles());
}
