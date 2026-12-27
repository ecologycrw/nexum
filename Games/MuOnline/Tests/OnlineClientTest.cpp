// The online client in the steps of the frame (specs/0001-rede-ate-o-mundo/spec.md), with the live server
// (ADR 0035): the session fed through a transport in memory, the entry in the world as soon as the data of
// the character comes, the messages of the world translated in step 2 and applied only at the start of a
// tick, and the end of the client when the session fails or stayed as long as asked. The messages come from
// SessionMessages.hpp, with their sources. Then the client with a server of test, which gives the events
// themselves (CA-01 of slice 2), and the tick that drops the events of an older epoch (CA-02 of slice 2). At
// the end, the command to walk (slice 9): the bytes of each request as they reach the transport (CA-11), and
// the command and the end of the tick through the contract, live and with the server of test (CA-12). The
// orders of the player and the walk of the hero are in OnlineWalkTest.cpp.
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

#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Protocol/Dialect/World.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "OnlineRun.hpp"
#include "SessionMessages.hpp"
#include "WalkTestMap.hpp"
#include "WorldEvents.hpp"

namespace {

using mu::online::OnlineClient;
using mu::online::OnlineStatus;
using mu::online::OrderOutcome;
using mu::online::ServerState;
using mu::session::SessionEpoch;
using mu::session::SessionState;
using mu::world::WalkCommand;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using online_run::AppliedReport;
using online_run::Ordered;
using online_run::Run;
using online_run::ScriptedServer;
using namespace session_messages;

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
TEST_CASE("[0009-CA-11] each walk leaves once, as soon as the live server gets it, with the exact bytes of "
          "the knowledge center") {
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
        CHECK(run.server.Walk(command, Seconds{now}));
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

TEST_CASE(
    "[0009-CA-12] the live server sends a walk only in the world: neither on the way to it nor after the "
    "session") {
    Run run;
    const WalkCommand walk = OneStep();
    CHECK_FALSE(run.server.Walk(walk, Seconds{0.0}));
    CHECK(run.transport.sent.empty());
    // An order before each answer of the server changes nothing of the way to the world.
    run.WalkToTheWorld([&run, &walk] {
        const std::size_t before = run.transport.sent.size();
        CHECK_FALSE(run.server.Walk(walk, Seconds{0.0}));
        CHECK(run.transport.sent.size() == before);
    });
    REQUIRE(run.server.Status().state == ServerState::InWorld);
    CHECK(std::ranges::count(run.transport.sent, OneStepBytes()) == 0);

    // In the world, the same order leaves.
    run.client.Tick(Seconds{0.7});
    CHECK(run.server.Walk(walk, Seconds{0.8}));
    CHECK(std::ranges::count(run.transport.sent, OneStepBytes()) == 1);

    run.transport.Closed("the server went away");
    run.Frame(0.9);
    REQUIRE(run.server.Status().state == ServerState::Failed);
    const std::size_t sent = run.transport.sent.size();
    CHECK_FALSE(run.server.Walk(walk, Seconds{0.9}));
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
    CHECK_FALSE(run.server.Walk(OneStep(), Seconds{0.8}));
    CHECK(run.transport.sent.size() == sent);
    CHECK(run.client.Status(Seconds{0.8}) == OnlineStatus::Failed);
    CHECK(run.server.Status().reason == "could not send to the Game Server: the outgoing queue is full");
}

TEST_CASE("[0009-CA-12] the hero repeats the commands that any server gives for a tick, after its events and "
          "without the map") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    server.state = ServerState::InWorld;
    server.takesOrders = false;
    const WalkCommand toEast = WalkThrough({{.x = 100, .y = 100}, {.x = 101, .y = 100}});
    const WalkCommand toSouth = WalkThrough({{.x = 100, .y = 100}, {.x = 100, .y = 101}});
    const mu::world::HeroLoaded hero = world_events::Hero();
    server.batches = {
        {}, {hero}, {mu::world::PositionCorrected{.id = hero.id, .position = {100, 100}}}, {}, {}};
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    const auto tick = [&client](double now) {
        client.TakeEvents(Seconds{now});
        client.Tick(Seconds{now});
    };
    // Before the hero is in the world, the tick has the command, and nobody walks it.
    server.toRepeat = {toEast};
    tick(0.1);
    std::vector<AppliedReport> heard{{.events = 0, .now = 0.1, .objectsInView = 0, .commands = 1}};
    CHECK(server.applied == heard);
    CHECK(client.WalkOfHero() == nullptr);
    tick(0.2);
    heard.push_back({.events = 1, .now = 0.2, .objectsInView = 0, .commands = 0});
    CHECK(server.applied == heard);
    REQUIRE(client.WalkOfHero() != nullptr);
    CHECK(client.WalkOfHero()->Walk().Cell() == GridCell{.x = 145, .y = 123});

    // The correction of the same tick comes first, and would end the walk. Of two commands, the last one is
    // the way of the hero, who is already on it when the tick ends.
    server.toRepeat = {toEast, toSouth};
    tick(0.3);
    heard.push_back({.events = 1, .now = 0.3, .objectsInView = 0, .commands = 2});
    CHECK(server.applied == heard);
    CHECK(client.WalkOfHero()->Walk().Cell() == GridCell{.x = 100, .y = 101});
    CHECK(client.WalkOfHero()->Walk().IsWalking());
    CHECK(client.WalkOfHero()->Counts().asked == 2);

    // A tick without any says nothing, and the hero walks on. Nothing was ever given to the server.
    tick(0.4);
    CHECK(server.applied == heard);
    CHECK(client.WalkOfHero()->Walk().Position().walked == 24'000);
    CHECK(client.NeedsMapOfHero());
    CHECK(server.orders.empty());
}

TEST_CASE("[0009-CA-12] any server takes the command of a tick after its events, and then hears how many of "
          "both the tick had") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ScriptedServer server;
    server.state = ServerState::InWorld;
    const mu::world::HeroLoaded hero = world_events::Hero();
    server.batches = {{hero, world_events::Player(hero.id, "test0Dk", hero.position)},
                      {mu::world::PositionCorrected{.id = hero.id, .position = {100, 100}},
                       EnteredAt(0x21, {.x = 10, .y = 10}), EnteredAt(0x22, {.x = 30, .y = 30})},
                      {},
                      {},
                      {EnteredAt(0x23, {.x = 50, .y = 50})}};
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    const auto tick = [&client](double now) {
        client.TakeEvents(Seconds{now});
        client.Tick(Seconds{now});
    };
    tick(0.1);
    client.SetMapOfHero(walk_test_map::MakeGrid());
    std::vector<AppliedReport> heard{{.events = 2, .now = 0.1, .objectsInView = 1, .commands = 0}};
    CHECK(server.applied == heard);

    // Three events and a command. The order was given before the tick, and leaves in it, after the events:
    // the walk starts where the correction of the same tick puts the hero. The server gets it before the end
    // of the tick.
    REQUIRE(client.OrderWalk({.x = 102, .y = 100}) == OrderOutcome::Taken);
    CHECK(server.orders.empty());
    tick(0.2);
    const WalkCommand first = WalkThrough({{.x = 100, .y = 100}, {.x = 101, .y = 100}, {.x = 102, .y = 100}});
    std::vector<Ordered> ordered{{.command = first, .now = 0.2, .ticksEnded = 1}};
    CHECK(server.orders == ordered);
    heard.push_back({.events = 3, .now = 0.2, .objectsInView = 3, .commands = 1});
    CHECK(server.applied == heard);

    // Ticks without anything, which say nothing, up to the second half of the step, where the next order
    // goes.
    for (int idle = 0; idle < 4; ++idle) {
        client.Tick(Seconds{0.2});
    }
    CHECK(server.applied == heard);

    // A tick with only a command ends too.
    REQUIRE(client.OrderWalk({.x = 101, .y = 102}) == OrderOutcome::Taken);
    tick(0.3);
    const WalkCommand second =
        WalkThrough({{.x = 101, .y = 100}, {.x = 101, .y = 101}, {.x = 101, .y = 102}});
    ordered.push_back({.command = second, .now = 0.3, .ticksEnded = 2});
    CHECK(server.orders == ordered);
    heard.push_back({.events = 0, .now = 0.3, .objectsInView = 3, .commands = 1});
    CHECK(server.applied == heard);

    // A command that did not leave does not count, and a tick with nothing else says nothing.
    server.takesCommands = false;
    REQUIRE(client.OrderWalk({.x = 101, .y = 98}) == OrderOutcome::Taken);
    tick(0.4);
    CHECK(server.orders.size() == 3);
    CHECK(server.applied == heard);

    // With an event, the tick ends with it alone: neither that command nor the ones before count again.
    tick(0.5);
    CHECK(server.orders.size() == 3);
    heard.push_back({.events = 1, .now = 0.5, .objectsInView = 4, .commands = 0});
    CHECK(server.applied == heard);
}
