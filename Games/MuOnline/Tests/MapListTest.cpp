// The list of the maps of the cache in the map tool (CA-13 of slice 8, the part of the list): the index of a
// cache that the test writes (MapTestCache.hpp), read on a worker, with only its attribute grids, in the
// order of their numbers; each cache with a problem, with the exact reason; and the tool closed while the
// index is still being read. Since slice 10, the list also leaves out the tile fields of the ground of the
// maps (ADR 0058). The panel that shows the list has its own tests.
#include <doctest/doctest.h>

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

#include "MapTestCache.hpp"
#include "ViewerTestCache.hpp"

namespace {

using map_test_cache::CacheFile;
using map_test_cache::IndexFile;
using map_test_cache::OpenCache;
using mu::assets::AttributeGridNumbers;
using mu::maptool::MapList;
using mu::maptool::MapListState;
using nexum::assets::CacheResultKind;
using Lines = std::vector<std::string>;

[[nodiscard]] std::vector<AttributeGridNumbers> MapsOf(const MapList& list) {
    return {list.Maps().begin(), list.Maps().end()};
}

// The list of a cache with these files, once it is there.
void CheckEmptyList(std::vector<CacheFile> files, MapListState state, const std::string& refusal,
                    Lines warnings = {}) {
    OpenCache cache(std::move(files));
    const MapList list(*cache.workers, &cache.vfs, cache.log);
    cache.PollUntil([&list] { return list.State() != MapListState::Reading; });
    CHECK(list.State() == state);
    CHECK(list.Refusal() == refusal);
    CHECK(list.Maps().empty());
    warnings.push_back("warning: the list of maps is empty: " + refusal);
    CHECK(cache.Lines() == warnings);
}

} // namespace

TEST_CASE("[0008-CA-13] the list has only the attribute grids of the index, read on a worker, in the order "
          "of their numbers") {
    // Everything else an index may have: other results, a cell grid that is of no map, and entries without
    // a result.
    const CacheFile index =
        IndexFile({{CacheResultKind::CellField, "attributes/world10/terrain10.nxcells"},
                   {CacheResultKind::CellField, "attributes/world31/terrain312.nxcells"},
                   {CacheResultKind::Model, "models/world1/terrain1.nxmodel"},
                   {CacheResultKind::CellField, "attributes/world9/terrain9.nxcells"},
                   {CacheResultKind::CellField, "attributes/world31/terrain5.nxcells"},
                   {CacheResultKind::HeightField, "heights/world1/terrain1.nxheight"},
                   {CacheResultKind::CellField, "attributes/world31/terrain31.nxcells"},
                   {CacheResultKind::CellField, "attributes/world100/terrain100.nxcells"},
                   {CacheResultKind::CellField, "attributes/world31/terrain311.nxcells"},
                   {CacheResultKind::CellField, "attributes/world1/other.nxcells"},
                   {CacheResultKind::Texture, "textures/world1/terrain1.ktx2"},
                   {CacheResultKind::CellField, "attributes/world2/terrain21.nxcells"},
                   {CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}},
                  {viewer_test_cache::IndexEntry("world3/checked", nexum::assets::CacheOutcome::Checked),
                   viewer_test_cache::IndexEntry("world4/failed", nexum::assets::CacheOutcome::Failed)});
    OpenCache cache({index}, nexum::assets::kCacheIndexName);

    const MapList list(*cache.workers, &cache.vfs, cache.log);
    cache.WaitForTheHeldReading();
    // The worker waits at the gate, and the main thread does not wait for it.
    for (int frame = 0; frame < 5; ++frame) {
        CHECK(cache.workers->Poll() == 0);
        CHECK(list.State() == MapListState::Reading);
        CHECK(list.Maps().empty());
        CHECK(list.Refusal().empty());
    }
    CHECK(cache.Lines().empty());
    cache.gate.open = true;
    cache.PollUntil([&list] { return list.State() != MapListState::Reading; });

    REQUIRE(list.State() == MapListState::Listed);
    CHECK(list.Refusal().empty());
    // The folder 9 before the 10, and the 31 before the 100. In the folder 31, the base grid before the
    // others, also before the one with a smaller number; the folder 2 has only a grid of a state.
    CHECK(MapsOf(list) == std::vector<AttributeGridNumbers>{{.folder = 1, .grid = 1},
                                                            {.folder = 2, .grid = 21},
                                                            {.folder = 9, .grid = 9},
                                                            {.folder = 10, .grid = 10},
                                                            {.folder = 31, .grid = 31},
                                                            {.folder = 31, .grid = 5},
                                                            {.folder = 31, .grid = 311},
                                                            {.folder = 31, .grid = 312},
                                                            {.folder = 100, .grid = 100}});
    CHECK(cache.Lines() ==
          Lines{"warning: the list of maps leaves out 1 cell grid of cache.nxindex, because its path is not "
                "the one of a map: attributes/world1/other.nxcells",
                "the list of maps has 9 maps, read from cache.nxindex"});
    // Only the index was read: no grid.
    CHECK(cache.gate.reads == 1);
}

