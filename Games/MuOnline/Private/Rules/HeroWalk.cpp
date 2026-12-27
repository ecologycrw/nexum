#include "Mu/Rules/HeroWalk.hpp"

#include <algorithm>

#include "Mu/Rules/WalkNumbers.hpp"

namespace mu::rules {

using nexum::gridrpg::AnswerOutcome;
using nexum::gridrpg::AskOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::Path;
using nexum::gridrpg::ServerWalk;
using nexum::gridrpg::TickOutcome;
using nexum::gridrpg::WalkPosition;

namespace {

// Whether whoever is there may turn: in the second half of a step. In the first one, the server may not have
// made the step yet. It takes the cell of the request for its own then, and begins the new path without
// waiting for the time of the step, so it gets ahead, and corrects the next turn. The hero only turns at the
// end of the step anyway, so nobody sees the wait. The half is a rule of the Nexum: it leaves the server
// 160 ms, and more in a step by the corner.
[[nodiscard]] bool MayTurnAt(const WalkPosition& position) noexcept {
    return position.walked >= position.length / 2;
}

} // namespace

HeroWalk::HeroWalk(GridCell cell) : m_prediction(cell, kStepLengths, kPredictionLimits) {
    m_path.reserve(kPredictionLimits.mostPathCells);
}

void HeroWalk::GoTo(GridCell target) noexcept {
    EndOrder();
    m_target = target;
}

std::span<const GridCell> HeroWalk::NextRequest(WalkGround* ground) noexcept {
    // Only a new order in the middle of a path turns the hero before the server answers.
    const bool isTurning = !m_hasAsked && Walk().IsWalking();
    const bool mayGo =
        isTurning ? m_prediction.MayAsk() && MayTurnAt(Walk().Position()) : m_prediction.IsSettled();
    if (!m_target || !mayGo || (CellsToAsk().empty() && !FindPath(ground))) {
        return {};
    }
    const std::size_t cellCount = std::min(m_path.size() - m_nextStart, kMostRequestSteps + 1);
    const std::span<const GridCell> request = std::span(m_path).subspan(m_nextStart, cellCount);
    if (m_prediction.Ask(request) != AskOutcome::Asked) {
        EndOrder();
        return {};
    }
    m_hasAsked = true;
    m_nextStart += cellCount - 1;
    return request;
}

void HeroWalk::Repeat(std::span<const GridCell> request) noexcept {
    EndOrder();
    // Nothing refuses it: the room is the one of the longest command, and the cells are of a walk.
    static_cast<void>(m_prediction.Repeat(request));
}

void HeroWalk::Obey(const ServerWalk& walk, WalkGround* ground) noexcept {
    switch (m_prediction.Answer(walk)) {
    case AnswerOutcome::Confirmed:
        return;
    case AnswerOutcome::Shortened:
        break;
    case AnswerOutcome::Unasked: {
        const Path path = ground != nullptr ? FindWholePath(*ground, walk.from, walk.to) : Path{};
        m_prediction.Obey(walk, path.cells);
        break;
    }
    }
    EndAskedOrder();
}

void HeroWalk::Place(GridCell cell) noexcept {
    m_prediction.Place(cell);
    EndAskedOrder();
}

void HeroWalk::Stop() noexcept {
    m_prediction.Stop();
    EndOrder();
}

TickOutcome HeroWalk::Advance() noexcept {
    const TickOutcome outcome = m_prediction.Advance(kWalkedPerTick);
    if (outcome == TickOutcome::GaveUp) {
        EndAskedOrder();
    }
    return outcome;
}

std::span<const GridCell> HeroWalk::CellsToAsk() const noexcept {
    return m_path.empty() ? std::span<const GridCell>() : std::span(m_path).subspan(m_nextStart + 1);
}

bool HeroWalk::FindPath(WalkGround* ground) noexcept {
    const Path path = ground != nullptr ? FindClickPath(*ground, Walk().Cell(), *m_target) : Path{};
    if (path.cells.empty()) {
        // On the way of an older order, there may be a path from the next cell. Whoever stands has none.
        if (m_prediction.IsSettled()) {
            EndOrder();
        }
        return false;
    }
    // It fits in the reserved room: a path has no more cells than its search examined.
    m_path.assign(path.cells.begin(), path.cells.end());
    m_nextStart = 0;
    return true;
}

void HeroWalk::EndOrder() noexcept {
    m_target.reset();
    m_hasAsked = false;
    m_path.clear();
    m_nextStart = 0;
}

void HeroWalk::EndAskedOrder() noexcept {
    if (m_hasAsked) {
        EndOrder();
    }
}

} // namespace mu::rules
