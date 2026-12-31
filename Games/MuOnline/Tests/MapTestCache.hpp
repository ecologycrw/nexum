#pragma once

// The cache of the tests of the map tool, written by the tests themselves: the index with the entries that a
// test gives, and small attribute grids, mounted in memory with a reading that waits until the test lets it
// go on (GatedSource.hpp), and the workers that read it. The loading of the ground of a map uses it too
// (GroundLoadingTest.cpp), in both builds.

#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "GatedSource.hpp"
#include "MemorySource.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "ViewerTestCache.hpp"

namespace map_test_cache {

using viewer_test_cache::CacheFile;

[[nodiscard]] inline std::string PathOf(mu::assets::AttributeGridNumbers map) {
    return mu::assets::AttributeGridCacheName(map.folder, map.grid);
}

// The index with these results, whose sources are in the order given, and so in no order of the maps.
[[nodiscard]] inline CacheFile
IndexFile(const std::vector<std::pair<nexum::assets::CacheResultKind, std::string>>& results,
          std::vector<nexum::assets::CacheEntry> withoutResult = {}) {
    nexum::assets::CacheIndex index;
    index.conversionVersion = 2;
    for (const auto& [kind, path] : results) {
        std::string source = std::to_string(index.entries.size());
        source.insert(0, 3 - source.size(), '0');
        index.entries.push_back(viewer_test_cache::ConvertedEntry("sources/" + source, kind, path, 100));
    }
    for (nexum::assets::CacheEntry& entry : withoutResult) {
        index.entries.push_back(std::move(entry));
    }
    auto bytes = nexum::assets::WriteCacheIndex(index);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return CacheFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = std::move(*bytes)};
}

// The file of a map, with these cells.
[[nodiscard]] inline CacheFile GridFile(mu::assets::AttributeGridNumbers map, std::uint16_t columns,
                                        std::uint16_t rows, std::vector<std::uint8_t> cells) {
    nexum::assets::CellField field;
    field.conversionVersion = 2;
    field.source = viewer_test_cache::SourceOf("the attributes of a map");
    field.columns = columns;
    field.rows = rows;
    field.cells = std::move(cells);
    auto bytes = nexum::assets::WriteCellField(field);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return CacheFile{.name = PathOf(map), .bytes = std::move(*bytes)};
}

// The map of the tests of the memory of the frames, with as many cells as the server can say and each of the
// 128 values that a file may have.
inline constexpr mu::assets::AttributeGridNumbers kLargeMap{.folder = 1, .grid = 1};

[[nodiscard]] inline CacheFile LargeMap() {
    std::vector<std::uint8_t> cells(std::size_t{256} * 256);
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
        cells[cell] = static_cast<std::uint8_t>(cell % 128);
    }
    return GridFile(kLargeMap, 256, 256, std::move(cells));
}

// The index of more maps than the panel of the list has room for, the large one first.
[[nodiscard]] inline CacheFile IndexOfManyMaps() {
    constexpr std::uint32_t kMaps = 60;
    std::vector<std::pair<nexum::assets::CacheResultKind, std::string>> maps;
    for (std::uint32_t number = 1; number <= kMaps; ++number) {
        maps.emplace_back(nexum::assets::CacheResultKind::CellField,
                          PathOf({.folder = number, .grid = number}));
    }
    return IndexFile(maps);
}

// A cache open in the map tool, with its log and its workers.
struct OpenCache {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    gated_source::Gate gate;
    nexum::assets::Vfs vfs;
    // After the VFS, so the workers stop before what they read goes.
    std::unique_ptr<nexum::jobs::JobSystem> workers;

    // The files, of which the reading of `held` waits for the gate; an empty name holds none. The system has
    // `workerCount` workers and room for `capacity` jobs.
    explicit OpenCache(std::vector<CacheFile> files, std::string_view held = {}, std::size_t workerCount = 1,
                       std::size_t capacity = 16) {
        const auto mounted =
            vfs.Mount(std::make_unique<gated_source::GatedSource>(std::move(files), held, gate), 0);
        REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
        // One core is left to the main thread (nexum::jobs::WorkersFor).
        auto started = nexum::jobs::JobSystem::Start(
            nexum::jobs::JobSystemOptions{.cores = workerCount + 1, .capacity = capacity});
        REQUIRE_MESSAGE(started.has_value(), (started ? "" : started.error().message));
        workers = std::move(*started);
        REQUIRE(workers->WorkerCount() == workerCount);
    }

    // Frames, each of which only completes the jobs that ended, until `done`. Gives how many jobs completed.
    std::size_t PollUntil(const std::function<bool()>& done) const {
        const nexum::time::MonotonicClock clock;
        std::size_t completed = workers->Poll();
        while (!done() && clock.Elapsed() < memory_source::kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            completed += workers->Poll();
        }
        REQUIRE(done());
        return completed;
    }

    // Frames until `count` jobs completed.
    void CompleteJobs(std::size_t count) const {
        const nexum::time::MonotonicClock clock;
        std::size_t completed = workers->Poll();
        while (completed < count && clock.Elapsed() < memory_source::kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
            completed += workers->Poll();
        }
        REQUIRE(completed == count);
    }

    // Waits for a worker to be reading the file that the gate holds.
    void WaitForTheHeldReading() const {
        const nexum::time::MonotonicClock clock;
        while (!gate.started && clock.Elapsed() < memory_source::kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(gate.started);
    }

    // The log, a line for each message of this category, the only one there, with its level when it is a
    // warning.
    [[nodiscard]] std::vector<std::string> Lines(std::string_view category = "map") const {
        std::vector<std::string> lines;
        for (const auto& entry : sink.Entries()) {
            CHECK(entry.category == category);
            const bool warning = entry.level == nexum::debug::LogLevel::Warning;
            CHECK((warning || entry.level == nexum::debug::LogLevel::Info));
            lines.push_back((warning ? "warning: " : "") + entry.message);
        }
        return lines;
    }
};

} // namespace map_test_cache
