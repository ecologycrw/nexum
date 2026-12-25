// The online client in the steps of the frame (specs/0001-rede-ate-o-mundo/spec.md), with the live server
// (ADR 0035): the session fed through a transport in memory, the entry in the world as soon as the data of
// the character comes, the messages of the world translated in step 2 and applied only at the start of a
// tick, and the end of the client when the session fails or stayed as long as asked. The messages come from
// SessionMessages.hpp, with their sources. Then the client with a server of test, which gives the events
// themselves (CA-01 of slice 2), and the tick that drops the events of an older epoch (CA-02 of slice 2). At
// the end, the command to walk (slice 9): the bytes of each request as they reach the transport (CA-11), and
// the command and the end of the tick through the contract, live and with the server of test (CA-12).
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Online/Transport.hpp"
#include "Mu/Protocol/Dialect/World.hpp"
#include "Mu/Rules/ClickPath.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "ScriptedTransport.hpp"
#include "SessionMessages.hpp"
#include "WalkTestMap.hpp"

namespace {

using mu::online::OnlineClient;
using mu::online::OnlineStatus;
using mu::online::ServerState;
using mu::session::SessionEpoch;
using mu::session::SessionState;
using mu::world::WalkCommand;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using test_transport::ScriptedTransport;
using namespace session_messages;

[[nodiscard]] mu::session::SessionOptions TestOptions() {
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
        const std::vector<Bytes> answers{Hello(),
                                         ServerList(),
                                         ConnectionInfo(),
                                         GameServerEntered(),
                                         LoginResponse(1),
                                         CharacterList({"test0Dk"}),
                                         CharacterInformation()};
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

    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedTransport transport;
    mu::online::LiveServer server;
    OnlineClient client;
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
    WalkCommand command;
    double now = 0.0;
    // How many ticks had ended before it.
    std::size_t ticksEnded = 0;

    friend bool operator==(const Ordered&, const Ordered&) = default;
};

// A server of test, without session, translation or network: each TakeEvents gives the next batch of events
// that the test wrote, with the epoch of the server at that moment, and the test sets the state, the epoch
// and whether it takes commands. It keeps the orders to walk, and what the end of each tick told it.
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

    [[nodiscard]] bool Walk(const WalkCommand& command, Seconds now) override {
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

    [[nodiscard]] SessionEpoch CurrentEpoch() const noexcept override { return epoch; }

    [[nodiscard]] mu::online::ServerStatus Status() const noexcept override {
        return {.state = state, .reason = reason};
    }

    [[nodiscard]] std::string Summary(Seconds /*now*/) const override { return "a server of test"; }

    std::vector<std::vector<mu::world::WorldEvent>> batches;
    SessionEpoch epoch{1};
    ServerState state = ServerState::Connecting;
    std::string reason;
    bool takesCommands = true;
    std::vector<Ordered> orders;
    std::vector<AppliedReport> applied;
    std::optional<double> started;
    int takes = 0;
    int clocks = 0;

private:
    std::size_t m_next = 0;
};

[[nodiscard]] mu::world::ObjectEntered EnteredAt(std::uint16_t id, mu::world::Cell cell) {
    mu::world::ObjectEntered entered;
    entered.id = mu::world::ObjectId{id};
    entered.kind = mu::world::ObjectKind::NpcOrMonster;
    entered.position = cell;
    entered.target = cell;
    entered.typeNumber = 249;
    return entered;
}

// The command of the path through these cells.
[[nodiscard]] WalkCommand WalkThrough(std::span<const GridCell> cells) {
    const auto command = WalkCommand::Through(cells);
    REQUIRE_MESSAGE(command.has_value(), (command ? "" : command.error().message));
    return *command;
}

[[nodiscard]] WalkCommand WalkThrough(std::initializer_list<GridCell> cells) {
    return WalkThrough(std::span(cells.begin(), cells.size()));
}

// A walk of one step.
[[nodiscard]] WalkCommand OneStep() {
    return WalkThrough({{.x = 145, .y = 123}, {.x = 144, .y = 124}});
}

// The bytes of that walk: the count 1 and the rotation 6, and the direction 6.
[[nodiscard]] Bytes OneStepBytes() {
    return Make({0xC1, 0x07, 0xD4, 0x91, 0x7B, 0x61, 0x60});
}

// The lines of the log about events dropped for their epoch.
[[nodiscard]] std::vector<std::string> DropLines(const nexum::test_support::MemoryLogSink& sink) {
    std::vector<std::string> lines;
    for (const auto& entry : sink.Entries()) {
        if (entry.message.find("dropped") != std::string::npos) {
            CHECK(entry.level == nexum::debug::LogLevel::Info);
            CHECK(entry.category == "online");
            lines.push_back(entry.message);
        }
    }
    return lines;
}

} // namespace

