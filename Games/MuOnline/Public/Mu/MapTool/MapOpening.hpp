#pragma once

// The opening of a map in the map tool (the plan of slice 8, "A ferramenta do mapa"), only in the development
// build. A worker reads the grid of the map from the cache through the VFS, checks it whole
// (nexum::assets::ParseCellField, INV-12), counts the cells of each layer of color and makes the grid of the
// kit with it, so the frame waits neither for the disk (INV-06) nor for the counting. Only the map that was
// asked for last is ever there: its grid never shows under the numbers of another one, whatever the order in
// which the workers end.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Jobs/JobSystem.hpp"

namespace mu::maptool {

enum class AskedMapState : std::uint8_t {
    // No map was asked for yet.
    None,
    // A worker reads the map, or the job system did not complete its job yet (JobSystem::Poll).
    Reading,
    // The grid is there.
    Open,
    // The map could not be read, or it is not valid.
    Refused,
};

// The map that was asked for last, and what came of it.
struct AskedMap {
    AskedMapState state = AskedMapState::None;
    // Which map it is; it says nothing while no map was asked for.
    assets::AttributeGridNumbers numbers;
    // Which opening of the tool this is, counted from 1; 0 while no map was asked for. A map that is opened
    // again after another one is read again, and may have other cells, so what is made from a grid, such as
    // its image, is known by this number, and not by those of the map.
    std::uint64_t opening = 0;
    // The attributes of its cells; nothing unless Open.
    std::optional<nexum::gridrpg::AttributeGrid> grid;
    // How many of its cells each layer has, counted once, when it was read; none unless Open.
    LayerCounts counts;
    // Why it did not open; empty unless Refused.
    std::string refusal;
};

class MapOpening {
public:
    // `cache` may be null, when no cache is open: every map is then refused. The job system must stop before
    // the VFS of the cache is destroyed, because a worker may still be reading it. The opening may go before
    // a reading ends: what the worker read then goes with the job, without a word in the log. `jobs` and
    // `log` must outlive the opening.
    MapOpening(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, nexum::debug::Logger& log);
    MapOpening(const MapOpening&) = delete;
    MapOpening& operator=(const MapOpening&) = delete;
    MapOpening(MapOpening&&) = delete;
    MapOpening& operator=(MapOpening&&) = delete;
    ~MapOpening();

    // Asks for a map, in place of the one before, whose grid goes at once. The new one is there once the job
    // system completes its job, at a JobSystem::Poll of the main thread, which then writes to the log that it
    // opened, or why it did not. A map that is already open, or being read, is not read again; one that was
    // refused is.
    void Open(assets::AttributeGridNumbers map);

    // The map that was asked for last. The reference is good until the next Open.
    [[nodiscard]] const AskedMap& Asked() const noexcept { return *m_asked; }

    // How many times a map was asked for, also when it was already there: whoever loads something else of the
    // same map, as the ground in 3D, asks for it again then, because it may have been refused by itself.
    [[nodiscard]] std::uint64_t Requests() const noexcept { return m_requests; }

private:
    nexum::jobs::JobSystem* m_jobs;
    const nexum::assets::Vfs* m_cache;
    nexum::debug::Logger* m_log;
    // How many maps were asked for, without the times that the map was already there.
    std::uint64_t m_openings = 0;
    std::uint64_t m_requests = 0;
    // Never null, and a new one for each map asked for. Only the opening keeps it. The job looks at it
    // without keeping it (CacheReading.hpp), so a map that is no longer wanted has nowhere to arrive.
    std::shared_ptr<AskedMap> m_asked;
};

} // namespace mu::maptool
