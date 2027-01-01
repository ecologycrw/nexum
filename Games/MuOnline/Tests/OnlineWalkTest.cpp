// The walks in the tick of the online client (Mu/Online/OnlineClient.hpp, slice 9): an order of the player
// becomes requests, whose bytes reach the transport (CA-11); the hero walks ahead of the server and obeys
// each of its messages, with their cell checked in every tick (CA-10); what is in the way of an order
// (CA-12); and the other players and the monsters walk from the cell where the server starts them to the one
// where it ends them (CA-15). The server is the live one over a transport in memory, and its messages come
// from SessionMessages.hpp, with their sources.
//
// The expected paths and bytes are the ones of the plan of the slice or were calculated from the same
// descriptions of the knowledge center, by a script of its own that shares no code with the client.
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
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
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::RequestCounts;
using nexum::time::Seconds;
using walk_test_map::MakeGrid;
using namespace session_messages;

using Cells = std::vector<GridCell>;

constexpr std::uint16_t kHeroId = 0x0200;
constexpr std::uint16_t kNpcId = 0x0021;
constexpr std::uint16_t kPlayerId = 0x0301;

// The example of the table of the plan: 13 straight steps from (100, 100) to (100, 113), the first request of
// an order of 20.
constexpr GridCell kStart{.x = 100, .y = 100};
constexpr GridCell kFirstEnd{.x = 100, .y = 113};
constexpr GridCell kFarTarget{.x = 100, .y = 120};

[[nodiscard]] Bytes FirstRequest() {
    return Make({0xC1, 0x0D, 0xD4, 0x64, 0x64, 0x5D, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x50});
}
[[nodiscard]] Bytes SecondRequest() {
    return Make({0xC1, 0x0A, 0xD4, 0x64, 0x71, 0x57, 0x55, 0x55, 0x55, 0x50});
}
// The server walks the first request whole.
[[nodiscard]] Bytes FirstAnswer() {
    return WalkedBetween(kHeroId, 100, 100, 100, 113);
}

// The line of the log when nobody answers the first request.
constexpr std::string_view kNoAnswer = "the server did not answer a walk in time: the hero is back at (100, "
                                       "100), the last cell that it confirmed";

// The cells of a column of the map, from one row to another, in this order.
[[nodiscard]] Cells Column(std::int32_t x, std::int32_t from, std::int32_t to) {
    Cells cells;
    for (std::int32_t y = from; y != to; y += from < to ? 1 : -1) {
        cells.push_back({.x = x, .y = y});
    }
    cells.push_back({.x = x, .y = to});
    return cells;
}

// The cell of whoever stood, after this many ticks of a walk through the cells, by the numbers of the plan: a
// straight step has 100,000 units and one by the corner has 141,421, each tick walks 12,000, and the cell
// changes when a step begins.
[[nodiscard]] GridCell CellAfter(std::span<const GridCell> cells, int ticks) {
    std::int64_t walked = std::int64_t{12'000} * ticks;
    std::size_t step = 1;
    while (step + 1 < cells.size()) {
        const bool isStraight = cells[step].x == cells[step - 1].x || cells[step].y == cells[step - 1].y;
        const std::int64_t length = isStraight ? 100'000 : 141'421;
        if (walked < length) {
            break;
        }
        walked -= length;
        ++step;
    }
    return cells[step];
}

// The client with the hero in the world, on a cell of a map that it has, or does not have. The tick that put
// them there is over, with their data and their object, which the server shows them right after it, and the
// ticks of the test, one for each frame of 40 ms, go from 1.
class InTheWorld {
public:
    explicit InTheWorld(GridCell cell = kStart, std::optional<AttributeGrid> map = MakeGrid()) {
        const auto x = static_cast<std::uint8_t>(cell.x);
        const auto y = static_cast<std::uint8_t>(cell.y);
        run.character = CharacterInformationAt(x, y);
        run.WalkToTheWorld();
        run.transport.Message(HeroEnteredAt(x, y, x, y));
        run.Frame(m_now);
        run.client.Tick(Seconds{m_now});
        REQUIRE(Cell() == cell);
        if (map) {
            run.client.SetMapOfHero(*std::move(map));
        }
        m_sentBefore = run.transport.sent.size();
    }

    void Tick() {
        m_now += 0.04;
        ++tick;
        run.Frame(m_now);
        run.client.Tick(Seconds{m_now});
    }
    // A tick whose frame brings a message of the server.
    void Tick(const Bytes& message) {
        run.transport.Message(message);
        Tick();
    }
    void TicksUntil(int last) {
        while (tick < last) {
            Tick();
        }
    }

    void Order(GridCell target) { REQUIRE(run.client.OrderWalk(target) == OrderOutcome::Taken); }

    [[nodiscard]] const mu::rules::HeroWalk& Hero() const {
        const mu::rules::HeroWalk* const hero = run.client.WalkOfHero();
        REQUIRE(hero != nullptr);
        return *hero;
    }
    [[nodiscard]] GridCell Cell() const { return Hero().Walk().Cell(); }
    [[nodiscard]] bool Stands() const { return !Hero().Walk().IsWalking(); }
    // Somebody else in view.
    [[nodiscard]] const nexum::gridrpg::GridWalk& WalkOf(std::uint16_t id) const {
        const nexum::gridrpg::GridWalk* const walk = run.client.WalkOf({id});
        REQUIRE(walk != nullptr);
        return *walk;
    }
    [[nodiscard]] GridCell CellOf(std::uint16_t id) const { return WalkOf(id).Cell(); }
    [[nodiscard]] bool Stands(std::uint16_t id) const { return !WalkOf(id).IsWalking(); }
    [[nodiscard]] bool HasOrder() const { return Hero().Target().has_value(); }
    [[nodiscard]] OnlineStatus Status() const { return run.client.Status(Seconds{m_now}); }

    // What the client sent since the hero is in the world: only the requests to walk, before the first ping.
    [[nodiscard]] std::vector<Bytes> Requests() const {
        const auto first = run.transport.sent.begin() + static_cast<std::ptrdiff_t>(m_sentBefore);
        return {first, run.transport.sent.end()};
    }

    // Checks that the hero goes on through the cells of a walk that began `before` ticks before the tick 1 of
    // the test, until the tick `last`, without another request.
    void CheckWalk(std::span<const GridCell> cells, int last, int before = 0) {
        const std::size_t requests = Requests().size();
        while (tick < last) {
            Tick();
            CAPTURE(tick);
            REQUIRE(Cell() == CellAfter(cells, tick + before));
        }
        CHECK(Requests().size() == requests);
    }

    online_run::Run run;
    int tick = 0;

private:
    double m_now = 0.7;
    std::size_t m_sentBefore = 0;
};

// Orders the far target and runs until the end of this tick, with the first request out.
void WalkFar(InTheWorld& world, int ticks) {
    world.Order(kFarTarget);
    const Cells way = Column(100, 100, 113);
    world.Tick();
    REQUIRE(world.Requests() == std::vector<Bytes>{FirstRequest()});
    REQUIRE(world.Cell() == CellAfter(way, 1));
    world.CheckWalk(way, ticks);
}

} // namespace