// ADR 0058 asks for it: who reads the index covers the result of slice 10.
TEST_CASE("the list leaves out the tile fields of the ground of the maps, without a warning") {
    // The second tile field has the path of attributes: the kind of the result decides, and not its path.
    OpenCache cache({IndexFile({{CacheResultKind::TileField, "ground/world1.nxtiles"},
                                {CacheResultKind::TileField, "attributes/world2/terrain2.nxcells"},
                                {CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}})});
    const MapList list(*cache.workers, &cache.vfs, cache.log);
    cache.PollUntil([&list] { return list.State() != MapListState::Reading; });
    CHECK(MapsOf(list) == std::vector<AttributeGridNumbers>{{.folder = 1, .grid = 1}});
    CHECK(cache.Lines() == Lines{"the list of maps has 1 map, read from cache.nxindex"});
}

TEST_CASE("[0008-CA-13] a cache without a map, or whose index is missing or not valid, gives the exact "
          "reason") {
    SUBCASE("the index has no map, as in a cache imported before the maps") {
        CheckEmptyList({IndexFile({{CacheResultKind::Model, "models/a.nxmodel"}})}, MapListState::NoMaps,
                       "cache.nxindex has no attribute grid of a map");
    }
    SUBCASE("the index is of an empty import") {
        CheckEmptyList({IndexFile({})}, MapListState::NoMaps, "cache.nxindex has no attribute grid of a map");
    }
    SUBCASE("no cell grid of the index has the name of a map") {
        CheckEmptyList({IndexFile({{CacheResultKind::CellField, "attributes/world01/terrain1.nxcells"},
                                   {CacheResultKind::CellField, "grids/world1/terrain1.nxcells"}})},
                       MapListState::NoMaps, "cache.nxindex has no attribute grid of a map",
                       {"warning: the list of maps leaves out 2 cell grids of cache.nxindex, because their "
                        "paths are not the ones of maps, such as attributes/world01/terrain1.nxcells"});
    }
    SUBCASE("the index is missing") {
        CheckEmptyList({}, MapListState::Refused,
                       "could not read cache.nxindex: the file cache.nxindex does not exist");
    }
    SUBCASE("the index does not start with its mark") {
        CacheFile index = IndexFile({{CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}});
        index.bytes.front() = std::byte{0};
        CheckEmptyList({std::move(index)}, MapListState::Refused,
                       "cache.nxindex is not valid: the data does not start with the mark NXCACHE");
    }
    SUBCASE("the index has a byte too many") {
        CacheFile index = IndexFile({{CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}});
        const std::string size = std::to_string(index.bytes.size());
        index.bytes.push_back(std::byte{0});
        CheckEmptyList({std::move(index)}, MapListState::Refused,
                       "cache.nxindex is not valid: the data has 1 byte too many, from byte " + size);
    }
}

TEST_CASE("[0008-CA-13] without a cache, or with workers that refuse the reading, the list says why at "
          "once") {
    OpenCache cache({IndexFile({{CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}})});
    const MapList none(*cache.workers, nullptr, cache.log);
    CHECK(none.State() == MapListState::NoCache);
    CHECK(none.Refusal() == "no cache is open");
    CHECK(none.Maps().empty());

    cache.workers->RequestStop();
    const MapList refused(*cache.workers, &cache.vfs, cache.log);
    CHECK(refused.State() == MapListState::Refused);
    CHECK(refused.Refusal() ==
          "could not start reading cache.nxindex: the job system is stopping and starts no new job");
    CHECK(refused.Maps().empty());
    CHECK(cache.Lines() == Lines{"warning: the list of maps is empty: no cache is open",
                                 "warning: the list of maps is empty: could not start reading cache.nxindex: "
                                 "the job system is stopping and starts no new job"});
    CHECK(cache.gate.reads == 0);
}

TEST_CASE("[0008-CA-13] the tool closed while the index is being read leaves nothing behind") {
    // Room for one job only: another list needs the place of the one that closed.
    OpenCache cache({IndexFile({{CacheResultKind::CellField, "attributes/world1/terrain1.nxcells"}})},
                    nexum::assets::kCacheIndexName, 1, 1);
    auto closed = std::make_unique<MapList>(*cache.workers, &cache.vfs, cache.log);
    cache.WaitForTheHeldReading();
    closed.reset();
    cache.gate.open = true;
    cache.CompleteJobs(1);
    // What the worker read reached nobody.
    CHECK(cache.Lines().empty());

    const MapList again(*cache.workers, &cache.vfs, cache.log);
    cache.PollUntil([&again] { return again.State() != MapListState::Reading; });
    CHECK(MapsOf(again) == std::vector<AttributeGridNumbers>{{.folder = 1, .grid = 1}});
    CHECK(cache.Lines() == Lines{"the list of maps has 1 map, read from cache.nxindex"});
}
