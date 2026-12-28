// The round of --walk (Mu/MapTool/WalkRound.hpp, CA-16 of slice 9): the character that goes from one point to
// the next and around them again, with the online client and a server of test that answers each request
// (WalkingWorld.hpp); a point that it does not reach, what the server says otherwise, a click of the player
// in the middle, and when no order may go. What it does in the window of MuClient, with the options of the
// command line and the bytes that leave, is in MapSessionTest.cpp.
//
// The ticks come from the numbers of the plan ("Comportamento: o ritmo dos passos"): from standing, 4
// straight steps end in the tick 34, 2 in the tick 17, and 2 straight steps with 2 by the corner in the tick
// 41. An order is over in the tick after the character arrives, and the next one goes in the tick after that.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "Mu/MapTool/WalkRound.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

#include "WalkTestMap.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using mu::maptool::WalkRound;
using mu::online::OrderOutcome;
using mu::online::ServerState;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using walk_test_map::MakeGrid;
using world_events::kHero;
using world_events::kMonster;

using Cells = std::vector<GridCell>;
using Lines = std::vector<std::string>;

constexpr GridCell kStart{.x = 100, .y = 100};
constexpr world::Cell kStartOfHero{100, 100};

// A request that reached the server: the tick in which it left and its two ends.
struct Request {
    int tick = 0;
    GridCell from;
    GridCell to;

    friend bool operator==(const Request&, const Request&) = default;
};
using Requests = std::vector<Request>;

[[nodiscard]] std::string LineOfMissed(const std::string& point, const std::string& stopped) {
    return "the character did not reach the point " + point + " of its round and stopped at " + stopped +
           ": the round goes on";
}

// The character at (100, 100), with the round around these points, on a map that the client has, or does not
// have yet. The ticks go from 1.
struct RoundOfTest {
    walking_world::WalkingWorld walks;
    WalkRound round;
    Requests requests;
    int tick = 0;
    // Whether the server walks each request whole, in the tick after it left.
    bool answers = true;

    explicit RoundOfTest(const Cells& points, std::optional<AttributeGrid> map = MakeGrid())
        : round(walks.client, points, walks.log) {
        world::HeroLoaded hero = world_events::Hero();
        hero.position = kStartOfHero;
        walks.Tick({hero, world_events::Player(kHero, "test0Dk", kStartOfHero)});
        if (map) {
            walks.GiveTheMap(*std::move(map));
        }
    }

    // A tick of the program: the round, and then the client, with these events before the answers.
    void Tick(std::vector<world::WorldEvent> events = {}) {
        for (const world::ObjectStartedWalking& answer : std::exchange(m_answers, {})) {
            events.emplace_back(answer);
        }
        round.Follow();
        walks.Tick(std::move(events));
        ++tick;
        for (const auto& order : std::exchange(walks.server.orders, {})) {
            std::array<GridCell, world::WalkCommand::kMostCells> room{};
            const auto cells = order.command.CellsIn(room);
            requests.push_back({.tick = tick, .from = cells.front(), .to = cells.back()});
            if (answers) {
                m_answers.push_back({.id = kHero,
                                     .source = order.command.Source(),
                                     .target = {static_cast<std::uint8_t>(cells.back().x),
                                                static_cast<std::uint8_t>(cells.back().y)}});
            }
        }
    }
    void TicksUntil(int last) {
        while (tick < last) {
            Tick();
        }
    }

    // What a click of the player does, between two ticks.
    void Click(GridCell cell) { REQUIRE(walks.client.OrderWalk(cell) == OrderOutcome::Taken); }

    [[nodiscard]] const mu::rules::HeroWalk& Hero() const { return *walks.client.WalkOfHero(); }
    [[nodiscard]] GridCell Cell() const { return Hero().Walk().Cell(); }
    [[nodiscard]] bool Stands() const { return !Hero().Walk().IsWalking(); }

    // The cells where the requests end, in their order.
    [[nodiscard]] Cells Ends() const {
        Cells ends;
        for (const Request& request : requests) {
            ends.push_back(request.to);
        }
        return ends;
    }

