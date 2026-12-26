#pragma once

// The single contract between the online client and the server it plays with (ADR 0035): the OpenMU 106.3
// live (LiveServer) or, from slice 2 on, the replay of a recording. The client takes the events of the world
// from it, runs its wall clocks, gives it the commands of the player, or takes from it the ones of a recorded
// session, and tells it after each tick how the view of the world ended up, without knowing where the events
// come from or where the commands go. The contract knows nothing of bytes, connections or files, and never
// sees the account or the password: they go only to the live implementation, when it is born.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::online {

enum class ServerState : std::uint8_t {
    // From the start until the hero is in the world.
    Connecting,
    InWorld,
    // The server ended without a failure, as a replay that reached its end.
    Ended,
    // The server ended with an error; the status says why.
    Failed,
};

struct ServerStatus {
    ServerState state = ServerState::Connecting;
    // Why the server failed; empty in the other states. Valid until the next call to the server.
    std::string_view reason;
};

// What a tick of the client had.
struct TickCounts {
    // The events it took out of the queue, applied or dropped for their epoch.
    std::size_t events = 0;
    // The commands that left, or that a recorded session repeated.
    std::size_t commands = 0;

    friend bool operator==(const TickCounts&, const TickCounts&) = default;
};

class ServerAdapter {
public:
    virtual ~ServerAdapter() = default;

    // The start of the session, once, before the first frame.
    virtual void Start(nexum::time::Seconds now) = 0;

    // Step 2 of the frame: puts at the end of `events` the events of the world that came since the last call,
    // in their order, each with the epoch of its message. It never waits for the network or the disk
    // (INV-06).
    virtual void TakeEvents(nexum::time::Seconds now, world::EventQueue& events) = 0;

    // Step 3 of the frame: the wall clocks of the server, such as the deadlines and the ping.
    virtual void AdvanceClock(nexum::time::Seconds now) = 0;

    // Whether the player orders the hero through this server. A replay takes no order: what the hero does in
    // it is what the player ordered in the recorded session.
    [[nodiscard]] virtual bool TakesOrders() const noexcept = 0;

    // In a tick, after its events, and again until there is none: the next command that left in this tick of
    // a recorded session, which the hero repeats. Only a replay has any.
    [[nodiscard]] virtual std::optional<world::WalkCommand> TakeCommand() = 0;

    // In a tick, after its events: the player orders the hero to walk. False when the command did not leave:
    // outside the world, when the server ended with an error, which the status then has, and in a server that
    // takes no command, as a replay. `now` is the time of the frame of the tick.
    [[nodiscard]] virtual bool Walk(const world::WalkCommand& command, nexum::time::Seconds now) = 0;

    // The end of each tick that had something, after its commands: what it had, and the view as its events
    // left it. `now` is the time of the frame of the tick.
    virtual void TickEnded(const world::WorldView& view, const TickCounts& counts,
                           nexum::time::Seconds now) = 0;

    // The epoch of the events the server gives now; the tick drops each event of an older epoch, which is
    // from a session that is over.
    [[nodiscard]] virtual session::SessionEpoch CurrentEpoch() const noexcept = 0;

    [[nodiscard]] virtual ServerStatus Status() const noexcept = 0;

    // A few words about the server for the last line of the client, such as "pings sent: 9".
    [[nodiscard]] virtual std::string Summary(nexum::time::Seconds now) const = 0;

protected:
    ServerAdapter() = default;
    ServerAdapter(const ServerAdapter&) = default;
    ServerAdapter& operator=(const ServerAdapter&) = default;
    ServerAdapter(ServerAdapter&&) = default;
    ServerAdapter& operator=(ServerAdapter&&) = default;
};

} // namespace mu::online
