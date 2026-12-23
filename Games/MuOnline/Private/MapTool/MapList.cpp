#include "Mu/MapTool/MapList.hpp"

#include <algorithm>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "Mu/CountText.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Result.hpp"

#include "CacheReading.hpp"

namespace mu::maptool {

namespace core = nexum::core;

namespace {

constexpr nexum::debug::LogCategory kMapCategory{"map"};

// What a worker read of the index: the maps, and the paths of the cell grids that are not the ones of a map,
// which the list leaves out.
struct ReadMaps {
    std::vector<assets::AttributeGridNumbers> maps;
    std::vector<std::string> leftOut;
};

// The order of the list: the folder, the base grid of the folder before the others, and the number of the
// grid.
[[nodiscard]] bool ComesBefore(const assets::AttributeGridNumbers& map,
                               const assets::AttributeGridNumbers& other) noexcept {
    const bool isBase = map.grid == map.folder;
    const bool otherIsBase = other.grid == other.folder;
    return std::tuple(map.folder, !isBase, map.grid) < std::tuple(other.folder, !otherIsBase, other.grid);
}

// The work of the worker: reads the index and checks it, and keeps the numbers of its maps.
[[nodiscard]] core::Result<ReadMaps> ReadMapsOfIndex(const nexum::assets::Vfs& cache) {
    const std::string index(nexum::assets::kCacheIndexName);
    auto bytes = cache.Read(index, nexum::assets::kLargestCacheIndex);
    if (!bytes) {
        return core::MakeError("could not read " + index + ": " + bytes.error().message);
    }
    auto parsed = nexum::assets::ParseCacheIndex(*bytes);
    if (!parsed) {
        return core::MakeError(index + " is not valid: " + parsed.error().message);
    }
    ReadMaps read;
    for (const nexum::assets::CacheEntry& entry : parsed->entries) {
        // Only a converted entry has a result.
        if (entry.resultKind != nexum::assets::CacheResultKind::CellField) {
            continue;
        }
        if (const auto numbers = assets::AttributeGridNumbersOf(entry.result)) {
            read.maps.push_back(*numbers);
        } else {
            read.leftOut.push_back(entry.result);
        }
    }
    std::ranges::sort(read.maps, ComesBefore);
    return read;
}

} // namespace

struct MapList::Shelf {
    nexum::debug::Logger* log = nullptr;
    MapListState state = MapListState::Reading;
    std::vector<assets::AttributeGridNumbers> maps;
    std::string refusal;

    void Refuse(MapListState why, std::string reason) {
        log->Warning(kMapCategory, "the list of maps is empty: " + reason);
        refusal = std::move(reason);
        state = why;
    }

    void SayLeftOut(const std::vector<std::string>& leftOut) const {
        if (leftOut.empty()) {
            return;
        }
        log->Warning(kMapCategory,
                     "the list of maps leaves out " + Counted(leftOut.size(), "cell grid", "cell grids") +
                         " of " + std::string(nexum::assets::kCacheIndexName) + ", because " +
                         (leftOut.size() == 1 ? "its path is not the one of a map: "
                                              : "their paths are not the ones of maps, such as ") +
                         leftOut.front());
    }

    // Takes what the worker read, on the main thread.
    void Take(core::Result<ReadMaps> read) {
        if (!read) {
            Refuse(MapListState::Refused, std::move(read.error().message));
            return;
        }
        SayLeftOut(read->leftOut);
        if (read->maps.empty()) {
            Refuse(MapListState::NoMaps,
                   std::string(nexum::assets::kCacheIndexName) + " has no attribute grid of a map");
            return;
        }
        log->Info(kMapCategory, "the list of maps has " + Counted(read->maps.size(), "map", "maps") +
                                    ", read from " + std::string(nexum::assets::kCacheIndexName));
        maps = std::move(read->maps);
        state = MapListState::Listed;
    }
};

MapList::MapList(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache, nexum::debug::Logger& log)
    : m_shelf(std::make_shared<Shelf>()) {
    m_shelf->log = &log;
    if (cache == nullptr) {
        m_shelf->Refuse(MapListState::NoCache, "no cache is open");
        return;
    }
    auto submitted = jobs.Submit(std::make_unique<CacheReading<Shelf, ReadMaps>>(
        *cache, m_shelf, ReadMapsOfIndex,
        [](Shelf& shelf, core::Result<ReadMaps> read) { shelf.Take(std::move(read)); }));
    if (!submitted) {
        m_shelf->Refuse(MapListState::Refused, "could not start reading " +
                                                   std::string(nexum::assets::kCacheIndexName) + ": " +
                                                   submitted.error().message);
    }
}

MapList::~MapList() = default;

MapListState MapList::State() const noexcept {
    return m_shelf->state;
}

std::span<const assets::AttributeGridNumbers> MapList::Maps() const noexcept {
    return m_shelf->maps;
}

const std::string& MapList::Refusal() const noexcept {
    return m_shelf->refusal;
}

} // namespace mu::maptool