TEST_CASE(
    "[0009-CA-10] the hero walks an order of 20 steps tick by tick, and asks for it in two requests, with "
    "the bytes of the plan") {
    InTheWorld world;
    const Cells way = Column(100, 100, 120);
    world.Order(kFarTarget);
    // Nothing leaves before the tick, and the hero did not move.
    CHECK(world.Requests().empty());
    CHECK(world.Cell() == kStart);
    while (world.tick < 200) {
        if (world.tick == 1) {
            world.Tick(FirstAnswer());
        } else if (world.tick == 110) {
            world.Tick(WalkedBetween(kHeroId, 100, 113, 100, 120));
        } else {
            world.Tick();
        }
        CAPTURE(world.tick);
        // The first request ends in the tick 109, and the next one takes the place where it ended in the tick
        // after it, with what was left of the last step.
        REQUIRE(world.Cell() == (world.tick == 109 ? kFirstEnd : CellAfter(way, world.tick)));
        REQUIRE(world.Requests().size() == (world.tick < 110 ? 1 : 2));
    }
    CHECK(world.Requests() == std::vector<Bytes>{FirstRequest(), SecondRequest()});
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Hero().Counts() == RequestCounts{.asked = 2, .confirmed = 2});
    CHECK(world.Status() == OnlineStatus::Running);
}

TEST_CASE(
    "[0009-CA-10] the answer of the real session confirms the walk that it answered there, and the view "
    "of the world keeps only what the server said") {
    InTheWorld world({.x = 145, .y = 123});
    world.Tick(HeroEntered());
    world.Order({.x = 144, .y = 126});
    const Cells way{{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}};
    // The order goes in the tick 2.
    world.Tick();
    CHECK(world.Requests() ==
          std::vector<Bytes>{Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50})}); // V2
    CHECK(world.Cell() == GridCell{.x = 144, .y = 124});
    const mu::world::WorldObject* object = world.run.client.View().Find({kHeroId});
    REQUIRE(object != nullptr);
    CHECK(object->position == mu::world::Cell{.x = 145, .y = 123});
    CHECK(object->target == object->position);

    world.Tick(HeroWalked());
    CHECK(world.Hero().Counts() == RequestCounts{.asked = 1, .confirmed = 1});
    world.CheckWalk(way, 60, -1);
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    // The server said where the walk starts and where it ends, and the view does not follow the steps.
    object = world.run.client.View().Find({kHeroId});
    REQUIRE(object != nullptr);
    CHECK(object->position == mu::world::Cell{.x = 145, .y = 123});
    CHECK(object->target == mu::world::Cell{.x = 144, .y = 126});
    CHECK(world.run.client.View().HeroState().position == mu::world::Cell{.x = 145, .y = 123});
}

TEST_CASE("[0009-CA-10] the next request waits for the answer of the last one, and then for the server, who "
          "only began to walk with it") {
    InTheWorld world;
    WalkFar(world, 119);
    CHECK(world.Cell() == kFirstEnd);
    CHECK(world.HasOrder());
    // From the answer, in the tick 120, to the start of the last of the 13 steps, there are 100 ticks.
    world.Tick(FirstAnswer());
    world.TicksUntil(219);
    CHECK(world.Requests() == std::vector<Bytes>{FirstRequest()});
    CHECK(world.Cell() == kFirstEnd);
    CHECK(world.Stands());
    CHECK(world.HasOrder());
    world.Tick();
    CHECK(world.Requests() == std::vector<Bytes>{FirstRequest(), SecondRequest()});
    // The hero stood for some ticks, so the walk starts again from nothing.
    CHECK(world.Cell() == GridCell{.x = 100, .y = 114});
    world.CheckWalk(Column(100, 113, 120), 300, -219);
    CHECK(world.Cell() == kFarTarget);
}

TEST_CASE(
    "[0009-CA-10] a walk that the server ends earlier ends there, without a jump, and the order with it") {
    InTheWorld world;
    const Bytes earlier = WalkedBetween(kHeroId, 100, 100, 100, 105);
    Cells way;
    SUBCASE("with the hero still before the new end") {
        WalkFar(world, 10);
        CHECK(world.Cell() == GridCell{.x = 100, .y = 102});
        way = Column(100, 100, 105);
    }
    SUBCASE("with the hero already past it, who walks back") {
        WalkFar(world, 50);
        CHECK(world.Cell() == GridCell{.x = 100, .y = 107});
        way = Column(100, 100, 107);
        way.push_back({.x = 100, .y = 106});
        way.push_back({.x = 100, .y = 105});
    }
    world.run.transport.Message(earlier);
    world.CheckWalk(way, 300);
    CHECK(world.Cell() == GridCell{.x = 100, .y = 105});
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Hero().Counts() == RequestCounts{.asked = 1, .shortened = 1});
}

TEST_CASE("[0009-CA-10] a correction puts the hero on its cell at once, and ends the way, the order and the "
          "requests") {
    InTheWorld world;
    WalkFar(world, 10);
    world.Tick(HeroPlacedAt(98, 100));
    CHECK(world.Cell() == GridCell{.x = 98, .y = 100});
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Hero().Counts() == RequestCounts{.asked = 1, .corrected = 1});
    const std::size_t requests = world.Requests().size();
    world.TicksUntil(300);
    CHECK(world.Cell() == GridCell{.x = 98, .y = 100});
    CHECK(world.Requests().size() == requests);

    // The next order starts from there.
    world.Order({.x = 98, .y = 101});
    world.Tick();
    CHECK(world.Requests().back() == Make({0xC1, 0x07, 0xD4, 0x62, 0x64, 0x51, 0x50}));
}

TEST_CASE("[0009-CA-15] the client counts each correction of the hero since they entered the world, and no "
          "other place that the server says") {
    InTheWorld world;
    const OnlineClient& client = world.run.client;
    // A walk, a walk that ends earlier, what is said of another one and where the hero is when they come into
    // view are no corrections.
    WalkFar(world, 10);
    world.Tick(WalkedBetween(kHeroId, 100, 100, 100, 105));
    world.Tick(NpcEnteredAt(120, 120, 120, 120));
    world.Tick(PlacedAt(kNpcId, 121, 120));
    REQUIRE(world.CellOf(kNpcId) == GridCell{.x = 121, .y = 120});
    world.TicksUntil(100);
    world.Tick(HeroEnteredAt(100, 105, 100, 105));
    REQUIRE(world.Cell() == GridCell{.x = 100, .y = 105});
    CHECK(client.CorrectionsOfHero() == 0);

    // One that ends two requests, and one while the hero stands, which ends none. The second request goes in
    // the second half of the first step.
    world.Order({.x = 100, .y = 110});
    world.Tick();
    world.Order({.x = 104, .y = 106});
    world.TicksUntil(world.tick + 5);
    REQUIRE(world.Hero().Counts().asked == 3);
    world.Tick(HeroPlacedAt(98, 100));
    CHECK(client.CorrectionsOfHero() == 1);
    CHECK(world.Hero().Counts().corrected == 2);
    world.Tick(HeroPlacedAt(98, 100));
    CHECK(client.CorrectionsOfHero() == 2);
    CHECK(world.Hero().Counts().corrected == 2);

    // Another entry is another count, as the one of the requests.
    world.Tick(CharacterInformationAt(50, 50));
    CHECK(client.CorrectionsOfHero() == 0);
    CHECK(world.Hero().Counts() == RequestCounts{});
}

