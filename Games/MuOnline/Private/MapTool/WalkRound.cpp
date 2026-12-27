#include "Mu/MapTool/WalkRound.hpp"

#include <cstdint>
#include <optional>

#include "MapLog.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

using nexum::debug::LogLine;
using nexum::gridrpg::GridCell;
using online::OrderOutcome;

namespace {

// Neither number is below 0: a point comes from the command line, and the cell of the character is on its map
// or is one that the server said.
void AppendCell(LogLine& line, GridCell cell) noexcept {
    line.Append("(")
        .AppendNumber(static_cast<std::uint64_t>(cell.x))
        .Append(", ")
        .AppendNumber(static_cast<std::uint64_t>(cell.y))
        .Append(")");
}

} // namespace

WalkRound::WalkRound(online::OnlineClient& client, std::span<const GridCell> points,
                     nexum::debug::Logger& log)
    : m_client(&client), m_log(&log) {
    NEXUM_ASSERT(!points.empty());
    m_points.reserve(points.size());
    for (const GridCell cell : points) {
        m_points.push_back({.cell = cell});
    }
}

void WalkRound::Follow() noexcept {
    const rules::HeroWalk* const hero = m_client->WalkOfHero();
    if (hero == nullptr || m_client->CheckOrder() != OrderOutcome::Taken) {
        return;
    }
    if (const std::optional<GridCell>& target = hero->Target()) {
        if (*target != m_points[m_next].cell) {
            m_isOrdered = false;
        }
        return;
    }
    // The server may have ended the order with the character still on its way to somewhere else.
    if (hero->Walk().IsWalking()) {
        return;
    }
    if (m_isOrdered) {
        EndOrder(m_points[m_next], hero->Walk().Cell());
        m_next = (m_next + 1) % m_points.size();
    }
    m_isOrdered = m_client->OrderWalk(m_points[m_next].cell) == OrderOutcome::Taken;
}

void WalkRound::EndOrder(Point& point, GridCell cell) noexcept {
    const bool wasMissed = point.wasMissed;
    point.wasMissed = point.cell != cell;
    if (!point.wasMissed || wasMissed) {
        return;
    }
    LogLine line;
    line.Append("the character did not reach the point ");
    AppendCell(line, point.cell);
    line.Append(" of its round and stopped at ");
    AppendCell(line, cell);
    line.Append(": the round goes on");
    m_log->Warning(kMapCategory, line.View());
}

} // namespace mu::maptool