TEST_CASE(
    "[0001-CA-07] the online client takes the network in step 2 and enters the world with the character") {
    Run run;
    run.client.Start(Seconds{0.0});
    REQUIRE(run.transport.opened.size() == 1);
    CHECK(run.transport.opened[0].port == 44406);
    CHECK(run.server.State() == SessionState::ConnectServer);

    // Nothing reaches the session before step 2 of a frame.
    run.transport.Connected();
    run.transport.Message(Hello());
    run.client.AdvanceClock(Seconds{0.05});
    CHECK(run.transport.sent.empty());
    run.Frame(0.1);
    REQUIRE(run.transport.sent.size() == 1);
    CHECK(run.transport.sent[0] == Make({0xC1, 0x04, 0xF4, 0x06}));

    run.transport.Message(ServerList());
    run.Frame(0.2);
    run.transport.Message(ConnectionInfo());
    run.Frame(0.3);
    REQUIRE(run.transport.opened.size() == 2);
    CHECK(run.transport.opened[1].port == 45902);
    CHECK(run.transport.closes == 1);

    run.transport.Connected();
    run.transport.Message(GameServerEntered());
    run.Frame(0.4);
    run.transport.Message(LoginResponse(1));
    run.Frame(0.5);
    run.transport.Message(CharacterList({"test0Dk"}));
    run.Frame(0.6);
    // The character is chosen, and its data is awaited.
    CHECK(run.server.State() == SessionState::Loading);

    // The map is ready as soon as the data of the character comes: there is no map to load in this slice.
    run.transport.Message(CharacterInformation());
    run.Frame(0.7);
    CHECK(run.server.State() == SessionState::InWorld);
    CHECK(run.LogHas("in the world"));
}

TEST_CASE(
    "[0001-CA-09] the messages of the world become events in step 2 and change the view only in the tick") {
    Run run;
    run.WalkToTheWorld();
    REQUIRE(run.server.State() == SessionState::InWorld);

    // The data of the character was translated, and waits for the tick.
    CHECK(run.client.PendingEvents() > 0);
    CHECK_FALSE(run.client.View().HeroState().loaded);

    run.client.Tick(Seconds{0.7});
    CHECK(run.client.PendingEvents() == 0);
    // The events have the epoch of the Game Server, which is the current one: none is dropped.
    CHECK(run.server.CurrentEpoch() == SessionEpoch{2});
    CHECK(run.client.DroppedEvents() == 0);
    const auto& hero = run.client.View().HeroState();
    REQUIRE(hero.loaded);
    // The hero has the id that the Game Server gave (GameServerEntered), at the place of its data.
    CHECK(hero.id == mu::world::ObjectId{0x0200});
    CHECK(hero.position == mu::world::Cell{.x = 145, .y = 123});

    // A message of the world in a later frame waits for step 2, and then for the next tick.
    run.transport.Message(HeroEntered());
    CHECK(run.client.PendingEvents() == 0);
    run.Frame(0.8);
    const std::size_t pending = run.client.PendingEvents();
    CHECK(pending > 0);
    run.client.AdvanceClock(Seconds{0.9});
    CHECK(run.client.PendingEvents() == pending);
    run.client.Tick(Seconds{0.9});
    CHECK(run.client.PendingEvents() == 0);
}