    // What the round wrote, all of it warnings of the map tool.
    [[nodiscard]] Lines Warnings() const {
        Lines lines;
        for (const auto& entry : walks.sink.Entries()) {
            if (entry.category == "map") {
                CHECK(entry.level == nexum::debug::LogLevel::Warning);
                lines.push_back(entry.message);
            }
        }
        return lines;
    }

private:
    std::vector<world::ObjectStartedWalking> m_answers;
};

} // namespace

TEST_CASE("[0009-CA-16] the character goes from one point to the next and around them again") {
    constexpr GridCell kRight{.x = 104, .y = 100};
    constexpr GridCell kAbove{.x = 104, .y = 102};
    RoundOfTest test({kRight, kAbove, kStart});
    test.TicksUntil(200);
    CHECK(test.requests == Requests{{.tick = 1, .from = kStart, .to = kRight},
                                    {.tick = 36, .from = kRight, .to = kAbove},
                                    {.tick = 54, .from = kAbove, .to = kStart},
                                    {.tick = 96, .from = kStart, .to = kRight},
                                    {.tick = 131, .from = kRight, .to = kAbove},
                                    {.tick = 149, .from = kAbove, .to = kStart},
                                    {.tick = 191, .from = kStart, .to = kRight}});
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] the round of whoever just entered begins when the server shows them on the map") {
    constexpr GridCell kRight{.x = 104, .y = 100};
    walking_world::WalkingWorld walks;
    world::HeroLoaded hero = world_events::Hero();
    hero.position = kStartOfHero;
    walks.Tick({hero});
    walks.GiveTheMap(MakeGrid());
    const Cells points{kRight, kStart};
    WalkRound round(walks.client, points, walks.log);
    const auto tick = [&walks, &round](std::vector<world::WorldEvent> events = {}) {
        round.Follow();
        walks.Tick(std::move(events));
    };
    for (int waited = 0; waited < 20; ++waited) {
        tick();
    }
    CHECK(walks.server.orders.empty());
    CHECK(walks.client.WalkOfHero()->Target() == kRight);
    tick({world_events::Player(kHero, "test0Dk", kStartOfHero)});
    REQUIRE(walks.server.orders.size() == 1);
    std::array<GridCell, world::WalkCommand::kMostCells> room{};
    CHECK(walks.server.orders.front().command.CellsIn(room).back() == kRight);
    // The round did not give up on the first point.
    CHECK(walks.client.WalkOfHero()->Target() == kRight);
    for (const auto& entry : walks.sink.Entries()) {
        CHECK(entry.category != "map");
    }
}

TEST_CASE("[0009-CA-16] a point farther than one request takes all the requests that it needs") {
    constexpr GridCell kFar{.x = 100, .y = 120};
    RoundOfTest test({kFar, kStart});
    test.TicksUntil(400);
    // 13 steps end in the tick 109, and the 7 that are left go in the next one.
    REQUIRE(test.requests.size() >= 4);
    CHECK(test.requests[0] == Request{.tick = 1, .from = kStart, .to = {.x = 100, .y = 113}});
    CHECK(test.requests[1] == Request{.tick = 110, .from = {.x = 100, .y = 113}, .to = kFar});
    CHECK(test.requests[2].from == kFar);
    CHECK(test.requests[3].to == kStart);
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] the log says which point the character does not reach, once, and the round goes on "
          "to the next one") {
    constexpr GridCell kAbove{.x = 100, .y = 104};
    std::optional<RoundOfTest> test;
    std::string missed;
    Cells ends;
    SUBCASE("in the middle of a wall, with the character near it") {
        test.emplace(Cells{{.x = 105, .y = 100}, kAbove},
                     MakeGrid({{.left = 104, .right = 106, .top = 99, .bottom = 101}}));
        missed = LineOfMissed("(105, 100)", "(103, 100)");
        ends = {{.x = 103, .y = 100}, kAbove, {.x = 103, .y = 100}, kAbove};
    }
    SUBCASE("on a cell that the map does not have, with the character where it was") {
        test.emplace(Cells{{.x = 200, .y = 100}, kAbove, kStart},
                     MakeGrid({}, {.columns = 120, .rows = 120}));
        missed = LineOfMissed("(200, 100)", "(100, 100)");
        ends = {kAbove, kStart, kAbove, kStart};
    }
    test->TicksUntil(400);
    REQUIRE(test->requests.size() >= ends.size());
    const Cells all = test->Ends();
    CHECK(Cells(all.begin(), all.begin() + static_cast<std::ptrdiff_t>(ends.size())) == ends);
    CHECK(test->Warnings() == Lines{missed});
}

