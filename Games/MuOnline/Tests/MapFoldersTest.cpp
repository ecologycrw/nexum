// The folder of each map of the server (CA-10 of slice 8): the maps and the folders are the ones of the two
// tables of the plan of slice 8 ("A pasta de cada mapa"), written out here from the description of the
// knowledge center.
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <limits>

#include "Mu/World/MapFolders.hpp"

namespace {

using mu::world::MapFolderOf;

struct MapFolder {
    std::uint16_t map;
    std::uint32_t folder;
};

} // namespace

TEST_CASE("[0008-CA-10] the folder of a map is the one after its number") {
    // The maps of the table, and the ones right before and right after the maps that share a folder.
    constexpr std::array<MapFolder, 19> kMaps{{
        {.map = 0, .folder = 1},   {.map = 1, .folder = 2},   {.map = 2, .folder = 3},
        {.map = 3, .folder = 4},   {.map = 4, .folder = 5},   {.map = 9, .folder = 10},
        {.map = 10, .folder = 11}, {.map = 30, .folder = 31}, {.map = 31, .folder = 32},
        {.map = 33, .folder = 34}, {.map = 35, .folder = 36}, {.map = 37, .folder = 38},
        {.map = 44, .folder = 45}, {.map = 51, .folder = 52}, {.map = 54, .folder = 55},
        {.map = 55, .folder = 56}, {.map = 63, .folder = 64}, {.map = 80, .folder = 81},
        {.map = 81, .folder = 82},
    }};
    for (const MapFolder& map : kMaps) {
        CAPTURE(map.map);
        CHECK(MapFolderOf(map.map) == map.folder);
    }
    // The largest number does not turn around.
    CHECK(MapFolderOf(std::numeric_limits<std::uint16_t>::max()) == 65'536);
}

TEST_CASE("[0008-CA-10] the maps that share a folder have the one of the table of the knowledge center") {
    // Every map of the table, one by one.
    constexpr std::array<MapFolder, 29> kMaps{{
        {.map = 11, .folder = 12}, {.map = 12, .folder = 12}, {.map = 13, .folder = 12},
        {.map = 14, .folder = 12}, {.map = 15, .folder = 12}, {.map = 16, .folder = 12},
        {.map = 17, .folder = 12}, {.map = 52, .folder = 12}, {.map = 18, .folder = 19},
        {.map = 19, .folder = 19}, {.map = 20, .folder = 19}, {.map = 21, .folder = 19},
        {.map = 22, .folder = 19}, {.map = 23, .folder = 19}, {.map = 53, .folder = 19},
        {.map = 24, .folder = 25}, {.map = 25, .folder = 25}, {.map = 26, .folder = 25},
        {.map = 27, .folder = 25}, {.map = 28, .folder = 25}, {.map = 29, .folder = 25},
        {.map = 36, .folder = 25}, {.map = 45, .folder = 47}, {.map = 46, .folder = 47},
        {.map = 47, .folder = 47}, {.map = 48, .folder = 47}, {.map = 49, .folder = 47},
        {.map = 50, .folder = 47}, {.map = 32, .folder = 10},
    }};
    for (const MapFolder& map : kMaps) {
        CAPTURE(map.map);
        CHECK(MapFolderOf(map.map) == map.folder);
    }
}