namespace {

// The numbers of the summary of the walk, in the order of its line.
struct WalkNumbersOfTest {
    int cells = 0;
    int sent = 0;
    int confirmed = 0;
    int shortened = 0;
    int corrected = 0;
    int unanswered = 0;
    int waiting = 0;
    int corrections = 0;
};

[[nodiscard]] std::string LineOf(const WalkNumbersOfTest& numbers) {
    return "the walk of the hero: cells walked: " + std::to_string(numbers.cells) +
           ", requests sent: " + std::to_string(numbers.sent) +
           ", confirmed: " + std::to_string(numbers.confirmed) +
           ", shortened: " + std::to_string(numbers.shortened) +
           ", corrected: " + std::to_string(numbers.corrected) +
           ", unanswered: " + std::to_string(numbers.unanswered) +
           ", still waiting: " + std::to_string(numbers.waiting) +
           ", corrections of the position: " + std::to_string(numbers.corrections);
}

} // namespace

TEST_CASE("[0009-CA-16] the summary of the walk has the cells, and how each request that left ended") {
    online_run::Run before;
    CHECK(before.client.WalkSummary().empty());

    InTheWorld world;
    const OnlineClient& client = world.run.client;
    WalkNumbersOfTest expected;
    CHECK(client.WalkSummary() == LineOf(expected));
    // An order of 20 steps, in two requests that the server walks whole.
    WalkFar(world, 1);
    expected = {.cells = 1, .sent = 1, .waiting = 1};
    CHECK(client.WalkSummary() == LineOf(expected));
    world.Tick(FirstAnswer());
    expected = {.cells = 1, .sent = 1, .confirmed = 1};
    CHECK(client.WalkSummary() == LineOf(expected));
    world.TicksUntil(110);
    world.Tick(WalkedBetween(kHeroId, 100, 113, 100, 120));
    world.TicksUntil(200);
    REQUIRE(world.Cell() == kFarTarget);
    expected = {.cells = 20, .sent = 2, .confirmed = 2};
    CHECK(client.WalkSummary() == LineOf(expected));
    // One of 10 steps that the server ends after 5.
    world.Order({.x = 100, .y = 130});
    world.Tick();
    world.Tick(WalkedBetween(kHeroId, 100, 120, 100, 125));
    world.TicksUntil(300);
    expected = {.cells = 25, .sent = 3, .confirmed = 2, .shortened = 1};
    CHECK(client.WalkSummary() == LineOf(expected));
    // One that a correction ends in its first step, and a correction that ends none.
    world.Order({.x = 100, .y = 135});
    world.Tick();
    world.Tick(HeroPlacedAt(98, 100));
    expected = {.cells = 26, .sent = 4, .confirmed = 2, .shortened = 1, .corrected = 1, .corrections = 1};
    CHECK(client.WalkSummary() == LineOf(expected));
    world.Tick(HeroPlacedAt(98, 100));
    expected.corrections = 2;
    CHECK(client.WalkSummary() == LineOf(expected));
    // One of 4 steps without an answer: the hero walked them, and is back at the start.
    world.Order({.x = 98, .y = 104});
    world.TicksUntil(world.tick + 260);
    REQUIRE(world.Cell() == GridCell{.x = 98, .y = 100});
    expected.cells = 30;
    expected.sent = 5;
    expected.unanswered = 1;
    CHECK(client.WalkSummary() == LineOf(expected));
    // One that still waits when the connection refuses the next one, which does not leave, and the session
    // ends.
    world.Order({.x = 98, .y = 103});
    world.Tick();
    expected.cells = 31;
    expected.sent = 6;
    expected.waiting = 1;
    CHECK(client.WalkSummary() == LineOf(expected));
    world.run.transport.refuseSends = true;
    world.Order({.x = 100, .y = 101});
    world.TicksUntil(world.tick + 5);
    REQUIRE(world.Status() == OnlineStatus::Failed);
    REQUIRE(world.Hero().Counts().asked == 7);
    CHECK(client.WalkSummary() == LineOf(expected));
}

TEST_CASE("[0009-CA-16] another entry in the world starts the summary of the walk again") {
    InTheWorld world({.x = 250, .y = 100}, MakeGrid({}, {.columns = 300, .rows = 110}));
    // A request that no message can carry, which does not leave, and one that does.
    world.Order({.x = 260, .y = 100});
    world.Tick();
    REQUIRE(world.Hero().Counts().asked == 1);
    CHECK(world.run.client.WalkSummary() == LineOf({}));
    world.Order({.x = 249, .y = 100});
    world.Tick();
    CHECK(world.run.client.WalkSummary() == LineOf({.cells = 1, .sent = 1, .waiting = 1}));
    world.Tick(CharacterInformationAt(50, 50));
    CHECK(world.run.client.WalkSummary() == LineOf({}));
}

TEST_CASE("[0009-CA-14] the client says whether it would take an order, without taking one") {
    online_run::Run before;
    CHECK(before.client.CheckOrder() == OrderOutcome::NotInWorld);
    InTheWorld without(kStart, std::nullopt);
    CHECK(without.run.client.CheckOrder() == OrderOutcome::NoMap);
    InTheWorld world;
    CHECK(world.run.client.CheckOrder() == OrderOutcome::Taken);
    CHECK_FALSE(world.HasOrder());
    world.TicksUntil(3);
    CHECK(world.Requests().empty());
    world.run.transport.Closed("the server went away");
    world.Tick();
    CHECK(world.run.client.CheckOrder() == OrderOutcome::NotInWorld);
}

TEST_CASE("[0009-CA-10] the hero walks what the server tells without a request, from its cell to its end") {
    InTheWorld world;
    WalkFar(world, 10);
    world.run.transport.Message(WalkedBetween(kHeroId, 98, 100, 100, 104));
    // The steps 5, 5, 4 and 4, from the tick 11 on.
    const Cells way{{.x = 98, .y = 100},
                    {.x = 98, .y = 101},
                    {.x = 98, .y = 102},
                    {.x = 99, .y = 103},
                    {.x = 100, .y = 104}};
    world.CheckWalk(way, 300, -10);
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
}