TEST_CASE("[0009-CA-16] a point with somebody on it is said again after the character was on it") {
    constexpr GridCell kPoint{.x = 105, .y = 100};
    const std::string missed = LineOfMissed("(105, 100)", "(104, 99)");
    RoundOfTest test({kPoint, kStart});
    // Until the character went to the point, or as near as it could, and came back.
    const auto lap = [&test] {
        const std::size_t requests = test.requests.size();
        while (test.requests.size() < requests + 2 || !test.Stands()) {
            REQUIRE(test.tick < 2000);
            test.Tick();
        }
        REQUIRE(test.Cell() == kStart);
    };
    const world::WorldEvent enters = world_events::Monster(kMonster, 14, {105, 100});
    const world::WorldEvent leaves = world::ObjectLeft{.id = kMonster};
    // The monster is there before the first order.
    test.walks.Tick({enters});
    lap();
    CHECK(test.requests.front().to == GridCell{.x = 104, .y = 99});
    CHECK(test.Warnings() == Lines{missed});
    lap();
    CHECK(test.Warnings() == Lines{missed});
    test.walks.Tick({leaves});
    lap();
    CHECK(test.requests[test.requests.size() - 2].to == kPoint);
    CHECK(test.Warnings() == Lines{missed});
    test.walks.Tick({enters});
    lap();
    CHECK(test.Warnings() == Lines{missed, missed});
}

TEST_CASE("[0009-CA-16] a round whose points nobody can reach does not fill the log") {
    // Everything around the character is a wall.
    RoundOfTest test({{.x = 105, .y = 100}, {.x = 100, .y = 105}},
                     MakeGrid({{.left = 99, .right = 101, .top = 99, .bottom = 99},
                               {.left = 99, .right = 101, .top = 101, .bottom = 101},
                               {.left = 99, .right = 99, .top = 100, .bottom = 100},
                               {.left = 101, .right = 101, .top = 100, .bottom = 100}}));
    test.TicksUntil(500);
    CHECK(test.requests.empty());
    CHECK(test.Cell() == kStart);
    CHECK(test.Warnings() ==
          Lines{LineOfMissed("(105, 100)", "(100, 100)"), LineOfMissed("(100, 105)", "(100, 100)")});
}

