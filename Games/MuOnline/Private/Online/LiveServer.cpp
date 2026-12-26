#include "Mu/Online/LiveServer.hpp"

#include <cstddef>
#include <span>
#include <string>
#include <utility>

#include "Mu/Translate/WalkMessage.hpp"

namespace mu::online {

using nexum::time::Seconds;

namespace {

constexpr nexum::debug::LogCategory kOnline{"online"};

} // namespace

LiveServer::LiveServer(session::SessionOptions options, Transport& transport, nexum::debug::Logger& log,
                       recording::Recorder* recorder)
    : m_transport(&transport), m_log(&log), m_recorder(recorder),
      m_session(std::move(options), transport, log) {}

void LiveServer::Start(Seconds now) {
    m_started = true;
    m_session.Start(now);
}

void LiveServer::TakeEvents(Seconds now, world::EventQueue& events) {
    m_transport->Deliver(m_session, now);
    if (m_session.WaitsForMap()) {
        EnterWorld(now);
    }
    if (!m_translator) {
        return;
    }
    if (m_recorder != nullptr) {
        m_recorder->NoteEpoch(now, m_session.Epoch());
    }
    m_session.TakeWorldMessages(
        [this, &events, now](session::SessionEpoch epoch, std::span<const std::byte> message) {
            if (m_recorder != nullptr) {
                m_recorder->NoteMessage(now, epoch, message);
            }
            m_translator->Translate(epoch, message, events);
        });
}

// There is no map to load yet, so the map is ready as soon as the data of the character came (TD-0033, M3).
void LiveServer::EnterWorld(Seconds now) {
    if (auto finished = m_session.FinishLoading(); !finished) {
        m_log->Error(kOnline, finished.error().message);
        return;
    }
    const world::ObjectId hero{m_session.PlayerId()};
    m_translator.emplace(hero, *m_log);
    if (m_recorder != nullptr) {
        m_recorder->EnterWorld(now, m_session.Epoch(), hero);
    }
}

void LiveServer::AdvanceClock(Seconds now) {
    m_session.AdvanceClock(now);
}

bool LiveServer::Walk(const world::WalkCommand& command, Seconds now) {
    translate::WalkMessage message{};
    const auto packet = translate::WriteWalk(command, message);
    if (!packet) {
        m_log->Error(kOnline, "the walk did not leave: " + packet.error().message);
        return false;
    }
    if (!m_session.SendWorldMessage(*packet)) {
        return false;
    }
    if (m_recorder != nullptr) {
        m_recorder->NoteWalk(now, command);
    }
    return true;
}

void LiveServer::TickEnded(const world::WorldView& view, const TickCounts& counts, Seconds now) {
    // The recorder counted the commands itself, as they left.
    if (m_recorder != nullptr) {
        m_recorder->NoteTick(view, counts.events, now);
    }
}

ServerStatus LiveServer::Status() const noexcept {
    if (m_started && m_session.State() == session::SessionState::Disconnected) {
        return ServerStatus{.state = ServerState::Failed, .reason = m_session.Failure()};
    }
    if (m_session.State() == session::SessionState::InWorld) {
        return ServerStatus{.state = ServerState::InWorld, .reason = {}};
    }
    return ServerStatus{};
}

std::string LiveServer::Summary(Seconds /*now*/) const {
    return "pings sent: " + std::to_string(m_session.PingsSent());
}

} // namespace mu::online
