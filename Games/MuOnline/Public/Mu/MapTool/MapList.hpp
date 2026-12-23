#pragma once

// The maps of the cache that the map tool lists (the plan of slice 8, "A ferramenta do mapa"), only in the
// development build. A worker reads the index of the cache (cache.nxindex) through the VFS and checks it
// whole (nexum::assets::ParseCacheIndex), so the frame never waits for the disk (INV-06) and a list never
// comes from an index that is not valid (INV-12). The maps are the converted entries whose result is a cell
// grid at a path that mu::assets::AttributeGridCacheName gives, each by the two numbers of that path. A path
// of the index comes from outside: a cell grid at any other one is left out, and the log says so.

#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include "Mu/Assets/CacheNames.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

namespace mu::maptool {

enum class MapListState : std::uint8_t {
    // A worker reads the index, or the job system did not complete its job yet (JobSystem::Poll).
    Reading,
    // The maps are in the list, which has at least one.
    Listed,
    // The index is valid and has no map, as that of a cache imported before slice 8.
    NoMaps,
    // The index could not be read, or it is not valid.
    Refused,
    // No cache is open: nothing is read.
    NoCache,
};

class MapList {
public:
    // Gives the reading of the index of `cache` to a worker of `jobs`. The list is there once the job system
    // completes the job, at a JobSystem::Poll of the main thread, which then writes to `log` how many maps
    // the list has, or why it has none. Without a cache (null), or when the job system refuses the job, the
    // list has its state at once, and says so in `log`. The job system must stop before the VFS of the cache
    // is destroyed, because a worker may still be reading it. The list may go before its job completes: what
    // the worker read then goes with the job, without a word in the log. `log` must outlive the list.
    MapList(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, nexum::debug::Logger& log);
    MapList(const MapList&) = delete;
    MapList& operator=(const MapList&) = delete;
    MapList(MapList&&) = delete;
    MapList& operator=(MapList&&) = delete;
    ~MapList();

    [[nodiscard]] MapListState State() const noexcept;
    // The maps, in the order of the numbers of their folders. In a folder, the base grid, which has the
    // number of the folder, comes first; the others, which a map has for its states, follow it in the order
    // of their numbers. None unless Listed.
    [[nodiscard]] std::span<const assets::AttributeGridNumbers> Maps() const noexcept;
    // Why the list has no map; empty only when Reading or Listed.
    [[nodiscard]] const std::string& Refusal() const noexcept;

    // Where the job puts what it read; only MapList.cpp knows it.
    struct Shelf;

private:
    // Only the list keeps it. The job looks at it without keeping it (CacheReading.hpp), so nothing points to
    // a list that is gone.
    std::shared_ptr<Shelf> m_shelf;
};

} // namespace mu::maptool
