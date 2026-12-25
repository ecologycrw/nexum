#include "Nexum/GridRpg/Movement/PathFinder.hpp"

#include <algorithm>
#include <cstdlib>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

[[nodiscard]] std::uint64_t Distance(std::int32_t from, std::int32_t to) noexcept {
    return static_cast<std::uint64_t>(std::abs(std::int64_t{to} - from));
}

// What the rules guess that is left from a cell to the target. The largest grid with the largest numbers
// stays far below the largest std::uint64_t.
[[nodiscard]] std::uint64_t Estimate(const PathRules& rules, GridCell from, GridCell target) noexcept {
    const std::uint64_t columns = Distance(from.x, target.x);
    const std::uint64_t rows = Distance(from.y, target.y);
    std::uint64_t diagonals = std::min(columns, rows);
    std::uint64_t straights = std::max(columns, rows) - diagonals;
    if (rules.estimate.cornerCountsAsSide && columns == 1 && rows == 1) {
        diagonals = 0;
        straights = 1;
    }
    const std::uint64_t cost = (straights * rules.straightCost) + (diagonals * rules.diagonalCost);
    return (cost + rules.estimate.added) * rules.estimate.numerator / rules.estimate.denominator;
}

// Whether the path of the query may step on the cell.
[[nodiscard]] bool IsFree(const AttributeGrid& grid, const OccupancyGrid& occupancy, const PathQuery& query,
                          GridCell cell) noexcept {
    return grid.IsWalkable(cell, query.walk) && !(query.occupiedBlocks && occupancy.IsOccupied(cell));
}

} // namespace

PathFinder::PathFinder(GridSize size, const PathRules& rules)
    : m_size(size), m_rules(rules), m_openedOfCell(size.CellCount(), kNone) {
    NEXUM_ASSERT(rules.AreComplete());
    // A cell is opened at most once, so none of the three ever has more than one entry for each cell.
    m_opened.reserve(size.CellCount());
    m_waiting.reserve(size.CellCount());
    m_path.reserve(size.CellCount());
}

Path PathFinder::Find(const AttributeGrid& grid, const OccupancyGrid& occupancy,
                      const PathQuery& query) noexcept {
    if (const std::optional<PathOutcome> refusal = Refuse(grid, occupancy, query)) {
        return {.outcome = *refusal, .cells = {}};
    }
    StartOver();
    Open(query.origin, 0);
    OpenedIndex nearest = 0;
    std::uint64_t leastEstimate = Estimate(m_rules, query.origin, query.target);
    for (std::uint32_t examined = 0; examined < query.mostExamined && !m_waiting.empty(); ++examined) {
        const OpenedIndex current = TakeNext();
        Examine(current);
        const GridCell cell = m_opened[current].cell;
        if (cell == query.target) {
            return PathTo(current, current == 0 ? PathOutcome::AlreadyThere : PathOutcome::Found);
        }
        OpenNeighbors(current, grid, occupancy, query);
        const std::uint64_t estimate = Estimate(m_rules, cell, query.target);
        if (estimate < leastEstimate) {
            leastEstimate = estimate;
            nearest = current;
        }
    }
    if (query.acceptsNearest) {
        return PathTo(nearest, nearest == 0 ? PathOutcome::NothingNearer : PathOutcome::Nearest);
    }
    return {.outcome = m_waiting.empty() ? PathOutcome::Unreachable : PathOutcome::LimitReached, .cells = {}};
}

std::optional<PathOutcome> PathFinder::Refuse(const AttributeGrid& grid, const OccupancyGrid& occupancy,
                                              const PathQuery& query) const noexcept {
    if (grid.Size() != m_size || occupancy.Size() != m_size) {
        return PathOutcome::OtherSize;
    }
    if (!m_size.Contains(query.origin) || !m_size.Contains(query.target)) {
        return PathOutcome::OutsideGrid;
    }
    if (query.origin.x < m_rules.firstOrigin.x || query.origin.y < m_rules.firstOrigin.y) {
        return PathOutcome::OriginRefused;
    }
    if (!query.acceptsNearest && !IsFree(grid, occupancy, query, query.target)) {
        return PathOutcome::TargetBlocked;
    }
    return std::nullopt;
}

PathFinder::OpenedIndex PathFinder::OpenedAt(GridCell cell) const noexcept {
    return m_size.Contains(cell) ? m_openedOfCell[m_size.PlaceOf(cell)] : kNone;
}

bool PathFinder::GoesAfter(const WaitingCell& left, const WaitingCell& right) noexcept {
    return left.priority != right.priority ? left.priority > right.priority : left.opened > right.opened;
}

void PathFinder::StartOver() noexcept {
    for (const OpenedCell& opened : m_opened) {
        m_openedOfCell[m_size.PlaceOf(opened.cell)] = kNone;
    }
    m_opened.clear();
    m_waiting.clear();
    m_path.clear();
}

void PathFinder::Open(GridCell cell, std::uint64_t priority) noexcept {
    const auto index = static_cast<OpenedIndex>(m_opened.size());
    m_openedOfCell[m_size.PlaceOf(cell)] = index;
    m_opened.push_back({.cell = cell});
    m_waiting.push_back({.priority = priority, .opened = index});
    std::ranges::push_heap(m_waiting, GoesAfter);
}

PathFinder::OpenedIndex PathFinder::TakeNext() noexcept {
    std::ranges::pop_heap(m_waiting, GoesAfter);
    const OpenedIndex index = m_waiting.back().opened;
    m_waiting.pop_back();
    return index;
}

void PathFinder::Examine(OpenedIndex index) noexcept {
    OpenedCell& current = m_opened[index];
    for (const GridStep step : m_rules.neighbors) {
        const OpenedIndex neighbor = OpenedAt(current.cell + step);
        if (neighbor == kNone || !m_opened[neighbor].examined) {
            continue;
        }
        const std::uint64_t cost =
            m_opened[neighbor].cost + (step.IsDiagonal() ? m_rules.diagonalCost : m_rules.straightCost);
        // Between equal costs, the first neighbor in the order of the rules stays.
        if (current.before == kNone || cost < current.cost) {
            current.before = neighbor;
            current.cost = cost;
        }
    }
    current.examined = true;
}

void PathFinder::OpenNeighbors(OpenedIndex index, const AttributeGrid& grid, const OccupancyGrid& occupancy,
                               const PathQuery& query) noexcept {
    const GridCell cell = m_opened[index].cell;
    const std::uint64_t cost = m_opened[index].cost;
    for (const GridStep step : m_rules.neighbors) {
        const GridCell neighbor = cell + step;
        if (IsFree(grid, occupancy, query, neighbor) && OpenedAt(neighbor) == kNone) {
            Open(neighbor, cost + Estimate(m_rules, neighbor, query.target));
        }
    }
}

Path PathFinder::PathTo(OpenedIndex last, PathOutcome outcome) noexcept {
    // The origin alone is not a path: nobody would walk.
    if (last == 0) {
        return {.outcome = outcome, .cells = {}};
    }
    for (OpenedIndex index = last; index != kNone; index = m_opened[index].before) {
        m_path.push_back(m_opened[index].cell);
    }
    std::ranges::reverse(m_path);
    return {.outcome = outcome, .cells = m_path};
}

} // namespace nexum::gridrpg
