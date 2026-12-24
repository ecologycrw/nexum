// The opening of a map in the map tool (CA-13 of slice 8, the part of the opening): a grid of a cache that
// the test writes (MapTestCache.hpp), read on a worker without the frame waiting for it, and given as the
// grid of the kit, with the counts of its layers; each map with a problem, with the exact reason; another map
// asked for while the first one is still being read, which never shows; and the tool closed with a reading
// that waits, runs or ended. The panels that show the map have their own tests.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

#include "MapTestCache.hpp"

namespace {

using map_test_cache::CacheFile;
using map_test_cache::GridFile;
using map_test_cache::OpenCache;
using map_test_cache::PathOf;
using mu::assets::AttributeGridNumbers;
using mu::maptool::AskedMapState;
using mu::maptool::LayerCounts;
using mu::maptool::MapOpening;
using Lines = std::vector<std::string>;

constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
constexpr AttributeGridNumbers kThird{.folder = 31, .grid = 311};

// Three maps that a single cell tells apart, by its size and by its value.
[[nodiscard]] std::vector<CacheFile> ThreeMaps() {
    return {GridFile(kFirst, 1, 1, {1}), GridFile(kSecond, 2, 1, {2, 2}), GridFile(kThird, 1, 3, {3, 3, 3})};
}

// Whether the map asked for last is `map`, open, with the cells of ThreeMaps: the value of each cell of a map
// is also how many cells it has.
void CheckIsOpen(const MapOpening& opening, AttributeGridNumbers map, std::uint8_t value) {
    REQUIRE(opening.Asked().state == AskedMapState::Open);
    CHECK(opening.Asked().numbers == map);
    CHECK(opening.Asked().refusal.empty());
    REQUIRE(opening.Asked().grid.has_value());
    CHECK(opening.Asked().grid->Columns() * opening.Asked().grid->Rows() == value);
    CHECK(opening.Asked().grid->At({.x = 0, .y = 0}) == std::optional<std::uint8_t>{value});
}

void CheckIsReading(const MapOpening& opening, AttributeGridNumbers map) {
    CHECK(opening.Asked().state == AskedMapState::Reading);
    CHECK(opening.Asked().numbers == map);
    CHECK_FALSE(opening.Asked().grid.has_value());
    CHECK(opening.Asked().counts == LayerCounts{});
    CHECK(opening.Asked().refusal.empty());
}

void WaitForTheMap(const OpenCache& cache, const MapOpening& opening) {
    cache.PollUntil([&opening] { return opening.Asked().state != AskedMapState::Reading; });
}

[[nodiscard]] std::string OpenLine(AttributeGridNumbers map, const std::string& size) {
    return "the map " + PathOf(map) + " is open, with " + size + " cells";
}

// The map of a cache with this file, which cannot be opened. The program goes on: another map opens.
void CheckIsRefused(std::vector<CacheFile> files, const std::string& refusal) {
    files.push_back(GridFile(kSecond, 2, 1, {2, 2}));
    OpenCache cache(std::move(files));
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    WaitForTheMap(cache, opening);
    CHECK(opening.Asked().state == AskedMapState::Refused);
    CHECK(opening.Asked().numbers == kFirst);
    CHECK(opening.Asked().refusal == refusal);
    CHECK_FALSE(opening.Asked().grid.has_value());

    opening.Open(kSecond);
    WaitForTheMap(cache, opening);
    CheckIsOpen(opening, kSecond, 2);
    CHECK(cache.Lines() == Lines{"warning: no map is open: " + refusal, OpenLine(kSecond, "2 x 1")});
}

} // namespace