TEST_CASE("[0009-CA-10] the answer to a request that a newer one replaced changes nothing of the new way") {
    InTheWorld world;
    WalkFar(world, 10);
    // A click in the middle of a step: the request leaves in the second half of it, from the cell where the
    // hero is.
    world.Order({.x = 104, .y = 102});
    const Cells way{{.x = 100, .y = 100}, {.x = 100, .y = 101}, {.x = 100, .y = 102}, {.x = 101, .y = 102},
                    {.x = 102, .y = 102}, {.x = 103, .y = 102}, {.x = 104, .y = 102}};
    world.CheckWalk(way, 13);
    world.Tick();
    CHECK(world.Requests() ==
          std::vector<Bytes>{FirstRequest(), Make({0xC1, 0x08, 0xD4, 0x64, 0x66, 0x34, 0x33, 0x33})});
    SUBCASE("walked whole") {
        world.run.transport.Message(FirstAnswer());
    }
    SUBCASE("with an earlier end") {
        world.run.transport.Message(WalkedBetween(kHeroId, 100, 100, 100, 101));
    }
    world.CheckWalk(way, 20);
    CHECK(world.HasOrder());
    world.run.transport.Message(WalkedBetween(kHeroId, 100, 102, 104, 102));
    world.CheckWalk(way, 200);
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Hero().Counts() == RequestCounts{.asked = 2, .confirmed = 2});
}

TEST_CASE(
    "[0009-CA-10] without an answer for 10 seconds, the hero goes back to the last cell that the server "
    "confirmed, with a warning, and the order ends") {
    InTheWorld world;
    const auto warnings = [&world] {
        int count = 0;
        for (const auto& entry : world.run.sink.Entries()) {
            if (entry.message == kNoAnswer) {
                CHECK(entry.level == nexum::debug::LogLevel::Warning);
                CHECK(entry.category == "online");
                ++count;
            }
        }
        return count;
    };
    // The request goes in the tick 1, and 10 seconds are 250 ticks. The hero stands at its end since the tick
    // 109.
    WalkFar(world, 250);
    CHECK(world.Cell() == kFirstEnd);
    CHECK(world.HasOrder());
    CHECK(warnings() == 0);
    world.Tick();
    CHECK(world.Cell() == kStart);
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    CHECK(warnings() == 1);
    world.TicksUntil(300);
    CHECK(world.Cell() == kStart);
    CHECK(warnings() == 1);
    CHECK(world.Requests().size() == 1);
    CHECK(world.Status() == OnlineStatus::Running);
}

TEST_CASE("[0009-CA-10] a session that falls in the middle of a walk leaves the hero on the cell where they "
          "are, and takes no order any more") {
    InTheWorld world;
    WalkFar(world, 10);
    world.run.transport.Closed("the server went away");
    world.Tick();
    REQUIRE(world.Status() == OnlineStatus::Failed);
    // On the way from (100, 101) to (100, 102), whose step ends in the tick 17.
    CHECK_FALSE(world.HasOrder());
    CHECK(world.run.client.OrderWalk(kFarTarget) == OrderOutcome::NotInWorld);
    while (world.tick < 60) {
        CHECK(world.Cell() == GridCell{.x = 100, .y = 102});
        CHECK(world.Stands() == (world.tick >= 17));
        world.Tick();
    }
    CHECK(world.Requests().size() == 1);
}

TEST_CASE("[0009-CA-10] an event that waited for a tick when the session fell still reaches the hero, who "
          "then stands") {
    InTheWorld world;
    WalkFar(world, 10);
    // A frame without a tick, and the fall in the next one.
    world.run.transport.Message(WalkedBetween(kHeroId, 98, 100, 98, 104));
    world.run.Frame(1.11);
    CHECK(world.run.client.PendingEvents() == 1);
    world.run.transport.Closed("the server went away");
    world.Tick();
    CHECK(world.Status() == OnlineStatus::Failed);
    // The walk that the server told ends before its first step.
    for (int tick = 0; tick < 60; ++tick) {
        CHECK(world.Cell() == GridCell{.x = 98, .y = 100});
        CHECK(world.Stands());
        world.Tick();
    }
}

TEST_CASE("[0009-CA-10] another entry in the world is another walk") {
    InTheWorld world;
    WalkFar(world, 10);
    SUBCASE("on the same map, which stays") {
        world.Tick(CharacterInformationAt(50, 50));
        CHECK_FALSE(world.run.client.NeedsMapOfHero());
    }
    SUBCASE("on another map, which the client does not have yet") {
        world.Tick(CharacterInformationAt(50, 50, 2));
        CHECK(world.run.client.NeedsMapOfHero());
        CHECK(world.run.client.OrderWalk({.x = 50, .y = 51}) == OrderOutcome::NoMap);
        world.run.client.SetMapOfHero(MakeGrid());
        CHECK_FALSE(world.run.client.NeedsMapOfHero());
        // Once more on this map, which now stays too.
        world.Tick(CharacterInformationAt(50, 50, 2));
        CHECK_FALSE(world.run.client.NeedsMapOfHero());
    }
    CHECK(world.Cell() == GridCell{.x = 50, .y = 50});
    CHECK(world.Stands());
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Hero().Counts() == RequestCounts{});
    world.TicksUntil(200);
    // The server showed the hero on the map before, but not since this entry, so an order waits again.
    world.Order({.x = 50, .y = 51});
    world.Tick();
    CHECK(world.Requests().size() == 1);
    world.Tick(HeroEnteredAt(50, 50, 50, 50));
    REQUIRE(world.Requests().size() == 2);
    CHECK(world.Requests().back() == Make({0xC1, 0x07, 0xD4, 0x32, 0x32, 0x51, 0x50}));
}

TEST_CASE("[0009-CA-10] an order given right after the entry waits until the server shows the hero on the "
          "map, and nothing of it is lost") {
    // As the OpenMU 0.10.1 did in slice 9: the map of the hero was open and the order given before the server
    // told that the hero was on it, some messages after their data.
    online_run::Run run;
    run.character = CharacterInformationAt(100, 100);
    run.WalkToTheWorld();
    double now = 0.7;
    run.client.Tick(Seconds{now});
    run.client.SetMapOfHero(MakeGrid());
    const std::size_t sentBefore = run.transport.sent.size();
    const auto requests = [&run, sentBefore] {
        const auto first = run.transport.sent.begin() + static_cast<std::ptrdiff_t>(sentBefore);
        return std::vector<Bytes>{first, run.transport.sent.end()};
    };
    const auto tick = [&run, &now] {
        now += 0.04;
        run.Frame(now);
        run.client.Tick(Seconds{now});
    };
    const auto hero = [&run]() -> const mu::rules::HeroWalk& { return *run.client.WalkOfHero(); };
    CHECK(run.client.CheckOrder() == OrderOutcome::Taken);
    REQUIRE(run.client.OrderWalk({.x = 90, .y = 90}) == OrderOutcome::Taken);
    tick();
    // The newer order takes its place, and the others in view do not start it.
    REQUIRE(run.client.OrderWalk(kFarTarget) == OrderOutcome::Taken);
    run.transport.Message(NpcEnteredAt(120, 120, 120, 120));
    run.transport.Message(PlayerEnteredAt(kPlayerId, 103, 100, 103, 100));
    // Longer than a request may wait for its answer: there is none that waits.
    for (int waited = 0; waited < 300; ++waited) {
        tick();
    }
    CHECK(requests().empty());
    CHECK(hero().Walk().Cell() == kStart);
    CHECK_FALSE(hero().Walk().IsWalking());
    CHECK(hero().Target() == kFarTarget);
    CHECK(hero().Counts() == RequestCounts{});

    SUBCASE("on the cell of their data") {
        run.transport.Message(HeroEnteredAt(100, 100, 100, 100));
        tick();
        CHECK(requests() == std::vector<Bytes>{FirstRequest()});
        run.transport.Message(FirstAnswer());
        tick();
        CHECK(hero().Counts() == RequestCounts{.asked = 1, .confirmed = 1});
        CHECK(hero().Target() == kFarTarget);
    }
    SUBCASE("on another cell, from which the hero goes") {
        run.transport.Message(HeroEnteredAt(100, 107, 100, 107));
        tick();
        CHECK(requests() == std::vector<Bytes>{Make({0xC1, 0x0D, 0xD4, 0x64, 0x6B, 0x5D, 0x55, 0x55, 0x55,
                                                     0x55, 0x55, 0x55, 0x50})});
        CHECK(hero().Walk().Cell() == GridCell{.x = 100, .y = 108});
    }
    CHECK(run.client.CorrectionsOfHero() == 0);
}