TEST_CASE("[0001-CA-08] the online client sends the ping in step 3 and counts it in the summary") {
    Run run;
    run.WalkToTheWorld();
    run.client.Tick(Seconds{0.7});
    const auto pings = [&run] {
        return std::ranges::count_if(run.transport.sent, [](const Bytes& message) {
            return mu::protocol::dialect::Ping::View::Read(message).has_value();
        });
    };

    // The ping runs from the entry in the Game Server, at 0.4 s: the first one is due at 20.4 s.
    run.client.AdvanceClock(Seconds{20.3});
    CHECK(pings() == 0);
    run.client.AdvanceClock(Seconds{20.5});
    CHECK(pings() == 1);

    // In the world since 0.7 s; the seconds are whole.
    const std::string objects = std::to_string(run.client.View().Objects().size());
    CHECK(run.client.Summary(Seconds{31.0}) ==
          "the session ends: 30 s in the world, pings sent: 1, objects in view: " + objects);
}

TEST_CASE("the online client stays in the world as long as asked, and runs until then") {
    Run run(Seconds{60.0});
    CHECK(run.client.Status(Seconds{0.0}) == OnlineStatus::Running);
    run.WalkToTheWorld();
    // The time counts from the entry in the world, at 0.7 s.
    CHECK(run.client.Status(Seconds{60.6}) == OnlineStatus::Running);
    CHECK(run.client.Status(Seconds{60.8}) == OnlineStatus::StayedLongEnough);

    Run forever;
    forever.WalkToTheWorld();
    CHECK(forever.client.Status(Seconds{86'400.0}) == OnlineStatus::Running);
}

TEST_CASE("[0001-CA-07] the online client fails with the session, and its summary says it never entered") {
    Run run;
    run.client.Start(Seconds{0.0});
    run.transport.Connected();
    run.transport.Message(Hello());
    run.transport.Message(ServerList());
    run.transport.Message(ConnectionInfo());
    run.Frame(0.1);
    run.transport.Connected();
    run.transport.Message(GameServerEntered());
    run.transport.Message(LoginResponse(0)); // invalid password (section 6.7)
    run.Frame(0.2);

    CHECK(run.client.Status(Seconds{0.2}) == OnlineStatus::Failed);
    CHECK(run.LogHas("the login was refused: invalid password"));
    CHECK(run.client.Summary(Seconds{0.2}) == "the session ends: never in the world, pings sent: 0");
    // The live server fails with the reason of the session.
    CHECK(run.server.Status().state == ServerState::Failed);
    CHECK(run.server.Status().reason == "the login was refused: invalid password (code 0)");
}

TEST_CASE("[0001-CA-07] a connection that closes ends the online client with the reason") {
    Run run;
    run.client.Start(Seconds{0.0});
    run.transport.Closed("connection refused");
    run.Frame(0.1);
    CHECK(run.client.Status(Seconds{0.1}) == OnlineStatus::Failed);
    CHECK(run.LogHas("the connection to the Connect Server closed: connection refused"));
    CHECK(run.server.Status().reason == "the connection to the Connect Server closed: connection refused");
}

TEST_CASE("[0002-CA-01] the live server is connecting until the world, then in the world, with no reason") {
    Run run;
    CHECK(run.server.Status().state == ServerState::Connecting);
    run.client.Start(Seconds{0.0});
    CHECK(run.server.Status().state == ServerState::Connecting);
    run.WalkToTheWorld();
    CHECK(run.server.Status().state == ServerState::InWorld);
    CHECK(run.server.Status().reason.empty());
    CHECK(run.server.Summary(Seconds{1.0}) == "pings sent: 0");
}

TEST_CASE(
    "[0002-CA-01] the online client applies the events of any server in their order, only in the tick") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    // The order matters: the correction and the leaving come after the entries, and either one first would
    // be about an object not in view, which the view ignores.
    server.batches = {
        {EnteredAt(0x21, {.x = 10, .y = 10}),
         mu::world::PositionCorrected{.id = {0x21}, .position = {12, 12}},
         EnteredAt(0x22, {.x = 30, .y = 30}), mu::world::ObjectLeft{.id = {0x22}}},
        {mu::world::ObjectLeft{.id = {0x21}}},
    };
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    CHECK(server.started == 0.0);

    // Step 2 takes the events and step 3 runs the clock, but only the tick applies them.
    client.TakeEvents(Seconds{0.1});
    client.AdvanceClock(Seconds{0.1});
    CHECK(server.clocks == 1);
    CHECK(client.PendingEvents() == 4);
    CHECK(client.View().Objects().empty());
    CHECK(server.applied.empty());

    client.Tick(Seconds{0.1});
    CHECK(client.PendingEvents() == 0);
    REQUIRE(client.View().Objects().size() == 1);
    const mu::world::WorldObject* object = client.View().Find(mu::world::ObjectId{0x21});
    REQUIRE(object != nullptr);
    CHECK(object->position == mu::world::Cell{.x = 12, .y = 12});
    CHECK(client.View().IgnoredEvents() == 0);
    CHECK(server.applied == std::vector<AppliedReport>{{.events = 4, .now = 0.1, .objectsInView = 1}});

    // A second tick of the same frame has no events, and the server hears nothing of it.
    client.Tick(Seconds{0.1});
    CHECK(server.applied.size() == 1);

    client.TakeEvents(Seconds{0.2});
    client.Tick(Seconds{0.2});
    CHECK(client.View().Objects().empty());
    CHECK(server.applied == std::vector<AppliedReport>{{.events = 4, .now = 0.1, .objectsInView = 1},
                                                       {.events = 1, .now = 0.2, .objectsInView = 0}});

    // A frame whose server has nothing new.
    client.TakeEvents(Seconds{0.3});
    client.Tick(Seconds{0.3});
    CHECK(server.takes == 3);
    CHECK(server.applied.size() == 2);
}

TEST_CASE("[0002-CA-01] the status of the online client follows the state of the server, in any server") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    server.batches = {{}, {EnteredAt(0x21, {.x = 10, .y = 10})}};
    OnlineClient client(server, log, Seconds{10.0});
    client.Start(Seconds{0.0});

    client.TakeEvents(Seconds{0.1});
    CHECK(client.Status(Seconds{0.1}) == OnlineStatus::Running);
    CHECK(client.Summary(Seconds{0.1}) == "the session ends: never in the world, a server of test");

    // The time in the world counts from the frame whose step 2 saw the server in the world.
    server.state = ServerState::InWorld;
    client.TakeEvents(Seconds{0.5});
    client.Tick(Seconds{0.5});
    CHECK(client.Status(Seconds{10.4}) == OnlineStatus::Running);
    CHECK(client.Status(Seconds{10.5}) == OnlineStatus::StayedLongEnough);
    CHECK(client.Summary(Seconds{2.9}) ==
          "the session ends: 2 s in the world, a server of test, objects in view: 1");

    server.state = ServerState::Ended;
    CHECK(client.Status(Seconds{0.6}) == OnlineStatus::ServerEnded);
    server.state = ServerState::Failed;
    server.reason = "the recording ended early";
    CHECK(client.Status(Seconds{0.6}) == OnlineStatus::Failed);
}

TEST_CASE(
    "[0002-CA-02] the tick drops and counts the events of an older epoch, and logs it once in the tick") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    server.batches = {
        {EnteredAt(0x21, {.x = 10, .y = 10}), EnteredAt(0x22, {.x = 20, .y = 20})},
        {EnteredAt(0x23, {.x = 30, .y = 30})},
        {EnteredAt(0x24, {.x = 40, .y = 40})},
        {EnteredAt(0x25, {.x = 50, .y = 50})},
    };
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});

    // Two events are taken in the epoch 1, and the epoch changes before the tick; one more comes in the
    // epoch 2, for the same tick.
    client.TakeEvents(Seconds{0.1});
    server.epoch = SessionEpoch{2};
    client.TakeEvents(Seconds{0.2});
    REQUIRE(client.PendingEvents() == 3);
    client.Tick(Seconds{0.2});

    // The old ones never reach the view, which ignores nothing; the new one does.
    CHECK(client.PendingEvents() == 0);
    CHECK(client.View().Find(mu::world::ObjectId{0x21}) == nullptr);
    CHECK(client.View().Find(mu::world::ObjectId{0x22}) == nullptr);
    CHECK(client.View().Find(mu::world::ObjectId{0x23}) != nullptr);
    CHECK(client.View().Objects().size() == 1);
    CHECK(client.View().IgnoredEvents() == 0);
    CHECK(client.DroppedEvents() == 2);
    // The server hears of every event the tick took, applied or dropped (the tick of the .mucap).
    CHECK(server.applied == std::vector<AppliedReport>{{.events = 3, .now = 0.2, .objectsInView = 1}});
    CHECK(DropLines(sink) == std::vector<std::string>{"the tick dropped 2 events of an epoch older than 2"});

    // A tick with only events of the current epoch drops nothing and says nothing.
    client.TakeEvents(Seconds{0.3});
    client.Tick(Seconds{0.3});
    CHECK(client.View().Find(mu::world::ObjectId{0x24}) != nullptr);
    CHECK(client.DroppedEvents() == 2);
    CHECK(DropLines(sink).size() == 1);

    // A tick whose events are all old applies none, still tells the server how many it took, and logs once
    // more.
    client.TakeEvents(Seconds{0.4});
    server.epoch = SessionEpoch{3};
    client.Tick(Seconds{0.4});
    CHECK(client.View().Find(mu::world::ObjectId{0x25}) == nullptr);
    CHECK(client.View().Objects().size() == 2);
    CHECK(client.DroppedEvents() == 3);
    CHECK(server.applied.size() == 3);
    CHECK(server.applied.back() == AppliedReport{.events = 1, .now = 0.4, .objectsInView = 2});
    CHECK(DropLines(sink) == std::vector<std::string>{"the tick dropped 2 events of an epoch older than 2",
                                                      "the tick dropped 1 event of an epoch older than 3"});
}

