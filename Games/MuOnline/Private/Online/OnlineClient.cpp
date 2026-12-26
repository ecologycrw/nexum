#include "Mu/Online/OnlineClient.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <variant>

#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"

namespace mu::online {

using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using world::GridCellOf;

namespace {

constexpr nexum::debug::LogCategory kOnline{"online"};

// The room of the events that wait for the next tick. The first entry brings 15 to 20 messages (section 6.12
// of the protocol spec), and a list of NPCs gives one event for each; past the room, the queue grows instead
// of dropping an event.
constexpr std::size_t kEventRoom = 1024;

} // namespace

OnlineClient::OnlineClient(ServerAdapter& server, nexum::debug::Logger& log, std::optional<Seconds> stay)
    : m_server(&server), m_log(&log), m_events(kEventRoom), m_view(log),
      m_otherWalks(world::kReservedObjects), m_stay(stay) {}

void OnlineClient::Start(Seconds now) {
    m_server->Start(now);
}

void OnlineClient::TakeEvents(Seconds now) {
    m_server->TakeEvents(now, m_events);
    if (!m_enteredWorld && m_server->Status().state == ServerState::InWorld) {
        m_enteredWorld = now;
    }
}

void OnlineClient::AdvanceClock(Seconds now) {
    m_server->AdvanceClock(now);
}

void OnlineClient::SetMapOfHero(nexum::gridrpg::AttributeGrid cells) {
    if (!NeedsMapOfHero()) {
        return;
    }
    m_ground.emplace(std::move(cells));
    m_mapOfGround = m_view.HeroState().map;
    // An order may come before the end of the next tick, and it goes around whoever is already in view.
    MarkPeople();
}

OrderOutcome OnlineClient::OrderWalk(GridCell target) noexcept {
    const OrderOutcome outcome = CheckOrder();
    if (m_heroWalk && outcome == OrderOutcome::Taken) {
        m_heroWalk->GoTo(target);
    }
    return outcome;
}

OrderOutcome OnlineClient::CheckOrder() const noexcept {
    if (!m_heroWalk || m_server->Status().state != ServerState::InWorld) {
        return OrderOutcome::NotInWorld;
    }
    if (!m_server->TakesOrders()) {
        return OrderOutcome::ServerTakesNone;
    }
    if (!m_ground) {
        return OrderOutcome::NoMap;
    }
    return OrderOutcome::Taken;
}

// The order of the tick of docs/ARCHITECTURE.md.
void OnlineClient::Tick(Seconds now) {
    ApplyEvents();
    RepeatCommands();
    GiveCommands(now);
    AdvanceWalks();
    MarkPeople();
    EndTick(now);
}

void OnlineClient::ApplyEvents() {
    const session::SessionEpoch current = m_server->CurrentEpoch();
    std::uint64_t dropped = 0;
    m_tick.events += m_events.Drain(
        [this, current, &dropped](session::SessionEpoch epoch, const world::WorldEvent& event) {
            if (epoch < current) {
                ++dropped;
                return;
            }
            m_view.Apply(event);
            FollowEvent(event);
        });
    if (dropped > 0) {
        m_droppedEvents += dropped;
        nexum::debug::LogLine line;
        line.Append("the tick dropped ")
            .AppendNumber(dropped)
            .Append(dropped == 1 ? " event" : " events")
            .Append(" of an epoch older than ")
            .AppendNumber(current.value);
        m_log->Info(kOnline, line.View());
    }
}

// What each message says: a walk of the hero is the answer to a request, or one that nobody asked for, and
// one of somebody else is always the second; a correction puts them on a cell at once; and whoever comes into
// view brings where they are and, when they walk, where to (sections 8 and 8.2 of the protocol spec).
void OnlineClient::FollowEvent(const world::WorldEvent& event) {
    if (const auto* const loaded = std::get_if<world::HeroLoaded>(&event)) {
        m_heroWalk.emplace(GridCellOf(loaded->position));
        m_isHeroOnMap = false;
        m_correctionsOfHero = 0;
        m_requestsNotSent = 0;
        // Their object may have come before their data.
        m_otherWalks.Leave(loaded->id);
        if (m_mapOfGround != loaded->map) {
            m_ground.reset();
        }
    } else if (const auto* const walked = std::get_if<world::ObjectStartedWalking>(&event)) {
        FollowWalk(walked->id, {.from = GridCellOf(walked->source), .to = GridCellOf(walked->target)});
    } else if (const auto* const corrected = std::get_if<world::PositionCorrected>(&event)) {
        if (HeroWalkOf(corrected->id) != nullptr) {
            ++m_correctionsOfHero;
        }
        FollowPlace(corrected->id, GridCellOf(corrected->position));
    } else if (const auto* const entered = std::get_if<world::ObjectEntered>(&event)) {
        if (HeroWalkOf(entered->id) != nullptr) {
            m_isHeroOnMap = true;
        }
        if (entered->position == entered->target) {
            FollowPlace(entered->id, GridCellOf(entered->position));
        } else {
            FollowWalk(entered->id,
                       {.from = GridCellOf(entered->position), .to = GridCellOf(entered->target)});
        }
    } else if (const auto* const left = std::get_if<world::ObjectLeft>(&event)) {
        m_otherWalks.Leave(left->id);
    }
}

void OnlineClient::FollowWalk(world::ObjectId id, const nexum::gridrpg::ServerWalk& told) {
    if (rules::HeroWalk* const hero = HeroWalkOf(id)) {
        hero->Obey(told, Ground());
    } else if (m_view.Find(id) != nullptr) {
        m_otherWalks.Obey(id, told, Ground());
    }
}

void OnlineClient::FollowPlace(world::ObjectId id, GridCell cell) {
    if (rules::HeroWalk* const hero = HeroWalkOf(id)) {
        hero->Place(cell);
    } else if (m_view.Find(id) != nullptr) {
        m_otherWalks.Place(id, cell);
    }
}

rules::HeroWalk* OnlineClient::HeroWalkOf(world::ObjectId id) noexcept {
    return m_heroWalk && id == m_view.HeroState().id ? &*m_heroWalk : nullptr;
}

const nexum::gridrpg::GridWalk* OnlineClient::WalkOf(world::ObjectId id) const noexcept {
    return m_heroWalk && id == m_view.HeroState().id ? &m_heroWalk->Walk() : m_otherWalks.WalkOf(id);
}

void OnlineClient::RepeatCommands() {
    while (const auto walk = m_server->TakeCommand()) {
        ++m_tick.commands;
        if (m_heroWalk) {
            std::array<GridCell, world::WalkCommand::kMostCells> room{};
            m_heroWalk->Repeat(walk->CellsIn(room));
        }
    }
}

void OnlineClient::GiveCommands(Seconds now) {
    if (!m_heroWalk) {
        return;
    }
    rules::HeroWalk& hero = *m_heroWalk;
    if (m_server->Status().state != ServerState::InWorld) {
        // The session is over, and nobody will answer.
        hero.Stop();
        return;
    }
    if (!m_isHeroOnMap) {
        return;
    }
    const std::span<const GridCell> request = hero.NextRequest(Ground());
    if (!request.empty() && !SendWalk(request, now)) {
        // The hero did not take a step of it yet.
        ++m_requestsNotSent;
        hero.Stop();
    }
}

bool OnlineClient::SendWalk(std::span<const GridCell> cells, Seconds now) {
    const auto command = world::WalkCommand::Through(cells);
    if (!command) {
        m_log->Error(kOnline, "the walk did not leave: " + command.error().message);
        return false;
    }
    if (!m_server->Walk(*command, now)) {
        return false;
    }
    ++m_tick.commands;
    return true;
}

void OnlineClient::AdvanceWalks() noexcept {
    m_otherWalks.Advance();
    if (!m_heroWalk || m_heroWalk->Advance() != nexum::gridrpg::TickOutcome::GaveUp) {
        return;
    }
    // The server said this cell, so neither number is below 0.
    const GridCell cell = m_heroWalk->Walk().Cell();
    nexum::debug::LogLine line;
    line.Append("the server did not answer a walk in time: the hero is back at (")
        .AppendNumber(static_cast<std::uint64_t>(cell.x))
        .Append(", ")
        .AppendNumber(static_cast<std::uint64_t>(cell.y))
        .Append("), the last cell that it confirmed");
    m_log->Warning(kOnline, line.View());
}

// For now, every object in view is an obstacle, also a trap and whoever died (TD-0081).
void OnlineClient::MarkPeople() noexcept {
    if (!m_ground) {
        return;
    }
    m_ground->people.Clear();
    m_otherWalks.MarkOn(m_ground->people);
}

void OnlineClient::EndTick(Seconds now) {
    const TickCounts counts = std::exchange(m_tick, TickCounts{});
    if (counts != TickCounts{}) {
        m_server->TickEnded(m_view, counts, now);
    }
}

OnlineStatus OnlineClient::Status(Seconds now) const noexcept {
    switch (m_server->Status().state) {
    case ServerState::Failed:
        return OnlineStatus::Failed;
    case ServerState::Ended:
        return OnlineStatus::ServerEnded;
    case ServerState::Connecting:
    case ServerState::InWorld:
        break;
    }
    if (m_stay && m_enteredWorld && now - *m_enteredWorld >= *m_stay) {
        return OnlineStatus::StayedLongEnough;
    }
    return OnlineStatus::Running;
}

std::string OnlineClient::Summary(Seconds now) const {
    const std::string server = m_server->Summary(now);
    if (!m_enteredWorld) {
        return "the session ends: never in the world, " + server;
    }
    const double inWorld = std::max(0.0, (now - *m_enteredWorld).count());
    return "the session ends: " + std::to_string(static_cast<std::uint64_t>(inWorld)) + " s in the world, " +
           server + ", objects in view: " + std::to_string(m_view.Objects().size());
}

std::string OnlineClient::WalkSummary() const {
    if (!m_heroWalk) {
        return {};
    }
    const nexum::gridrpg::RequestCounts& counts = m_heroWalk->Counts();
    const std::uint32_t sent = counts.asked - m_requestsNotSent;
    const std::uint32_t ended = counts.confirmed + counts.shortened + counts.corrected + counts.unanswered;
    return "the walk of the hero: cells walked: " + std::to_string(m_heroWalk->Walk().StepsBegun()) +
           ", requests sent: " + std::to_string(sent) + ", confirmed: " + std::to_string(counts.confirmed) +
           ", shortened: " + std::to_string(counts.shortened) +
           ", corrected: " + std::to_string(counts.corrected) +
           ", unanswered: " + std::to_string(counts.unanswered) +
           ", still waiting: " + std::to_string(sent - ended) +
           ", corrections of the position: " + std::to_string(m_correctionsOfHero);
}

} // namespace mu::online