TEST_CASE("[0009-CA-10] the hero who comes into view is where the server says, standing or on a walk") {
    InTheWorld world;
    SUBCASE("on the cell of their data, as in the first entry") {
        world.Tick(HeroEnteredAt(100, 100, 100, 100));
        CHECK(world.Cell() == kStart);
        CHECK(world.Stands());
    }
    SUBCASE("on another cell") {
        WalkFar(world, 10);
        world.Tick(HeroEnteredAt(90, 90, 90, 90));
        CHECK(world.Cell() == GridCell{.x = 90, .y = 90});
        CHECK(world.Stands());
        CHECK_FALSE(world.HasOrder());
    }
    SUBCASE("on their way to another one") {
        world.run.transport.Message(HeroEnteredAt(90, 90, 90, 94));
        world.CheckWalk(Column(90, 90, 94), 60);
        CHECK(world.Stands());
    }
}

TEST_CASE("[0009-CA-10] what the server tells about another one does not move the hero") {
    InTheWorld world;
    world.Tick(NpcEnteredAt(120, 120, 120, 120));
    CHECK(world.Cell() == kStart);
    world.Tick(WalkedBetween(kNpcId, 120, 120, 125, 120));
    CHECK(world.Cell() == kStart);
    CHECK(world.Stands());
    // The correction of the live server is always of the hero, and the event has an id.
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    online_run::ScriptedServer server;
    server.batches = {{world_events::Hero(), world_events::Monster(world_events::kMonster, 14, {150, 150}),
                       mu::world::PositionCorrected{.id = world_events::kMonster, .position = {151, 151}}}};
    OnlineClient client(server, log, std::nullopt);
    client.TakeEvents(Seconds{0.1});
    client.Tick(Seconds{0.1});
    REQUIRE(client.WalkOfHero() != nullptr);
    CHECK(client.WalkOfHero()->Walk().Cell() == GridCell{.x = 145, .y = 123});
}

TEST_CASE("[0009-CA-10] an event of an older epoch does not move the hero") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    online_run::ScriptedServer server;
    server.batches = {{world_events::Hero()},
                      {mu::world::PositionCorrected{.id = world_events::kHero, .position = {10, 10}}}};
    OnlineClient client(server, log, std::nullopt);
    CHECK(client.WalkOfHero() == nullptr);
    client.TakeEvents(Seconds{0.1});
    client.Tick(Seconds{0.1});
    client.TakeEvents(Seconds{0.2});
    server.epoch = mu::session::SessionEpoch{2};
    client.Tick(Seconds{0.2});
    CHECK(client.DroppedEvents() == 1);
    REQUIRE(client.WalkOfHero() != nullptr);
    CHECK(client.WalkOfHero()->Walk().Cell() == GridCell{.x = 145, .y = 123});
}

TEST_CASE("[0009-CA-10] a walk that starts or ends outside the map takes the hero to its end at once") {
    InTheWorld world(kStart, MakeGrid({}, {.columns = 120, .rows = 110}));
    struct Told {
        std::string_view what;
        Bytes message;
        GridCell end;
    };
    const std::vector<Told> told{
        {.what = "the end past the last column",
         .message = WalkedBetween(kHeroId, 100, 100, 120, 100),
         .end = {.x = 120, .y = 100}},
        {.what = "the start past the last row",
         .message = WalkedBetween(kHeroId, 100, 110, 100, 104),
         .end = {.x = 100, .y = 104}},
        {.what = "both far away",
         .message = WalkedBetween(kHeroId, 250, 250, 255, 255),
         .end = {.x = 255, .y = 255}},
    };
    for (const Told& one : told) {
        CAPTURE(one.what);
        world.Tick(one.message);
        CHECK(world.Cell() == one.end);
        CHECK(world.Stands());
    }
    // Outside the map, there is no way to anywhere: the order ends, and nothing leaves.
    world.Order(kStart);
    world.Tick();
    CHECK_FALSE(world.HasOrder());
    CHECK(world.Requests().empty());
    CHECK(world.Status() == OnlineStatus::Running);
}

TEST_CASE(
    "[0009-CA-11] without the map of the hero, no order is taken, and the hero goes at once to where the "
    "server walks them") {
    InTheWorld world(kStart, std::nullopt);
    CHECK(world.run.client.NeedsMapOfHero());
    CHECK(world.run.client.OrderWalk(kFarTarget) == OrderOutcome::NoMap);
    world.TicksUntil(5);
    CHECK_FALSE(world.HasOrder());
    world.Tick(WalkedBetween(kHeroId, 100, 100, 100, 104));
    CHECK(world.Cell() == GridCell{.x = 100, .y = 104});
    CHECK(world.Stands());

    // The order of before the map is not remembered, and a new one goes.
    world.run.client.SetMapOfHero(MakeGrid());
    world.TicksUntil(10);
    CHECK(world.Requests().empty());
    world.Order({.x = 100, .y = 105});
    world.Tick();
    CHECK(world.Requests() == std::vector<Bytes>{Make({0xC1, 0x07, 0xD4, 0x64, 0x68, 0x51, 0x50})});
}

TEST_CASE(
    "[0009-CA-11] the client keeps the first map of the hero that it gets, and asks for none before the "
    "world") {
    online_run::Run before;
    CHECK_FALSE(before.client.NeedsMapOfHero());
    before.client.SetMapOfHero(MakeGrid());
    CHECK(before.client.OrderWalk(kStart) == OrderOutcome::NotInWorld);
    before.WalkToTheWorld();
    // The data of the character waits for its tick.
    CHECK(before.client.OrderWalk(kStart) == OrderOutcome::NotInWorld);
    before.client.Tick(Seconds{0.7});
    // The map of before the world was not kept: nobody knew of which map it was.
    CHECK(before.client.NeedsMapOfHero());
    CHECK(before.client.OrderWalk(kStart) == OrderOutcome::NoMap);

    // Another one, in the middle of an order, with walls all over it.
    InTheWorld world;
    WalkFar(world, 10);
    world.run.client.SetMapOfHero(MakeGrid({{.left = 0, .right = 255, .top = 0, .bottom = 255}}));
    world.CheckWalk(Column(100, 100, 113), 20);
    world.Order({.x = 104, .y = 103});
    world.TicksUntil(22);
    CHECK(world.Requests().back() == Make({0xC1, 0x08, 0xD4, 0x64, 0x67, 0x34, 0x33, 0x33}));
}