TEST_CASE("[0008-CA-13] a map is read on a worker, without the frame waiting for it, and its grid is the one "
          "of the kit") {
    // The grid of the examples of the plan: 3 columns by 2 rows, row by row.
    OpenCache cache({GridFile(kFirst, 3, 2, {0, 1, 4, 5, 32, 127})}, PathOf(kFirst));
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    CHECK(opening.Asked().state == AskedMapState::None);
    CHECK(opening.Asked().opening == 0);
    CHECK_FALSE(opening.Asked().grid.has_value());
    CHECK(opening.Asked().refusal.empty());

    opening.Open(kFirst);
    cache.WaitForTheHeldReading();
    for (int frame = 0; frame < 5; ++frame) {
        CHECK(cache.workers->Poll() == 0);
        CheckIsReading(opening, kFirst);
    }
    // The map that is being read is not read again.
    opening.Open(kFirst);
    cache.gate.open = true;
    WaitForTheMap(cache, opening);

    REQUIRE(opening.Asked().state == AskedMapState::Open);
    CHECK(opening.Asked().numbers == kFirst);
    REQUIRE(opening.Asked().grid.has_value());
    const nexum::gridrpg::AttributeGrid& grid = *opening.Asked().grid;
    CHECK(grid.Columns() == 3);
    CHECK(grid.Rows() == 2);
    CHECK(grid.At({.x = 0, .y = 0}) == std::optional<std::uint8_t>{0});
    CHECK(grid.At({.x = 1, .y = 0}) == std::optional<std::uint8_t>{1});
    CHECK(grid.At({.x = 2, .y = 0}) == std::optional<std::uint8_t>{4});
    CHECK(grid.At({.x = 0, .y = 1}) == std::optional<std::uint8_t>{5});
    CHECK(grid.At({.x = 1, .y = 1}) == std::optional<std::uint8_t>{32});
    CHECK(grid.At({.x = 2, .y = 1}) == std::optional<std::uint8_t>{127});
    // Of 0, 1, 4, 5, 32 and 127: no ground, no passage, water, special height, action and safe zone.
    CHECK(opening.Asked().counts ==
          LayerCounts{.cells = 6, .attributes = {1, 3, 1, 1, 2, 3}, .ground = 1, .onlyClientWalks = 1});

    // Nor is the map that is open: all of them are one opening.
    opening.Open(kFirst);
    CHECK(opening.Asked().state == AskedMapState::Open);
    CHECK(opening.Asked().opening == 1);
    CHECK(cache.gate.reads == 1);
    CHECK(cache.Lines() == Lines{OpenLine(kFirst, "3 x 2")});
}

TEST_CASE("[0008-CA-13] a map that is missing or not valid gives the exact reason, and another one opens") {
    SUBCASE("the grid is missing") {
        CheckIsRefused({}, "could not read the map attributes/world1/terrain1.nxcells: the file "
                           "attributes/world1/terrain1.nxcells does not exist");
    }
    SUBCASE("the grid does not start with its mark") {
        CacheFile grid = GridFile(kFirst, 1, 1, {1});
        grid.bytes.front() = std::byte{0};
        CheckIsRefused({std::move(grid)}, "the map attributes/world1/terrain1.nxcells is not valid: the data "
                                          "does not start with the mark NXCELLS");
    }
    SUBCASE("the grid has a byte too many") {
        CacheFile grid = GridFile(kFirst, 1, 1, {1});
        grid.bytes.push_back(std::byte{0});
        CheckIsRefused({std::move(grid)}, "the map attributes/world1/terrain1.nxcells is not valid: the data "
                                          "has 1 byte too many, from byte 53");
    }
    SUBCASE("the file is larger than the largest grid") {
        CacheFile grid = GridFile(kFirst, 1, 1, {1});
        constexpr std::size_t kSide = nexum::assets::kLargestCellFieldSide;
        grid.bytes.resize(nexum::assets::kCellFieldHeaderSize + (kSide * kSide) + 1);
        CheckIsRefused({std::move(grid)}, "could not read the map attributes/world1/terrain1.nxcells: the "
                                          "test file is larger than the limit");
    }
}

TEST_CASE("[0008-CA-13] the largest grid of the format opens, with every cell counted") {
    constexpr std::uint16_t kSide = nexum::assets::kLargestCellFieldSide;
    OpenCache cache({GridFile(kFirst, kSide, kSide, std::vector<std::uint8_t>(std::size_t{kSide} * kSide))});
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    WaitForTheMap(cache, opening);
    CHECK(opening.Asked().state == AskedMapState::Open);
    CHECK(opening.Asked().counts == LayerCounts{.cells = 16'777'216, .ground = 16'777'216});
    CHECK(cache.Lines() == Lines{OpenLine(kFirst, "4096 x 4096")});
}

TEST_CASE("[0008-CA-13] without a cache, or with workers that refuse the reading, the map says why at once") {
    OpenCache cache(ThreeMaps());
    MapOpening none(*cache.workers, nullptr, cache.log);
    none.Open(kFirst);
    CHECK(none.Asked().state == AskedMapState::Refused);
    CHECK(none.Asked().numbers == kFirst);
    CHECK(none.Asked().refusal == "no cache is open");

    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    WaitForTheMap(cache, opening);
    CheckIsOpen(opening, kFirst, 1);
    cache.workers->RequestStop();
    opening.Open(kSecond);
    // The map before does not stay under the numbers of the one that was refused.
    CHECK(opening.Asked().state == AskedMapState::Refused);
    CHECK(opening.Asked().numbers == kSecond);
    CHECK(opening.Asked().refusal ==
          "could not start reading the map attributes/world2/terrain2.nxcells: the job system is stopping "
          "and starts no new job");
    CHECK_FALSE(opening.Asked().grid.has_value());
}

TEST_CASE("[0008-CA-13] a map that was refused is read again when it is asked for again") {
    CacheFile broken = GridFile(kFirst, 1, 1, {1});
    broken.bytes.pop_back();
    OpenCache cache({std::move(broken)});
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    for (int time = 1; time <= 2; ++time) {
        opening.Open(kFirst);
        CheckIsReading(opening, kFirst);
        WaitForTheMap(cache, opening);
        CHECK(opening.Asked().state == AskedMapState::Refused);
        CHECK(cache.gate.reads == time);
    }
}

