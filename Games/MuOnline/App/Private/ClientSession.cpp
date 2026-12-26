#include "ClientSession.hpp"

#include <string>
#include <utility>

#include "Mu/Online/LiveServer.hpp"
#include "Mu/Recording/Recorder.hpp"
#include "Nexum/Platform/Terminal.hpp"

#if NEXUM_AUTHORING_ENABLED
#include "RecordingTools.hpp"
#endif

namespace mu::app {

namespace core = nexum::core;
using nexum::platform::AppStatus;
using nexum::time::Seconds;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};

} // namespace

core::Result<std::optional<session::SessionOptions>> ReadSessionOptions(const ClientOptions& options) {
    if (!options.Online()) {
        return std::optional<session::SessionOptions>{};
    }
    auto password = nexum::platform::ReadHiddenLine("Password of the account " + *options.account + ": ");
    if (!password) {
        return core::MakeError("could not read the password: " + password.error().message);
    }
    auto session = MakeSessionOptions(options, std::move(*password));
    if (!session) {
        return tl::unexpected(session.error());
    }
    return std::optional<session::SessionOptions>{std::move(*session)};
}

OnlineParts MakeOnlineParts(const ClientOptions& options, std::optional<session::SessionOptions> session,
                            std::unique_ptr<online::Transport> transport,
                            [[maybe_unused]] RecordingTools* tools, nexum::debug::Logger& log) {
    OnlineParts parts;
    recording::Recorder* recorder = nullptr;
#if NEXUM_AUTHORING_ENABLED
    if (tools != nullptr) {
        // The replay takes the place of the live server, without a transport.
        if (auto replay = tools->MakeReplayServer()) {
            parts.server = std::move(replay);
            parts.client = std::make_unique<online::OnlineClient>(*parts.server, log, std::nullopt);
            return parts;
        }
        recorder = tools->Recorder();
    }
#endif
    if (!session) {
        return parts;
    }
    std::optional<Seconds> stay;
    if (options.worldSeconds) {
        stay = Seconds{static_cast<double>(*options.worldSeconds)};
    }
    parts.transport = std::move(transport);
    parts.server = std::make_unique<online::LiveServer>(std::move(*session), *parts.transport, log, recorder);
    parts.client = std::make_unique<online::OnlineClient>(*parts.server, log, stay);
    return parts;
}

ClientSession::ClientSession(OnlineParts parts, [[maybe_unused]] RecordingTools* tools,
                             nexum::debug::Logger& log) noexcept
    : m_log(&log),
#if NEXUM_AUTHORING_ENABLED
      m_tools(tools),
#endif
      m_parts(std::move(parts)) {
}

void ClientSession::Start(Seconds now) {
    if (m_parts.client) {
        m_parts.client->Start(now);
    }
}

AppStatus ClientSession::Check(Seconds now) const {
    if (!IsRunning()) {
        return AppStatus::Continue;
    }
    switch (m_parts.client->Status(now)) {
    case online::OnlineStatus::Running:
        return AppStatus::Continue;
    case online::OnlineStatus::StayedLongEnough:
        m_log->Info(kClient, "stayed in the world as long as --world-seconds asked");
        return AppStatus::Success;
    case online::OnlineStatus::ServerEnded:
        m_log->Info(kClient, "the server ended the session");
        return AppStatus::Success;
    case online::OnlineStatus::Failed:
        return AppStatus::Failure;
    }
    return AppStatus::Continue;
}

AppStatus ClientSession::End(AppStatus status, Seconds now) {
    if (!IsRunning()) {
        return m_failed ? AppStatus::Failure : status;
    }
    m_ended = true;
    // The messages that came after the last tick get their tick, without an order of the player, so the
    // view, and the recording, end with every message that came (Mu/Recording/Recorder.hpp, Finish). In a
    // replay, the tick has its commands too, or it would not be the one of the recording.
    m_parts.client->ApplyEvents();
    m_parts.client->RepeatCommands();
    m_parts.client->EndTick(now);
    // Those events may be the ones that a replay finds different from its recording, after the Check of the
    // last frame, so the state is asked again. The server already said why.
    if (m_parts.client->Status(now) == online::OnlineStatus::Failed) {
        status = AppStatus::Failure;
    }
#if NEXUM_AUTHORING_ENABLED
    if (m_tools != nullptr && !m_tools->EndSession(*m_parts.client, now)) {
        status = AppStatus::Failure;
    }
#endif
    m_log->Info(kClient, m_parts.client->Summary(now));
    if (const std::string walk = m_parts.client->WalkSummary(); !walk.empty()) {
        m_log->Info(kClient, walk);
    }
    m_failed = status == AppStatus::Failure;
    return status;
}

} // namespace mu::app