TEST_CASE("[0002-CA-02] many old events in one tick give a single line of the log") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    std::vector<mu::world::WorldEvent> many;
    for (std::uint16_t id = 0x30; id < 0x30 + 50; ++id) {
        many.emplace_back(EnteredAt(id, {.x = 10, .y = 10}));
    }
    server.batches = {many};
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    client.TakeEvents(Seconds{0.1});
    server.epoch = SessionEpoch{2};
    client.Tick(Seconds{0.1});
    CHECK(client.View().Objects().empty());
    CHECK(client.DroppedEvents() == 50);
    CHECK(DropLines(sink) == std::vector<std::string>{"the tick dropped 50 events of an epoch older than 2"});
}

// The bytes and the cells of the walks of the knowledge center (docs/specs/protocolo/protocolo-106-3-m2.md,
// section 8.1): V1 is of a test of OpenMU, V2 to V4 are of real sessions, and V6 is derived there. The two of
// 1 and of 15 steps are calculated from the same section, by hand, as the plan of slice 9 does with its own.
TEST_CASE("[0009-CA-11] each walk leaves once, in the tick that orders it, with the exact bytes of the "
          "knowledge center") {
    struct Walk {
        std::string_view name;
        std::vector<GridCell> cells;
        Bytes bytes;
    };
    std::vector<GridCell> longest;
    for (std::int32_t y = 0; y <= 15; ++y) {
        longest.push_back({.x = 255, .y = y});
    }
    const std::vector<Walk> walks{
        {.name = "V1",
         .cells = {{147, 120}, {148, 120}, {149, 120}, {150, 121}, {151, 122}},
         .bytes = Make({0xC1, 0x08, 0xD4, 0x93, 0x78, 0x44, 0x33, 0x44})},
        {.name = "V2",
         .cells = {{145, 123}, {144, 124}, {144, 125}, {144, 126}},
         .bytes = Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50})},
        {.name = "V3",
         .cells = {{138, 116}, {137, 116}, {136, 115}, {135, 115}},
         .bytes = Make({0xC1, 0x08, 0xD4, 0x8A, 0x74, 0x73, 0x70, 0x70})},
        {.name = "V4",
         .cells = {{133, 104}, {133, 103}, {133, 102}, {134, 101}},
         .bytes = Make({0xC1, 0x08, 0xD4, 0x85, 0x68, 0x23, 0x11, 0x20})},
        {.name = "V6",
         .cells = {{100, 100},
                   {99, 99},
                   {99, 98},
                   {100, 97},
                   {101, 97},
                   {102, 98},
                   {102, 99},
                   {101, 100},
                   {100, 100},
                   {99, 99},
                   {99, 98},
                   {100, 97},
                   {101, 97},
                   {102, 98}},
         .bytes = Make({0xC1, 0x0D, 0xD4, 0x64, 0x64, 0x4D, 0x01, 0x23, 0x45, 0x67, 0x01, 0x23, 0x40})},
        {.name = "1 step", .cells = {{145, 123}, {144, 124}}, .bytes = OneStepBytes()},
        {.name = "15 steps",
         .cells = longest,
         .bytes = Make({0xC1, 0x0E, 0xD4, 0xFF, 0x00, 0x5F, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x50})},
    };
    Run run;
    run.WalkToTheWorld();
    double now = 0.7;
    for (const Walk& walk : walks) {
        CAPTURE(walk.name);
        const WalkCommand command = WalkThrough(walk.cells);
        const std::size_t before = run.transport.sent.size();
        run.client.ApplyEvents();
        CHECK(run.transport.sent.size() == before);
        CHECK(run.client.Walk(command, Seconds{now}));
        // It is already on the queue of the connection, behind all that was sent, and nothing else goes with
        // it.
        REQUIRE(run.transport.sent.size() == before + 1);
        CHECK(run.transport.sent.back() == walk.bytes);
        run.client.EndTick(Seconds{now});
        now += 0.04;
        run.Frame(now);
        CHECK(run.transport.sent.size() == before + 1);
    }
    CHECK(run.client.Status(Seconds{now}) == OnlineStatus::Running);
}