TEST_CASE("[0009-CA-11] a request goes around the walls and around who is in view, but not around the hero") {
    constexpr GridCell kBeside{.x = 105, .y = 100};
    // The bytes of the straight way and of the one that ends beside whoever is on the target, at (104, 99).
    const Bytes straight = Make({0xC1, 0x09, 0xD4, 0x64, 0x64, 0x35, 0x33, 0x33, 0x30});
    const Bytes beside = Make({0xC1, 0x08, 0xD4, 0x64, 0x64, 0x34, 0x23, 0x33});
    SUBCASE("a wall") {
        InTheWorld world(kStart, MakeGrid({{.left = 102, .right = 102, .top = 98, .bottom = 102}}));
        world.Order({.x = 104, .y = 100});
        world.Tick();
        CHECK(world.Requests() ==
              std::vector<Bytes>{Make({0xC1, 0x09, 0xD4, 0x64, 0x64, 0x46, 0x12, 0x24, 0x54})});
    }
    SUBCASE("someone who was in view before the map came, for the very next tick") {
        InTheWorld world(kStart, std::nullopt);
        world.Tick(NpcEnteredAt(105, 100, 105, 100));
        world.run.client.SetMapOfHero(MakeGrid());
        world.Order(kBeside);
        world.Tick();
        CHECK(world.Requests() == std::vector<Bytes>{beside});
    }
    SUBCASE("someone who walks, on the cell where they are now, and not on the one where they go") {
        InTheWorld world;
        world.Tick(NpcEnteredAt(102, 100, 105, 100));
        REQUIRE(world.CellOf(kNpcId) == GridCell{.x = 103, .y = 100});
        world.Order(kBeside);
        world.Tick();
        // The steps 2, 3, 3, 3 and 4: around (103, 100) and to the target.
        CHECK(world.Requests() ==
              std::vector<Bytes>{Make({0xC1, 0x09, 0xD4, 0x64, 0x64, 0x45, 0x23, 0x33, 0x40})});
    }
    SUBCASE("someone who walked, on the cell where they arrived") {
        InTheWorld world;
        world.Tick(NpcEnteredAt(102, 100, 105, 100));
        world.TicksUntil(30);
        REQUIRE(world.Stands(kNpcId));
        world.Order(kBeside);
        world.Tick();
        CHECK(world.Requests() == std::vector<Bytes>{beside});
    }
    SUBCASE("someone who comes in the tick of the request counts from the next one on") {
        InTheWorld world;
        world.Order(kBeside);
        world.Tick(NpcEnteredAt(105, 100, 105, 100));
        CHECK(world.Requests() == std::vector<Bytes>{straight});
    }
    SUBCASE("someone who left") {
        InTheWorld world;
        world.Tick(NpcEnteredAt(105, 100, 105, 100));
        world.Tick(NpcLeftTheView());
        world.Order(kBeside);
        world.Tick();
        CHECK(world.Requests() == std::vector<Bytes>{straight});
    }
    SUBCASE("the hero, whom the server walks to the middle of the way") {
        InTheWorld world;
        world.Tick(HeroEnteredAt(100, 100, 100, 100));
        world.Order(kFirstEnd);
        world.Tick();
        world.Tick(FirstAnswer());
        world.TicksUntil(41);
        REQUIRE(world.Cell() == GridCell{.x = 100, .y = 105});
        // Straight through (100, 113), where the view has the hero.
        world.Order({.x = 100, .y = 118});
        world.Tick();
        CHECK(world.Requests().back() ==
              Make({0xC1, 0x0D, 0xD4, 0x64, 0x69, 0x5D, 0x55, 0x55, 0x55, 0x55, 0x55, 0x55, 0x50}));
    }
}

TEST_CASE("[0009-CA-11] the fifth order waits until the server answers one of the four before it") {
    InTheWorld world;
    // The cell where the hero was when the request with this number went, at most one step after now.
    const auto cellOfRequest = [&world](std::size_t number) {
        GridCell cell = world.Cell();
        for (int tick = 0; tick < 12 && world.Requests().size() < number; ++tick) {
            cell = world.Cell();
            world.Tick();
        }
        REQUIRE(world.Requests().size() == number);
        return cell;
    };
    std::size_t requests = 0;
    for (const GridCell target : {GridCell{.x = 100, .y = 105}, GridCell{.x = 105, .y = 100},
                                  GridCell{.x = 100, .y = 95}, GridCell{.x = 95, .y = 100}}) {
        world.Order(target);
        ++requests;
        static_cast<void>(cellOfRequest(requests));
    }
    world.Order({.x = 97, .y = 97});
    // More than two steps, with the second half of each one.
    world.TicksUntil(world.tick + 20);
    CHECK(world.Requests().size() == 4);
    CHECK(world.HasOrder());
    CHECK_FALSE(world.Stands());
    world.run.transport.Message(WalkedBetween(kHeroId, 100, 100, 100, 105));
    const GridCell cell = cellOfRequest(5);
    const std::vector<Bytes> sent = world.Requests();
    // It starts from the cell where the hero was.
    CHECK(sent.back().at(3) == static_cast<std::byte>(cell.x));
    CHECK(sent.back().at(4) == static_cast<std::byte>(cell.y));
}

TEST_CASE("[0009-CA-11] a walk through a cell that no request can name does not leave, and the hero stands") {
    InTheWorld world({.x = 250, .y = 100}, MakeGrid({}, {.columns = 300, .rows = 110}));
    world.Order({.x = 260, .y = 100});
    world.Tick();
    CHECK(world.Requests().empty());
    CHECK(world.run.LogHas(
        "the walk did not leave: the walk goes through the cell (256, 100), outside the cells "
        "from 0 to 255 of a map"));
    CHECK_FALSE(world.HasOrder());
    world.TicksUntil(20);
    CHECK(world.Cell() == GridCell{.x = 250, .y = 100});
    CHECK(world.Stands());
    CHECK(world.Requests().empty());
    // The session goes on.
    CHECK(world.Status() == OnlineStatus::Running);
    world.Order({.x = 249, .y = 100});
    world.Tick();
    CHECK(world.Requests() == std::vector<Bytes>{Make({0xC1, 0x07, 0xD4, 0xFA, 0x64, 0x71, 0x70})});
}

TEST_CASE(
    "[0009-CA-12] a request that the connection refuses ends the session, and the hero does not walk it") {
    InTheWorld world;
    GridCell cell = kStart;
    int asksAt = 1;
    int standsAt = 1;
    SUBCASE("with the hero standing") {}
    SUBCASE("with the hero on another way, who ends the step") {
        WalkFar(world, 10);
        cell = {.x = 100, .y = 102};
        // The second half of the step.
        asksAt = 14;
        standsAt = 17;
    }
    const std::size_t requests = world.Requests().size();
    world.run.transport.refuseSends = true;
    world.Order({.x = 105, .y = 105});
    world.TicksUntil(asksAt - 1);
    CHECK(world.Status() == OnlineStatus::Running);
    world.Tick();
    CHECK(world.Status() == OnlineStatus::Failed);
    CHECK(world.run.server.Status().reason ==
          "could not send to the Game Server: the outgoing queue is full");
    CHECK_FALSE(world.HasOrder());
    while (world.tick < 60) {
        CHECK(world.Cell() == cell);
        CHECK(world.Stands() == (world.tick >= standsAt));
        world.Tick();
    }
    CHECK(world.Requests().size() == requests);
}