TEST_CASE("[0009-CA-16] a round of one point keeps the character on it") {
    constexpr GridCell kPoint{.x = 104, .y = 100};
    RoundOfTest test({kPoint});
    test.TicksUntil(300);
    CHECK(test.requests == Requests{{.tick = 1, .from = kStart, .to = kPoint}});
    CHECK(test.Cell() == kPoint);
    // It comes back from a click.
    test.Click(kStart);
    test.TicksUntil(400);
    CHECK(test.Ends() == Cells{kPoint, kStart, kPoint});
    CHECK(test.Cell() == kPoint);
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] a click is a detour: after it, the round goes on to the point that it was going to") {
    constexpr GridCell kFar{.x = 100, .y = 120};
    constexpr GridCell kNext{.x = 104, .y = 120};
    constexpr GridCell kFirstEnd{.x = 100, .y = 113};
    RoundOfTest test({kFar, kNext}, MakeGrid({{.left = 109, .right = 111, .top = 102, .bottom = 104}}));
    // The ends of the requests, until the character stands on the second point.
    const auto endsUntilTheNext = [&] {
        while (test.Cell() != kNext || !test.Stands()) {
            REQUIRE(test.tick < 2000);
            test.Tick();
        }
        const Cells ends = test.Ends();
        REQUIRE(ends.size() > 2);
        // The last two points are the ones of the round, in its order.
        CHECK(ends[ends.size() - 2] == kFar);
        CHECK(ends.back() == kNext);
        return ends;
    };
    SUBCASE("to a cell that the character reaches") {
        constexpr GridCell kClicked{.x = 104, .y = 102};
        test.TicksUntil(10);
        REQUIRE(test.Cell() == GridCell{.x = 100, .y = 102});
        test.Click(kClicked);
        // The second half of the step.
        test.TicksUntil(14);
        CHECK(test.requests.back() == Request{.tick = 14, .from = {.x = 100, .y = 102}, .to = kClicked});
        const Cells ends = endsUntilTheNext();
        CHECK(ends[1] == kClicked);
        CHECK(test.requests[2].from == kClicked);
    }
    SUBCASE("to a cell that it does not reach, which is no point of the round") {
        test.TicksUntil(10);
        test.Click({.x = 110, .y = 103});
        static_cast<void>(endsUntilTheNext());
        // As near to it as the first wall.
        CHECK(test.requests[1].to.x == 108);
    }
    SUBCASE("to its own cell between two requests, which is over in the same tick") {
        test.TicksUntil(109);
        REQUIRE(test.Stands());
        REQUIRE(test.Cell() == kFirstEnd);
        test.Click(kFirstEnd);
        test.Tick();
        CHECK(test.requests.size() == 1);
        CHECK_FALSE(test.Hero().Target().has_value());
        CHECK(endsUntilTheNext() == Cells{kFirstEnd, kFar, kNext});
        CHECK(test.requests[1].tick == 111);
    }
    SUBCASE("to the point of the round itself") {
        test.TicksUntil(10);
        test.Click(kFar);
        static_cast<void>(endsUntilTheNext());
    }
    SUBCASE("twice, the second one in the middle of the first") {
        test.TicksUntil(10);
        test.Click({.x = 104, .y = 102});
        test.TicksUntil(20);
        test.Click({.x = 96, .y = 102});
        CHECK(endsUntilTheNext()[2] == GridCell{.x = 96, .y = 102});
    }
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] when the server ends the order, the round goes on from where it has the character") {
    constexpr GridCell kPoint{.x = 100, .y = 110};
    constexpr GridCell kNext{.x = 105, .y = 105};
    RoundOfTest test({kPoint, kNext});
    test.answers = false;
    test.TicksUntil(50);
    // The sixth step ended in this tick, and the next one began.
    REQUIRE(test.Cell() == GridCell{.x = 100, .y = 107});
    test.answers = true;
    SUBCASE("with a correction, in the next tick") {
        test.Tick({world::PositionCorrected{.id = kHero, .position = {98, 100}}});
        CHECK(test.Warnings().empty());
        test.Tick();
        CHECK(test.Warnings() == Lines{LineOfMissed("(100, 110)", "(98, 100)")});
        CHECK(test.requests.back() == Request{.tick = 52, .from = {.x = 98, .y = 100}, .to = kNext});
    }
    SUBCASE("with an earlier end, once the character is back on it") {
        test.Tick({world::ObjectStartedWalking{.id = kHero, .source = kStartOfHero, .target = {100, 104}}});
        CHECK_FALSE(test.Hero().Target().has_value());
        while (!test.Stands()) {
            REQUIRE(test.requests.size() == 1);
            CHECK(test.Warnings().empty());
            test.Tick();
        }
        REQUIRE(test.Cell() == GridCell{.x = 100, .y = 104});
        test.Tick();
        CHECK(test.Warnings() == Lines{LineOfMissed("(100, 110)", "(100, 104)")});
        CHECK(test.requests.back() == Request{.tick = test.tick, .from = {.x = 100, .y = 104}, .to = kNext});
    }
    SUBCASE("without an answer, after the 10 seconds") {
        test.TicksUntil(251);
        CHECK(test.Cell() == kStart);
        CHECK(test.requests.size() == 1);
        test.Tick();
        CHECK(test.Warnings() == Lines{LineOfMissed("(100, 110)", "(100, 100)")});
        CHECK(test.requests.back() == Request{.tick = 252, .from = kStart, .to = kNext});
    }
    // And around again.
    const std::size_t requests = test.requests.size();
    test.TicksUntil(test.tick + 400);
    CHECK(test.requests.size() > requests + 1);
    CHECK(test.Warnings().size() == 1);
}