// The two requests are the ones of the plan of slice 9, calculated there from the description of the
// knowledge center: 13 steps from (100, 100), and 7 from (100, 113).
TEST_CASE("[0009-CA-11] an order of 20 steps leaves as two requests, with the bytes of the plan") {
    Run run;
    run.WalkToTheWorld();
    const std::size_t before = run.transport.sent.size();
    mu::rules::WalkGround ground = walk_test_map::MakeGround();
    mu::rules::HeroWalk hero({.x = 100, .y = 100});
    hero.GoTo({.x = 100, .y = 120});
    // The server walks each request whole, and answers in the next tick.
    std::optional<nexum::gridrpg::ServerWalk> answer;
    double now = 0.7;
    for (int tick = 0; tick < 300; ++tick) {
        now += 0.04;
        run.client.ApplyEvents();
        if (const auto echo = std::exchange(answer, std::nullopt)) {
            hero.Obey(*echo, &ground);
        }
        if (const std::span<const GridCell> request = hero.NextRequest(&ground); !request.empty()) {
            CHECK(run.client.Walk(WalkThrough(request), Seconds{now}));
            answer = nexum::gridrpg::ServerWalk{.from = request.front(), .to = request.back()};
        }
        static_cast<void>(hero.Advance());
        run.client.EndTick(Seconds{now});
    }
    CHECK(hero.Walk().Cell() == GridCell{.x = 100, .y = 120});
    REQUIRE(run.transport.sent.size() == before + 2);
    CHECK(run.transport.sent[before] ==
          Make({0xC1, 0x0D, 0xD4, 0x64, 0x64, 0x5D, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x50}));
    CHECK(run.transport.sent[before + 1] ==
          Make({0xC1, 0x0A, 0xD4, 0x64, 0x71, 0x57, 0x55, 0x55, 0x55, 0x50}));
}

