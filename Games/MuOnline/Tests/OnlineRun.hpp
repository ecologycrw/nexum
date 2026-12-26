#pragma once

// The online client of the tests with its server: the live one over a transport in memory, with the steps of
// the way to the world, or a server of test, without a session, a translation or a network, which gives the
// events that the test wrote and keeps what the client told it.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ScriptedTransport.hpp"
#include "SessionMessages.hpp"

namespace online_run {

using nexum::time::Seconds;

[[nodiscard]] inline mu::session::SessionOptions TestOptions() {
    mu::session::SessionOptions options;
    options.connectServerHost = "127.0.0.1";
    options.connectServerPort = 44406;
    options.account = "test0";
    options.password = "test0";
    return options;
}

// A client with the live server, its transport and its log, and the steps of the way to the world.
struct Run {
    explicit Run(std::optional<Seconds> stay = std::nullopt)
        : server(TestOptions(), transport, log), client(server, log, stay) {}

    // One frame without ticks: steps 2 and 3.
    void Frame(double now) {
        client.TakeEvents(Seconds{now});
        client.AdvanceClock(Seconds{now});
    }

    // From the Start to the data of the character, one answer of the server for each frame, 0.1 s apart. The
    // last frame is at 0.7 s. `beforeEach` runs before each answer.
    template <typename BeforeEach>
    void WalkToTheWorld(BeforeEach&& beforeEach) {
        client.Start(Seconds{0.0});
        using namespace session_messages;
        const std::vector<Bytes> answers{Hello(),          ServerList(),
                                         ConnectionInfo(), GameServerEntered(),
                                         LoginResponse(1), CharacterList({"test0Dk"}),
                                         character};
        for (std::size_t step = 0; step < answers.size(); ++step) {
            beforeEach();
            if (step == 0 || step == 3) {
                transport.Connected();
            }
            transport.Message(answers[step]);
            Frame(0.1 * static_cast<double>(step + 1));
        }
    }

    void WalkToTheWorld() {
        WalkToTheWorld([] {});
    }

    [[nodiscard]] bool LogHas(std::string_view text) const {
        for (const auto& entry : sink.Entries()) {
            if (entry.message.find(text) != std::string::npos) {
                return true;
            }
        }
        return false;
    }

    // The data of the character, the last answer of the way to the world.
    session_messages::Bytes character = session_messages::CharacterInformation();
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    test_transport::ScriptedTransport transport;
    mu::online::LiveServer server;
    mu::online::OnlineClient client;
};

// What a server of test was told after a tick.
struct AppliedReport {
    std::size_t events = 0;
    double now = 0.0;
    std::size_t objectsInView = 0;
    std::size_t commands = 0;

    friend bool operator==(const AppliedReport&, const AppliedReport&) = default;
};

// An order to walk that reached a server of test.
struct Ordered {
    mu::world::WalkCommand command;
    double now = 0.0;
    // How many ticks had ended before it.
    std::size_t ticksEnded = 0;

    friend bool operator==(const Ordered&, const Ordered&) = default;
};

// A server of test, without session, translation or network: each TakeEvents gives the next batch of events
// that the test wrote, with the epoch of the server at that moment, and the test sets the state, the epoch,
// whether it takes commands and the ones that the hero repeats in the next tick, as those of a recorded
// session. It keeps the orders to walk, and what the end of each tick told it.
class ScriptedServer final : public mu::online::ServerAdapter {
public:
    void Start(Seconds now) override { started = now.count(); }

    void TakeEvents(Seconds /*now*/, mu::world::EventQueue& events) override {
        ++takes;
        if (m_next < batches.size()) {
            for (const mu::world::WorldEvent& event : batches[m_next]) {
                events.Push(epoch, event);
            }
            ++m_next;
        }
    }

    void AdvanceClock(Seconds /*now*/) override { ++clocks; }

    [[nodiscard]] bool TakesOrders() const noexcept override { return takesOrders; }

    [[nodiscard]] std::optional<mu::world::WalkCommand> TakeCommand() override {
        if (toRepeat.empty()) {
            return std::nullopt;
        }
        const mu::world::WalkCommand command = toRepeat.front();
        toRepeat.erase(toRepeat.begin());
        return command;
    }

    [[nodiscard]] bool Walk(const mu::world::WalkCommand& command, Seconds now) override {
        orders.push_back({.command = command, .now = now.count(), .ticksEnded = applied.size()});
        return takesCommands;
    }

    void TickEnded(const mu::world::WorldView& view, const mu::online::TickCounts& counts,
                   Seconds now) override {
        applied.push_back({.events = counts.events,
                           .now = now.count(),
                           .objectsInView = view.Objects().size(),
                           .commands = counts.commands});
    }

    [[nodiscard]] mu::session::SessionEpoch CurrentEpoch() const noexcept override { return epoch; }

    [[nodiscard]] mu::online::ServerStatus Status() const noexcept override {
        return {.state = state, .reason = reason};
    }

    [[nodiscard]] std::string Summary(Seconds /*now*/) const override { return "a server of test"; }

    std::vector<std::vector<mu::world::WorldEvent>> batches;
    mu::session::SessionEpoch epoch{1};
    mu::online::ServerState state = mu::online::ServerState::Connecting;
    std::string reason;
    bool takesOrders = true;
    // Whether a command leaves.
    bool takesCommands = true;
    std::vector<mu::world::WalkCommand> toRepeat;
    std::vector<Ordered> orders;
    std::vector<AppliedReport> applied;
    std::optional<double> started;
    int takes = 0;
    int clocks = 0;

private:
    std::size_t m_next = 0;
};

} // namespace online_run