TEST_CASE("[0009-CA-16] the round gives its first order as soon as the client has the map") {
    constexpr GridCell kPoint{.x = 100, .y = 110};
    RoundOfTest test({kPoint, kStart}, std::nullopt);
    test.TicksUntil(20);
    CHECK(test.requests.empty());
    test.walks.GiveTheMap();
    test.Tick();
    CHECK(test.requests == Requests{{.tick = 21, .from = kStart, .to = kPoint}});
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] the round waits for the character to be in the world") {
    walking_world::WalkingWorld walks;
    const Cells points{{.x = 100, .y = 110}};
    WalkRound round(walks.client, points, walks.log);
    for (int tick = 1; tick <= 20; ++tick) {
        round.Follow();
        walks.Tick();
    }
    CHECK(walks.server.orders.empty());
    CHECK(walks.sink.Entries().empty());

    // Once the character enters, the same round begins.
    world::HeroLoaded hero = world_events::Hero();
    hero.position = kStartOfHero;
    walks.Tick({hero, world_events::Player(kHero, "test0Dk", kStartOfHero)});
    walks.GiveTheMap();
    round.Follow();
    walks.Tick();
    REQUIRE(walks.server.orders.size() == 1);
    CHECK(walks.server.orders.front().command.Source() == kStartOfHero);
}

TEST_CASE("[0009-CA-16] the round gives no order to a server that takes none, as a replay") {
    constexpr GridCell kPoint{.x = 100, .y = 110};
    RoundOfTest test({kPoint, kStart});
    test.walks.server.takesOrders = false;
    test.TicksUntil(50);
    CHECK(test.requests.empty());
    CHECK(test.Warnings().empty());
    // The same round gives it to a server that takes them.
    test.walks.server.takesOrders = true;
    test.Tick();
    REQUIRE(test.requests == Requests{{.tick = 51, .from = kStart, .to = kPoint}});

    // In the middle of an order too, when the server ends the walk before the point: the round says nothing
    // of the point, and gives no other order, until the server takes them again.
    test.TicksUntil(60);
    test.walks.server.takesOrders = false;
    test.Tick({world::PositionCorrected{.id = kHero, .position = {100, 102}}});
    test.TicksUntil(100);
    REQUIRE(test.Stands());
    CHECK(test.Cell() == GridCell{.x = 100, .y = 102});
    CHECK(test.requests.size() == 1);
    CHECK(test.Warnings().empty());
    test.walks.server.takesOrders = true;
    test.Tick();
    CHECK(test.Warnings() == Lines{LineOfMissed("(100, 110)", "(100, 102)")});
    CHECK(test.requests.back() == Request{.tick = 101, .from = {.x = 100, .y = 102}, .to = kStart});
}

TEST_CASE("[0009-CA-16] the session that ends in the middle of an order ends the round, with nothing more in "
          "the log") {
    RoundOfTest test({{.x = 100, .y = 110}, kStart});
    test.TicksUntil(20);
    REQUIRE(test.requests.size() == 1);
    REQUIRE_FALSE(test.Stands());
    test.walks.server.state = ServerState::Failed;
    test.TicksUntil(200);
    CHECK(test.Stands());
    CHECK(test.Cell() != kStart);
    CHECK(test.requests.size() == 1);
    CHECK(test.Warnings().empty());
}

TEST_CASE("[0009-CA-16] the round waits for the character that the server already has on a walk") {
    RoundOfTest test({{.x = 100, .y = 104}, kStart});
    test.walks.Tick({world::ObjectStartedWalking{.id = kHero, .source = kStartOfHero, .target = {100, 102}}});
    REQUIRE_FALSE(test.Stands());
    while (!test.Stands()) {
        test.Tick();
        CHECK(test.requests.empty());
    }
    test.Tick();
    REQUIRE(test.requests.size() == 1);
    CHECK(test.requests.front().from == GridCell{.x = 100, .y = 102});
    CHECK(test.Warnings().empty());
}
