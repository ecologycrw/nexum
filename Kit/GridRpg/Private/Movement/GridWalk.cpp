#include "Nexum/GridRpg/Movement/GridWalk.hpp"

#include <algorithm>
#include <cstdlib>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

[[nodiscard]] WalkPosition StandingOn(GridCell cell) noexcept {
    return {.from = cell, .to = cell};
}

[[nodiscard]] bool AreNeighbors(GridCell from, GridCell to) noexcept {
    const std::int64_t columns = std::abs(std::int64_t{to.x} - from.x);
    const std::int64_t rows = std::abs(std::int64_t{to.y} - from.y);
    return std::max(columns, rows) == 1;
}

[[nodiscard]] core::Vec2 PointOf(const WalkPosition& position) noexcept {
    const core::Vec2 from{position.from.x, position.from.y};
    const core::Vec2 to{position.to.x, position.to.y};
    const auto part = static_cast<float>(static_cast<double>(position.walked) / position.length);
    return from + ((to - from) * part);
}

} // namespace

core::Vec2 PointBetweenTicks(const WalkPosition& before, const WalkPosition& now, float alpha) noexcept {
    const core::Vec2 start = PointOf(before);
    return start + ((PointOf(now) - start) * alpha);
}

GridWalk::GridWalk(GridCell cell, const StepLengths& lengths, std::size_t mostCells)
    : m_lengths(lengths), m_cells(mostCells), m_now(StandingOn(cell)), m_before(m_now) {
    NEXUM_ASSERT(lengths.AreComplete());
}

void GridWalk::Place(GridCell cell) noexcept {
    Stop();
    m_now = StandingOn(cell);
    m_before = m_now;
    m_leftover = 0;
    m_direction.reset();
}

void GridWalk::SkipTo(GridCell cell) noexcept {
    if (Cell() == cell) {
        return;
    }
    const std::span<const GridCell> ahead = CellsAhead();
    if (std::ranges::find(ahead, cell) == ahead.end()) {
        Place(cell);
        return;
    }
    while (Cell() != cell) {
        BeginNextStep();
    }
}

FollowOutcome GridWalk::Follow(std::span<const GridCell> cells) noexcept {
    if (cells.size() < 2) {
        return FollowOutcome::NoStep;
    }
    if (cells.size() > m_cells.size()) {
        return FollowOutcome::TooLong;
    }
    if (cells.front() != Cell()) {
        return FollowOutcome::OtherOrigin;
    }
    for (std::size_t index = 1; index < cells.size(); ++index) {
        if (!AreNeighbors(cells[index - 1], cells[index])) {
            return FollowOutcome::BrokenPath;
        }
    }
    std::ranges::copy(cells, m_cells.begin());
    m_next = 1;
    m_end = cells.size();
    return FollowOutcome::Following;
}

void GridWalk::Stop() noexcept {
    m_next = 0;
    m_end = 0;
}

void GridWalk::Advance(std::uint32_t distance) noexcept {
    m_before = m_now;
    // What this tick still has to walk.
    std::uint64_t left = IsWalking() ? std::uint64_t{m_leftover} + distance : 0;
    while (IsWalking()) {
        if (!IsBetweenCells()) {
            BeginNextStep();
        }
        const std::uint32_t toTheEnd = m_now.length - m_now.walked;
        if (left < toTheEnd) {
            m_now.walked += static_cast<std::uint32_t>(left);
            left = 0;
            break;
        }
        left -= toTheEnd;
        m_now = StandingOn(m_now.to);
    }
    // Never more than this tick had: what came from the one before and was not used again is gone.
    m_leftover = static_cast<std::uint32_t>(std::min<std::uint64_t>(left, distance));
}

void GridWalk::BeginNextStep() noexcept {
    const GridCell from = m_now.to;
    const GridCell to = m_cells[m_next];
    ++m_next;
    // Follow made sure that the two are neighbors.
    const GridStep step{.x = to.x - from.x, .y = to.y - from.y};
    m_now = {.from = from,
             .to = to,
             .walked = 0,
             .length = step.IsDiagonal() ? m_lengths.diagonal : m_lengths.straight};
    m_direction = step;
    ++m_stepsBegun;
}

} // namespace nexum::gridrpg