TEST_CASE("[0009-CA-12] the end of the session takes the last events, and sends no order that was waiting") {
    InTheWorld world;
    world.Order(kFarTarget);
    world.run.transport.Message(HeroPlacedAt(98, 100));
    world.run.Frame(0.8);
    // The three parts of the tick that the end runs, in its order (App/Private/ClientSession.cpp). The end
    // itself, with its window, is in MapSessionTest.cpp.
    world.run.client.ApplyEvents();
    world.run.client.RepeatCommands();
    world.run.client.EndTick(Seconds{0.8});
    CHECK(world.run.client.PendingEvents() == 0);
    CHECK(world.Cell() == GridCell{.x = 98, .y = 100});
    CHECK(world.Requests().empty());
}

TEST_CASE(
    "[0009-CA-15] another player walks the example of the plan, tick by tick, and the view of the world "
    "keeps only what the server said") {
    InTheWorld world;
    world.Tick(PlayerEnteredAt(kPlayerId, 133, 104, 133, 104));
    CHECK(world.CellOf(kPlayerId) == GridCell{.x = 133, .y = 104});
    CHECK(world.Stands(kPlayerId));

    world.run.transport.Message(WalkedBetween(kPlayerId, 133, 104, 134, 101));
    const Cells way{{.x = 133, .y = 104}, {.x = 133, .y = 103}, {.x = 133, .y = 102}, {.x = 134, .y = 101}};
    for (int tick = 1; tick <= 60; ++tick) {
        CAPTURE(tick);
        world.Tick();
        REQUIRE(world.CellOf(kPlayerId) == CellAfter(way, tick));
        // The steps end in the ticks 9, 17 and 29.
        REQUIRE(world.Stands(kPlayerId) == (tick >= 29));
    }
    const mu::world::WorldObject* const object = world.run.client.View().Find({kPlayerId});
    REQUIRE(object != nullptr);
    CHECK(object->position == mu::world::Cell{.x = 133, .y = 104});
    CHECK(object->target == mu::world::Cell{.x = 134, .y = 101});
    // Nothing of it moved the hero or left for the server.
    CHECK(world.Cell() == kStart);
    CHECK(world.Requests().empty());
}

TEST_CASE("[0009-CA-15] whoever comes into view on a walk goes on with it, and whoever leaves is gone") {
    InTheWorld world;
    world.run.transport.Message(NpcEnteredAt(120, 120, 124, 121));
    world.run.transport.Message(PlayerEnteredAt(kPlayerId, 90, 90, 90, 94));
    // The steps 3, 3, 3 and 4 of the plan, and 4 straight ones.
    const Cells ofNpc{{.x = 120, .y = 120},
                      {.x = 121, .y = 120},
                      {.x = 122, .y = 120},
                      {.x = 123, .y = 120},
                      {.x = 124, .y = 121}};
    const Cells ofPlayer = Column(90, 90, 94);
    while (world.tick < 20) {
        world.Tick();
        CAPTURE(world.tick);
        REQUIRE(world.CellOf(kNpcId) == CellAfter(ofNpc, world.tick));
        REQUIRE(world.CellOf(kPlayerId) == CellAfter(ofPlayer, world.tick));
    }
    world.Tick(NpcLeftTheView());
    CHECK(world.run.client.WalkOf({kNpcId}) == nullptr);
    while (world.tick < 60) {
        world.Tick();
        REQUIRE(world.CellOf(kPlayerId) == CellAfter(ofPlayer, world.tick));
    }
    CHECK(world.Stands(kPlayerId));
    // A walk of someone who is not in view is nobody's.
    world.Tick(WalkedBetween(kNpcId, 120, 120, 124, 121));
    CHECK(world.run.client.WalkOf({kNpcId}) == nullptr);
    // The same id comes back on another cell, as another monster may.
    world.Tick(NpcEnteredAt(60, 61, 60, 61));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 60, .y = 61});
    CHECK(world.Stands(kNpcId));
}

TEST_CASE("[0009-CA-15] an object that the server sends again, standing, is there at once, as after a jump") {
    InTheWorld world;
    world.Tick(NpcEnteredAt(120, 120, 125, 120));
    world.TicksUntil(12);
    REQUIRE(world.CellOf(kNpcId) == GridCell{.x = 122, .y = 120});
    world.Tick(NpcEnteredAt(110, 115, 110, 115));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 110, .y = 115});
    CHECK(world.Stands(kNpcId));
}

TEST_CASE(
    "[0009-CA-15] without the map, the others go at once to where the server walks them, and step by step "
    "from the first walk after it comes") {
    InTheWorld world(kStart, std::nullopt);
    world.Tick(NpcEnteredAt(120, 120, 124, 120));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 120});
    CHECK(world.Stands(kNpcId));
    world.Tick(WalkedBetween(kNpcId, 124, 120, 124, 125));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 125});
    CHECK(world.Stands(kNpcId));

    // The map comes: whoever is at the end of the walk stays there.
    world.run.client.SetMapOfHero(MakeGrid());
    world.Tick();
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 125});
    CHECK(world.Stands(kNpcId));
    const int before = world.tick;
    world.run.transport.Message(WalkedBetween(kNpcId, 124, 125, 124, 121));
    const Cells way = Column(124, 125, 121);
    while (world.tick < before + 40) {
        world.Tick();
        CAPTURE(world.tick);
        REQUIRE(world.CellOf(kNpcId) == CellAfter(way, world.tick - before));
    }

    // Another map of the hero, which the client does not have: who walked goes to the end of the way, and the
    // next walk ends at once again.
    world.Tick(WalkedBetween(kNpcId, 124, 121, 124, 125));
    world.Tick(CharacterInformationAt(50, 50, 2));
    REQUIRE(world.run.client.NeedsMapOfHero());
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 122});
    world.TicksUntil(world.tick + 40);
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 125});
    world.Tick(WalkedBetween(kNpcId, 124, 125, 124, 121));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 124, .y = 121});
    CHECK(world.Stands(kNpcId));
}