TEST_CASE("[0008-CA-13] another map asked for while the first one is being read is the only one that opens") {
    // One worker, which holds the first map; the others wait in the queue behind it.
    OpenCache cache(ThreeMaps(), PathOf(kFirst));
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    cache.WaitForTheHeldReading();
    opening.Open(kSecond);
    CheckIsReading(opening, kSecond);
    opening.Open(kThird);
    CheckIsReading(opening, kThird);

    cache.gate.open = true;
    WaitForTheMap(cache, opening);
    CheckIsOpen(opening, kThird, 3);
    CHECK(cache.Lines() == Lines{OpenLine(kThird, "1 x 3")});
    // Nobody waited for the second map any more when its turn came, so it was not read.
    CHECK(cache.gate.reads == 2);

    // The map that is open goes as soon as another one is asked for.
    opening.Open(kSecond);
    CheckIsReading(opening, kSecond);
    WaitForTheMap(cache, opening);
    CheckIsOpen(opening, kSecond, 2);
}

TEST_CASE("[0008-CA-13] a map that arrives after the one asked for later does not take its place") {
    // Two workers: the first map is still being read when the second one is already open.
    OpenCache cache(ThreeMaps(), PathOf(kFirst), 2);
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    cache.WaitForTheHeldReading();
    opening.Open(kSecond);
    WaitForTheMap(cache, opening);
    CheckIsOpen(opening, kSecond, 2);

    cache.gate.open = true;
    cache.CompleteJobs(1);
    CheckIsOpen(opening, kSecond, 2);
    CHECK(cache.Lines() == Lines{OpenLine(kSecond, "2 x 1")});
}

TEST_CASE("[0008-CA-13] the first map asked for again, while its first reading runs, opens once") {
    OpenCache cache(ThreeMaps(), PathOf(kFirst));
    MapOpening opening(*cache.workers, &cache.vfs, cache.log);
    opening.Open(kFirst);
    cache.WaitForTheHeldReading();
    opening.Open(kSecond);
    opening.Open(kFirst);
    CheckIsReading(opening, kFirst);
    // The same map, but the third opening: what was made from the first one is not of this one.
    CHECK(opening.Asked().opening == 3);
    cache.gate.open = true;
    cache.CompleteJobs(3);
    CheckIsOpen(opening, kFirst, 1);
    CHECK(cache.Lines() == Lines{OpenLine(kFirst, "1 x 1")});
}

TEST_CASE("[0008-CA-13] the tool closed with a reading that did not end leaves nothing behind") {
    // One worker, and room for the two readings of the tool only: the next tool needs their places.
    OpenCache cache(ThreeMaps(), PathOf(kFirst), 1, 2);
    auto closed = std::make_unique<MapOpening>(*cache.workers, &cache.vfs, cache.log);
    closed->Open(kFirst);
    cache.WaitForTheHeldReading();
    closed->Open(kSecond);
    // The first reading runs, and the second one waits in the queue.
    closed.reset();
    cache.gate.open = true;
    cache.CompleteJobs(2);
    CHECK(cache.Lines().empty());
    // The one in the queue was not even made.
    CHECK(cache.gate.reads == 1);

    MapOpening next(*cache.workers, &cache.vfs, cache.log);
    next.Open(kSecond);
    next.Open(kThird);
    WaitForTheMap(cache, next);
    CheckIsOpen(next, kThird, 3);
}

TEST_CASE("[0008-CA-13] the tool closed with a map already read, but not delivered, leaves nothing behind") {
    OpenCache cache(ThreeMaps(), PathOf(kFirst));
    auto closed = std::make_unique<MapOpening>(*cache.workers, &cache.vfs, cache.log);
    closed->Open(kFirst);
    cache.WaitForTheHeldReading();
    cache.gate.open = true;
    // It waits for the reading to end, without completing it.
    cache.workers->Stop();
    CheckIsReading(*closed, kFirst);
    closed.reset();
    CHECK(cache.workers->Poll() == 1);
    CHECK(cache.Lines().empty());
}

TEST_CASE("[0008-CA-13] the program closed with a reading that runs waits for it and shows nothing") {
    OpenCache cache(ThreeMaps(), PathOf(kFirst));
    auto closed = std::make_unique<MapOpening>(*cache.workers, &cache.vfs, cache.log);
    closed->Open(kFirst);
    cache.WaitForTheHeldReading();
    closed->Open(kSecond);
    cache.gate.open = true;
    // The order of a program that closes: the tool, the workers and then the cache.
    closed.reset();
    cache.workers.reset();
    CHECK(cache.Lines().empty());
}
