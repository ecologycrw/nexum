#include "Mu/Online/OnlineClient.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

#include "Mu/Session/SessionEpoch.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::online {

using nexum::time::Seconds;

namespace {

constexpr nexum::debug::LogCategory kOnline{"online"};

// The room of the events that wait for the next tick. The first entry brings 15 to 20 messages (section 6.12
// of the protocol spec), and a list of NPCs gives one event for each; past the room, the queue grows instead
// of dropping an event.
constexpr std::size_t kEventRoom = 1024;

} // namespace

OnlineClient::OnlineClient(ServerAdapter& server, nexum::debug::Logger& log, std::optional<Seconds> stay)
    : m_server(&server), m_log(&log), m_events(kEventRoom), m_view(log), m_stay(stay) {}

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

void OnlineClient::Tick(Seconds now) {
    ApplyEvents();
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

bool OnlineClient::Walk(const world::WalkCommand& command, Seconds now) {
    if (!m_server->Walk(command, now)) {
        return false;
    }
    ++m_tick.commands;
    return true;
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

} // namespace mu::online