TEST_CASE("[0009-CA-15] a walk of somebody else with a cell outside the map ends at once on its last cell") {
    InTheWorld world(kStart, MakeGrid({}, {.columns = 120, .rows = 110}));
    world.Tick(PlayerEnteredAt(kPlayerId, 90, 90, 90, 90));
    // Inside the map, the same player goes step by step.
    world.Tick(WalkedBetween(kPlayerId, 90, 90, 94, 90));
    REQUIRE(world.CellOf(kPlayerId) == GridCell{.x = 91, .y = 90});
    REQUIRE_FALSE(world.Stands(kPlayerId));
    struct Told {
        std::string_view what;
        Bytes message;
        GridCell end;
    };
    const std::vector<Told> told{
        {.what = "the end past the last column",
         .message = WalkedBetween(kPlayerId, 100, 100, 120, 100),
         .end = {.x = 120, .y = 100}},
        {.what = "the start past the last row",
         .message = WalkedBetween(kPlayerId, 100, 110, 100, 104),
         .end = {.x = 100, .y = 104}},
        {.what = "both far away",
         .message = WalkedBetween(kPlayerId, 250, 250, 255, 255),
         .end = {.x = 255, .y = 255}},
        {.what = "coming into view outside",
         .message = PlayerEnteredAt(kPlayerId, 200, 200, 204, 200),
         .end = {.x = 204, .y = 200}},
    };
    for (const Told& one : told) {
        CAPTURE(one.what);
        world.Tick(one.message);
        CHECK(world.CellOf(kPlayerId) == one.end);
        CHECK(world.Stands(kPlayerId));
    }
    CHECK(world.Status() == OnlineStatus::Running);
}

TEST_CASE("[0009-CA-15] the others go around each other, but not around their own mark nor around the hero") {
    InTheWorld world;
    // The hero stands at (100, 100), in the middle of the way of the monster.
    world.run.transport.Message(HeroEnteredAt(100, 100, 100, 100));
    world.Tick(NpcEnteredAt(98, 100, 98, 100));
    world.run.transport.Message(WalkedBetween(kNpcId, 98, 100, 102, 100));
    const Cells straight{{.x = 98, .y = 100},
                         {.x = 99, .y = 100},
                         {.x = 100, .y = 100},
                         {.x = 101, .y = 100},
                         {.x = 102, .y = 100}};
    while (world.tick < 41) {
        world.Tick();
        CAPTURE(world.tick);
        REQUIRE(world.CellOf(kNpcId) == CellAfter(straight, world.tick - 1));
    }
    // The server has the monster a cell behind the one where it is marked, and it goes over that one.
    world.Tick(WalkedBetween(kNpcId, 101, 100, 105, 100));
    CHECK(world.CellOf(kNpcId) == GridCell{.x = 102, .y = 100});
    world.TicksUntil(100);
    REQUIRE(world.CellOf(kNpcId) == GridCell{.x = 105, .y = 100});

    // A player from (103, 100) to (107, 100) goes around it, by the steps 2, 3, 3 and 4.
    world.Tick(PlayerEnteredAt(kPlayerId, 103, 100, 107, 100));
    const Cells around{{.x = 103, .y = 100},
                       {.x = 104, .y = 99},
                       {.x = 105, .y = 99},
                       {.x = 106, .y = 99},
                       {.x = 107, .y = 100}};
    while (world.tick < 150) {
        CAPTURE(world.tick);
        REQUIRE(world.CellOf(kPlayerId) == CellAfter(around, world.tick - 100));
        world.Tick();
    }
}

TEST_CASE(
    "[0009-CA-15] the others end their walks after the session falls, on the cell that the server said") {
    InTheWorld world;
    world.run.transport.Message(PlayerEnteredAt(kPlayerId, 90, 90, 90, 94));
    const Cells way = Column(90, 90, 94);
    world.TicksUntil(5);
    world.run.transport.Closed("the server went away");
    while (world.tick < 60) {
        world.Tick();
        CAPTURE(world.tick);
        REQUIRE(world.CellOf(kPlayerId) == CellAfter(way, world.tick));
    }
    CHECK(world.Status() == OnlineStatus::Failed);
    CHECK(world.Stands(kPlayerId));
}

TEST_CASE("[0009-CA-15] a correction moves only its own object, and the hero is never one of the others") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    online_run::ScriptedServer server;
    server.state = ServerState::InWorld;
    OnlineClient client(server, log, std::nullopt);
    double now = 0.0;
    const auto tick = [&client, &now] {
        now += 0.04;
        client.TakeEvents(Seconds{now});
        client.Tick(Seconds{now});
    };
    // A tick that brings these events.
    const auto tickWith = [&server, &tick](std::vector<mu::world::WorldEvent> events) {
        server.batches.push_back(std::move(events));
        tick();
    };
    const auto cellOf = [&client](mu::world::ObjectId id) {
        const nexum::gridrpg::GridWalk* const walk = client.WalkOf(id);
        REQUIRE(walk != nullptr);
        return walk->Cell();
    };
    // The object of the hero comes before their data, as in no real session.
    tickWith({world_events::Player(world_events::kHero, "test0Dk", {30, 30}),
              world_events::Monster(world_events::kMonster, 14, {150, 150})});
    CHECK(cellOf(world_events::kHero) == GridCell{.x = 30, .y = 30});
    CHECK(cellOf(world_events::kMonster) == GridCell{.x = 150, .y = 150});
    tickWith({world_events::Hero()});
    REQUIRE(client.WalkOfHero() != nullptr);
    CHECK(client.WalkOf(world_events::kHero) == &client.WalkOfHero()->Walk());
    CHECK(cellOf(world_events::kHero) == GridCell{.x = 145, .y = 123});
    client.SetMapOfHero(MakeGrid());

    tickWith({mu::world::ObjectStartedWalking{
        .id = world_events::kMonster, .source = {150, 150}, .target = {155, 150}}});
    CHECK(cellOf(world_events::kMonster) == GridCell{.x = 151, .y = 150});
    tickWith({mu::world::PositionCorrected{.id = world_events::kMonster, .position = {160, 160}}});
    CHECK(cellOf(world_events::kMonster) == GridCell{.x = 160, .y = 160});
    CHECK(cellOf(world_events::kHero) == GridCell{.x = 145, .y = 123});
    tickWith({mu::world::PositionCorrected{.id = {0x0999}, .position = {10, 10}}});
    CHECK(client.WalkOf({0x0999}) == nullptr);

    // Nobody is left on the cell where the object of the hero came: the monster goes straight over it.
    server.batches.push_back({mu::world::ObjectStartedWalking{
        .id = world_events::kMonster, .source = {28, 30}, .target = {32, 30}}});
    const Cells over{
        {.x = 28, .y = 30}, {.x = 29, .y = 30}, {.x = 30, .y = 30}, {.x = 31, .y = 30}, {.x = 32, .y = 30}};
    for (int walked = 1; walked <= 40; ++walked) {
        tick();
        CAPTURE(walked);
        REQUIRE(cellOf(world_events::kMonster) == CellAfter(over, walked));
    }

    // The hero is still the hero when their object leaves the view.
    tickWith({mu::world::ObjectStartedWalking{
        .id = world_events::kHero, .source = {145, 123}, .target = {145, 130}}});
    CHECK(cellOf(world_events::kHero) == GridCell{.x = 145, .y = 124});
    tickWith({mu::world::ObjectLeft{.id = world_events::kHero}});
    CHECK(cellOf(world_events::kHero) == GridCell{.x = 145, .y = 124});
    CHECK(client.WalkOf(world_events::kHero) == &client.WalkOfHero()->Walk());
}