TEST_CASE(
    "[0009-CA-12] the live server sends a walk only in the world: neither on the way to it nor after the "
    "session") {
    Run run;
    const WalkCommand walk = OneStep();
    CHECK_FALSE(run.client.Walk(walk, Seconds{0.0}));
    CHECK(run.transport.sent.empty());
    // An order before each answer of the server changes nothing of the way to the world.
    run.WalkToTheWorld([&run, &walk] {
        const std::size_t before = run.transport.sent.size();
        CHECK_FALSE(run.client.Walk(walk, Seconds{0.0}));
        CHECK(run.transport.sent.size() == before);
    });
    REQUIRE(run.server.Status().state == ServerState::InWorld);
    CHECK(std::ranges::count(run.transport.sent, OneStepBytes()) == 0);

    // In the world, the same order leaves.
    run.client.Tick(Seconds{0.7});
    CHECK(run.client.Walk(walk, Seconds{0.8}));
    CHECK(std::ranges::count(run.transport.sent, OneStepBytes()) == 1);

    run.transport.Closed("the server went away");
    run.Frame(0.9);
    REQUIRE(run.server.Status().state == ServerState::Failed);
    const std::size_t sent = run.transport.sent.size();
    CHECK_FALSE(run.client.Walk(walk, Seconds{0.9}));
    CHECK(run.transport.sent.size() == sent);
    CHECK(run.server.Status().reason == "the connection to the Game Server closed: the server went away");
}

