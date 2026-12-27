#pragma once

// The session of MuClient with a server, the same whatever its window shows: the foundation screen
// (FoundationApp.hpp) or, in the development build, the map tool (MapApp.hpp). It is the live server of
// --connect, whose password is typed in the terminal, with the recording of --record, or the replay of
// --replay. The window gives it the steps of its frame, through its client (Mu/Online/OnlineClient.hpp), and
// here are its start and its end, with the answer to the program, the recording and the summary in the log.

#include <memory>
#include <optional>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Online/Transport.hpp"
#include "Mu/Session/Session.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::app {

// The recording and the replay of the development build (RecordingTools.hpp). The player build has no
// tools, and the session always gets null there.
class RecordingTools;

// Asks for the password in the terminal when the command line goes to the world, and gives the options of the
// session with it; without --connect, asks nothing and gives nothing. The password never comes from the
// command line, and neither the log nor an error has it (CA-12 of slice 1). It waits for the person, so it
// is called before the window opens.
[[nodiscard]] nexum::core::Result<std::optional<session::SessionOptions>>
ReadSessionOptions(const ClientOptions& options);

// The way to the world, when the command line asks for it (specs/0001-rede-ate-o-mundo/spec.md): the
// transport of the network, the server behind its contract (ADR 0035) and the client that uses it, in the
// order they start; they stop in the reverse order. All are empty without a session, and the replay has no
// transport.
struct OnlineParts {
    std::unique_ptr<online::Transport> transport;
    std::unique_ptr<online::ServerAdapter> server;
    std::unique_ptr<online::OnlineClient> client;
};

// The parts of the session that the command line asks for: the replay of --replay, which `tools` read, the
// live server with the options of ReadSessionOptions, `session`, over `transport` and with the recorder of
// `tools`, or none. The transport is the network, but in the tests; only the live server keeps it. Nothing
// starts yet. `tools`, which may be null, and `log` must outlive the parts.
[[nodiscard]] OnlineParts MakeOnlineParts(const ClientOptions& options,
                                          std::optional<session::SessionOptions> session,
                                          std::unique_ptr<online::Transport> transport, RecordingTools* tools,
                                          nexum::debug::Logger& log);

class ClientSession {
public:
    // `tools` ends the recording and says whether the replay checked everything, or is null. `tools` and
    // `log` must outlive the session.
    ClientSession(OnlineParts parts, RecordingTools* tools, nexum::debug::Logger& log) noexcept;

    // The client whose steps the frames run, and the server behind it, whose state a tool shows; both null
    // without a session. They stay, with the world as the session left it, after its end.
    [[nodiscard]] online::OnlineClient* Client() const noexcept { return m_parts.client.get(); }
    [[nodiscard]] const online::ServerAdapter* Server() const noexcept { return m_parts.server.get(); }

    // Whether there is a session that did not end (End): only then do the frames take what the server sends
    // and run its clocks. The ticks may go on after it (OnlineClient::Tick).
    [[nodiscard]] bool IsRunning() const noexcept { return m_parts.client != nullptr && !m_ended; }

    // Starts the server, once, before the first frame. Without a session, it does nothing.
    void Start(nexum::time::Seconds now);

    // After a frame: Continue while the session goes on, and also without one or after its end. Otherwise the
    // session is over, and this is the answer to end it with (End): Failure for one that failed, and Success
    // for a server that ended and for one that stayed as long as --world-seconds asked, which the log says.
    [[nodiscard]] nexum::platform::AppStatus Check(nexum::time::Seconds now) const;

    // Ends the session with the answer of the program: the events that wait for a tick are applied, the
    // recording ends, and the summary of the session goes to the log, with the one of the walk of the hero
    // when they were in the world (CA-16 of slice 9). The answer changes to Failure for a session that
    // failed, also when only those last events showed it, as a replay that differs from its recording there
    // (P-0063), and for a replay stopped before the end of its recording. It happens once: after it, the call
    // only gives the answer again, Failure when the session ended with it and `status` when it did not.
    // Without a session, it gives `status`.
    [[nodiscard]] nexum::platform::AppStatus End(nexum::platform::AppStatus status, nexum::time::Seconds now);

private:
    nexum::debug::Logger* m_log;
#if NEXUM_AUTHORING_ENABLED
    // The recording and the replay; null without them.
    RecordingTools* m_tools;
#endif
    OnlineParts m_parts;
    bool m_ended = false;
    // Whether the session ended with Failure.
    bool m_failed = false;
};

} // namespace mu::app
