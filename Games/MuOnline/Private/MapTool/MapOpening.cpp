#include "Mu/MapTool/MapOpening.hpp"

#include <cstddef>
#include <memory>
#include <string>
#include <utility>

#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Result.hpp"

#include "../CacheReading.hpp"
#include "MapLog.hpp"

namespace mu::maptool {

namespace core = nexum::core;
using nexum::gridrpg::AttributeGrid;

namespace {

// The largest file of a cell grid: its header and one byte for each cell of the largest grid.
constexpr std::size_t kLargestGridFile =
    nexum::assets::kCellFieldHeaderSize +
    (std::size_t{nexum::assets::kLargestCellFieldSide} * nexum::assets::kLargestCellFieldSide);

// What a worker read of a map.
struct ReadMap {
    AttributeGrid grid;
    LayerCounts counts;
};

// The work of the worker: reads the map and checks it, counts its cells and makes the grid of the kit with
// them.
[[nodiscard]] core::Result<ReadMap> ReadMapOfCache(const nexum::assets::Vfs& cache, const std::string& path) {
    const auto bytes = cache.Read(path, kLargestGridFile);
    if (!bytes) {
        return core::MakeError("could not read the map " + path + ": " + bytes.error().message);
    }
    auto field = nexum::assets::ParseCellField(*bytes);
    if (!field) {
        return core::MakeError("the map " + path + " is not valid: " + field.error().message);
    }
    const LayerCounts counts = CountLayers(field->cells);
    // The grid keeps the cells of the field, without a copy of them.
    auto grid = AttributeGrid::FromValues(field->columns, field->rows, std::move(field->cells));
    if (!grid) {
        return core::MakeError(std::move(grid.error().message));
    }
    return ReadMap{.grid = std::move(*grid), .counts = counts};
}

void Refuse(AskedMap& asked, std::string reason, nexum::debug::Logger& log) {
    log.Warning(kMapCategory, "no map is open: " + reason);
    asked.refusal = std::move(reason);
    asked.state = AskedMapState::Refused;
}

// Takes what the worker read, on the main thread.
void Take(AskedMap& asked, core::Result<ReadMap> read, nexum::debug::Logger& log) {
    if (!read) {
        Refuse(asked, std::move(read.error().message), log);
        return;
    }
    log.Info(kMapCategory, "the map " +
                               assets::AttributeGridCacheName(asked.numbers.folder, asked.numbers.grid) +
                               " is open, with " + std::to_string(read->grid.Columns()) + " x " +
                               std::to_string(read->grid.Rows()) + " cells");
    asked.grid = std::move(read->grid);
    asked.counts = read->counts;
    asked.state = AskedMapState::Open;
}

} // namespace

MapOpening::MapOpening(nexum::jobs::JobSystem& jobs, const nexum::assets::Vfs* cache,
                       nexum::debug::Logger& log)
    : m_jobs(&jobs), m_cache(cache), m_log(&log), m_asked(std::make_shared<AskedMap>()) {}

MapOpening::~MapOpening() = default;

void MapOpening::Open(assets::AttributeGridNumbers map) {
    ++m_requests;
    const bool there = m_asked->state == AskedMapState::Reading || m_asked->state == AskedMapState::Open;
    if (there && m_asked->numbers == map) {
        return;
    }
    // The map before goes here, with its grid, and the job that may still be reading it has nobody waiting.
    m_asked = std::make_shared<AskedMap>();
    m_asked->state = AskedMapState::Reading;
    m_asked->numbers = map;
    m_asked->opening = ++m_openings;
    if (m_cache == nullptr) {
        Refuse(*m_asked, "no cache is open", *m_log);
        return;
    }
    std::string path = assets::AttributeGridCacheName(map.folder, map.grid);
    auto submitted = m_jobs->Submit(std::make_unique<CacheReading<AskedMap, ReadMap>>(
        *m_cache, m_asked, [path](const nexum::assets::Vfs& cache) { return ReadMapOfCache(cache, path); },
        [log = m_log](AskedMap& asked, core::Result<ReadMap> read) { Take(asked, std::move(read), *log); }));
    if (!submitted) {
        Refuse(*m_asked, "could not start reading the map " + path + ": " + submitted.error().message,
               *m_log);
    }
}

} // namespace mu::maptool