TEST_CASE("[0009-CA-12] a walk that the connection refuses did not leave, and ends the session with the "
          "reason") {
    Run run;
    run.WalkToTheWorld();
    run.client.Tick(Seconds{0.7});
    const std::size_t sent = run.transport.sent.size();
    run.transport.refuseSends = true;
    CHECK_FALSE(run.client.Walk(OneStep(), Seconds{0.8}));
    CHECK(run.transport.sent.size() == sent);
    CHECK(run.client.Status(Seconds{0.8}) == OnlineStatus::Failed);
    CHECK(run.server.Status().reason == "could not send to the Game Server: the outgoing queue is full");
}

TEST_CASE("[0009-CA-12] any server takes the commands of a tick after its events, and then hears how many of "
          "both the tick had") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    server.batches = {{EnteredAt(0x21, {.x = 10, .y = 10}), EnteredAt(0x22, {.x = 30, .y = 30})},
                      {},
                      {},
                      {EnteredAt(0x23, {.x = 50, .y = 50})}};
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    const WalkCommand first = OneStep();
    const WalkCommand second = WalkThrough({{.x = 7, .y = 8}, {.x = 8, .y = 8}, {.x = 9, .y = 9}});

    // Two events and two commands. The server gets each command as the game made it, before the end of the
    // tick, and with the events already in the view.
    client.TakeEvents(Seconds{0.1});
    client.ApplyEvents();
    CHECK(client.View().Objects().size() == 2);
    CHECK(server.orders.empty());
    CHECK(client.Walk(first, Seconds{0.1}));
    CHECK(client.Walk(second, Seconds{0.1}));
    CHECK(server.applied.empty());
    client.EndTick(Seconds{0.1});
    CHECK(server.orders == std::vector<Ordered>{{.command = first, .now = 0.1, .ticksEnded = 0},
                                                {.command = second, .now = 0.1, .ticksEnded = 0}});
    std::vector<AppliedReport> heard{{.events = 2, .now = 0.1, .objectsInView = 2, .commands = 2}};
    CHECK(server.applied == heard);

    // A tick with only a command ends too.
    client.TakeEvents(Seconds{0.2});
    client.ApplyEvents();
    CHECK(client.Walk(second, Seconds{0.2}));
    client.EndTick(Seconds{0.2});
    heard.push_back({.events = 0, .now = 0.2, .objectsInView = 2, .commands = 1});
    CHECK(server.applied == heard);

    // A command that did not leave does not count, and a tick with nothing else says nothing.
    server.takesCommands = false;
    client.TakeEvents(Seconds{0.3});
    client.ApplyEvents();
    CHECK_FALSE(client.Walk(first, Seconds{0.3}));
    client.EndTick(Seconds{0.3});
    CHECK(server.orders.size() == 4);
    CHECK(server.applied == heard);

    // With events, the tick ends with them alone: neither that command nor the ones before count again.
    client.TakeEvents(Seconds{0.4});
    client.Tick(Seconds{0.4});
    heard.push_back({.events = 1, .now = 0.4, .objectsInView = 3, .commands = 0});
    CHECK(server.applied == heard);
}
