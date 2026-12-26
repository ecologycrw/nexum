#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"

#include <algorithm>
#include <iterator>
#include <optional>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

// Where a request for `cells` ends if `walk` is its answer: the index of the last cell of the walk. A path
// that passes twice by the cell ends the second time.
[[nodiscard]] std::optional<std::size_t> EndOfAnswer(std::span<const GridCell> cells,
                                                     const ServerWalk& walk) noexcept {
    if (cells.front() != walk.from) {
        return std::nullopt;
    }
    const auto last = std::find(cells.rbegin(), cells.rend(), walk.to);
    if (last == cells.rend()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(std::distance(last, cells.rend())) - 1;
}

} // namespace

PredictedWalk::PredictedWalk(GridCell cell, const StepLengths& lengths, const PredictionLimits& limits)
    : m_limits(limits), m_lengths(lengths), m_walk(cell, lengths, limits.mostPathCells),
      m_requests(limits.mostWaiting), m_cells(limits.mostWaiting * limits.mostRequestCells),
      m_confirmed(cell) {
    NEXUM_ASSERT(limits.AreComplete());
}

AskOutcome PredictedWalk::Ask(std::span<const GridCell> cells) noexcept {
    if (!MayAsk()) {
        return AskOutcome::TooManyWaiting;
    }
    if (cells.size() > m_limits.mostRequestCells) {
        return AskOutcome::TooLong;
    }
    if (m_walk.Follow(cells) != FollowOutcome::Following) {
        return AskOutcome::PathRefused;
    }
    const std::size_t place = PlaceOf(m_waiting);
    m_requests[place] = {.cellCount = cells.size(), .askedAt = m_tick};
    std::ranges::copy(cells, CellsAt(place).begin());
    m_serverWay = 0;
    ++m_waiting;
    ++m_counts.asked;
    return AskOutcome::Asked;
}

AskOutcome PredictedWalk::Repeat(std::span<const GridCell> cells) noexcept {
    if (cells.size() > m_limits.mostRequestCells) {
        return AskOutcome::TooLong;
    }
    if (cells.size() < 2) {
        return AskOutcome::PathRefused;
    }
    if (!MayAsk()) {
        // There was room in the other run, so there they had already given up.
        GiveUpOnAll();
    }
    m_walk.SkipTo(cells.front());
    return Ask(cells);
}

AnswerOutcome PredictedWalk::Answer(const ServerWalk& walk) noexcept {
    for (std::size_t before = 0; before < m_waiting; ++before) {
        const std::span<GridCell> cells = CellsAt(PlaceOf(before));
        const std::optional<std::size_t> end = EndOfAnswer(cells, walk);
        if (!end) {
            continue;
        }
        // Only the last request is the path they are on.
        const bool isLast = before + 1 == m_waiting;
        if (isLast) {
            m_serverWay = WayToLastStep(cells.first(*end + 1));
        }
        const bool isShortened = isLast && *end + 1 < cells.size();
        if (isShortened) {
            EndAt(cells, *end);
        }
        m_confirmed = walk.to;
        m_counts.unanswered += static_cast<std::uint32_t>(before);
        ++(isShortened ? m_counts.shortened : m_counts.confirmed);
        Drop(before + 1);
        return isShortened ? AnswerOutcome::Shortened : AnswerOutcome::Confirmed;
    }
    return AnswerOutcome::Unasked;
}

void PredictedWalk::Obey(const ServerWalk& walk, std::span<const GridCell> path) noexcept {
    Overrule();
    // Whoever is already on the first cell walks on without a jump.
    if (m_walk.Cell() != walk.from) {
        m_walk.Place(walk.from);
    }
    const bool arrives = !path.empty() && path.back() == walk.to;
    if (!arrives || m_walk.Follow(path) != FollowOutcome::Following) {
        m_walk.Place(walk.to);
    }
    m_confirmed = walk.to;
}

void PredictedWalk::Place(GridCell cell) noexcept {
    Overrule();
    m_walk.Place(cell);
    m_confirmed = cell;
}

void PredictedWalk::Stop() noexcept {
    m_walk.Stop();
    DropAll();
}

TickOutcome PredictedWalk::Advance(std::uint32_t distance) noexcept {
    // The first one is the one that waits the longest.
    const bool waitedTooLong =
        m_waiting > 0 && m_tick - m_requests[m_first].askedAt >= m_limits.mostTicksWaiting;
    if (waitedTooLong) {
        GiveUpOnAll();
        m_walk.Place(m_confirmed);
    }
    m_walk.Advance(distance);
    m_serverWay -= std::min<std::uint64_t>(m_serverWay, distance);
    ++m_tick;
    return waitedTooLong ? TickOutcome::GaveUp : TickOutcome::Walked;
}

std::span<GridCell> PredictedWalk::CellsAt(std::size_t place) noexcept {
    return std::span(m_cells).subspan(place * m_limits.mostRequestCells, m_requests[place].cellCount);
}

void PredictedWalk::Drop(std::size_t count) noexcept {
    m_first = PlaceOf(count);
    m_waiting -= count;
}

void PredictedWalk::DropAll() noexcept {
    Drop(m_waiting);
    m_serverWay = 0;
}

std::uint64_t PredictedWalk::WayToLastStep(std::span<const GridCell> cells) const noexcept {
    std::uint64_t way = 0;
    for (std::size_t index = 1; index + 1 < cells.size(); ++index) {
        const GridCell from = cells[index - 1];
        const GridCell to = cells[index];
        way += m_lengths.Of({.x = to.x - from.x, .y = to.y - from.y});
    }
    return way;
}

void PredictedWalk::GiveUpOnAll() noexcept {
    m_counts.unanswered += static_cast<std::uint32_t>(m_waiting);
    DropAll();
}

void PredictedWalk::Overrule() noexcept {
    m_counts.corrected += static_cast<std::uint32_t>(m_waiting);
    DropAll();
}

void PredictedWalk::EndAt(std::span<GridCell> cells, std::size_t end) noexcept {
    const std::size_t now = cells.size() - 1 - m_walk.CellsAhead().size();
    const std::size_t first = std::min(now, end);
    const std::span<GridCell> way = cells.subspan(first, std::max(now, end) - first + 1);
    if (end < now) {
        // They walk back by the cells they came from.
        std::ranges::reverse(way);
    }
    if (m_walk.Follow(way) != FollowOutcome::Following) {
        // There is no step between the two: the end is the cell where they are.
        m_walk.Stop();
    }
}

} // namespace nexum::gridrpg
