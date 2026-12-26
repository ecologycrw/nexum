// The walk of the hero (Mu/Rules/HeroWalk.hpp): the order to go to a cell, in requests of up to 13 steps
// (CA-11 of slice 9), the going on alone (CA-08), and what the answers of the server do to the order (CA-10).
// The server of the tests answers with cells: the bytes of a request are in the tests of the command.
//
// The expected paths are the examples of the plan of the slice. WalkTestMap.hpp says how a path is written.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Rules/ClickPath.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Rules/WalkNumbers.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "WalkTestMap.hpp"

namespace {

using mu::rules::HeroWalk;
using mu::rules::WalkGround;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::RequestCounts;
using nexum::gridrpg::ServerWalk;
using nexum::gridrpg::TickOutcome;
using walk_test_map::MakeGround;
using walk_test_map::StepsOf;

constexpr GridCell kStart{.x = 100, .y = 100};

// The cells of a request, which outlive the walk that gave them.
using Request = std::vector<GridCell>;

[[nodiscard]] Request NextRequest(HeroWalk& hero, WalkGround& ground) {
    const std::span<const GridCell> cells = hero.NextRequest(&ground);
    return {cells.begin(), cells.end()};
}

// The same, where there has to be one.
[[nodiscard]] Request SureRequest(HeroWalk& hero, WalkGround& ground) {
    Request request = NextRequest(hero, ground);
    REQUIRE(request.size() >= 2);
    return request;
}

[[nodiscard]] ServerWalk WholeWalk(const Request& request) {
    return {.from = request.front(), .to = request.back()};
}

[[nodiscard]] bool Stands(const HeroWalk& hero) {
    return hero.Walk().Position().from == hero.Walk().Position().to;
}

// Runs this many ticks without a word of the server and without a request.
void WalkFor(HeroWalk& hero, int ticks) {
    for (int tick = 0; tick < ticks; ++tick) {
        REQUIRE(hero.Advance() == TickOutcome::Walked);
    }
}

// A request, and the tick in which it went.
struct Sent {
    int tick = 0;
    Request cells;
};

// Runs the order to its end with a server that walks every request whole and answers `delay` ticks later.
// The ticks go from 1.
[[nodiscard]] std::vector<Sent> RunOrder(HeroWalk& hero, WalkGround& ground, int delay) {
    constexpr int kMostTicks = 2'000;
    std::vector<Sent> sent;
    std::size_t answered = 0;
    for (int tick = 1; hero.Target().has_value(); ++tick) {
        REQUIRE(tick < kMostTicks);
        if (answered < sent.size() && tick == sent.at(answered).tick + delay) {
            hero.Obey(WholeWalk(sent.at(answered).cells), &ground);
            ++answered;
        }
        if (Request request = NextRequest(hero, ground); !request.empty()) {
            sent.push_back({.tick = tick, .cells = std::move(request)});
        }
        REQUIRE(hero.Advance() == TickOutcome::Walked);
    }
    return sent;
}

// An order of 20 steps, whose first request went, from (100, 100) to (100, 113).
constexpr GridCell kFarTarget{.x = 100, .y = 120};
constexpr GridCell kFirstEnd{.x = 100, .y = 113};

[[nodiscard]] HeroWalk OrderedFar(WalkGround& ground) {
    HeroWalk hero(kStart);
    hero.GoTo(kFarTarget);
    REQUIRE(SureRequest(hero, ground).back() == kFirstEnd);
    return hero;
}

// A server that walks the hero in its own time, by the rules that the real one has for a request (section 8.2
// of the protocol spec of the knowledge center, and PlayerMovement.cs of OpenMU): each request gets there
// `delay` ticks after it left, never before the one that left earlier, and the server begins to walk it then.
// The request may start up to 1.5 cells from where the server has the hero on a walk, and up to 5 from where
// it has them standing. From farther, the server stops and corrects the hero.
class ServerWithItsOwnPace {
public:
    explicit ServerWithItsOwnPace(GridCell cell)
        : m_walk(cell, mu::rules::kStepLengths, mu::rules::kPredictionLimits.mostRequestCells) {}

    void Take(Request request, int tick, int delay) {
        const int before = m_coming.empty() ? 0 : m_coming.back().tick;
        m_coming.push_back({.tick = std::max(before, tick + delay), .cells = std::move(request)});
    }

    // What it does in this tick, before the hero: the requests that got there, and its own steps.
    void RunTick(HeroWalk& hero, WalkGround& ground, int tick) {
        while (!m_coming.empty() && m_coming.front().tick <= tick) {
            Answer(hero, ground, m_coming.front().cells);
            m_coming.pop_front();
        }
        m_walk.Advance(mu::rules::kWalkedPerTick);
    }

    [[nodiscard]] int Corrections() const { return m_corrections; }

private:
    void Answer(HeroWalk& hero, WalkGround& ground, const Request& request) {
        const GridCell cell = m_walk.Cell();
        const double away = std::hypot(request.front().x - cell.x, request.front().y - cell.y);
        if (away > (m_walk.IsWalking() ? 1.5 : 5.0)) {
            m_walk.Place(cell);
            hero.Place(cell);
            ++m_corrections;
            return;
        }
        m_walk.Place(request.front());
        REQUIRE(m_walk.Follow(request) == nexum::gridrpg::FollowOutcome::Following);
        hero.Obey(WholeWalk(request), &ground);
    }

    nexum::gridrpg::GridWalk m_walk;
    std::deque<Sent> m_coming;
    int m_corrections = 0;
};

// What the server does with a request.
enum class Fate : std::uint8_t {
    Whole,
    Earlier,
    Correction,
    OtherWalk,
    Nothing,
};
constexpr std::size_t kFates = 5;

// How often each thing happened in the walks at random, to show that the rules were put to the test.
struct Seen {
    int requests = 0;
    int longest = 0;
    int goingOn = 0;
    int turning = 0;
    int gaveUp = 0;
    int arrived = 0;
    int stoppedNear = 0;
    std::array<int, kFates> fates{};
};

// A hero who walks at random on a map made at random, among people who come and go, with a server that does
// something at random with each request. The draws come from the seed, so a walk is always the same.
class RandomWalk {
public:
    RandomWalk(std::uint32_t seed, Seen& seen)
        : m_random(seed), m_seen(&seen), m_values(DrawValues()),
          m_ground(walk_test_map::GroundOf(kSize, m_values)), m_hero(DrawFreeCell()) {}

    // Orders to any cell, one in about `ticksPerOrder` ticks, and every answer.
    void RunWithEverything(int ticks, std::uint32_t ticksPerOrder) {
        for (int tick = 0; tick < ticks; ++tick) {
            Answer();
            if (Draw(ticksPerOrder) == 0) {
                Order();
            }
            Tick(static_cast<Fate>(Draw(kFates)));
        }
    }

    // A single order, with a server that walks every request whole. It ends on the target, or where the
    // searches give no path.
    void RunOneOrder() {
        constexpr int kMostTicks = 20'000;
        m_hero.Place(DrawFreeCell());
        m_waiting.clear();
        const GridCell target = Order();
        for (int tick = 0; m_hero.Target().has_value(); ++tick) {
            REQUIRE(tick < kMostTicks);
            Answer();
            Tick(Fate::Whole);
        }
        const bool arrived = m_hero.Walk().Cell() == target;
        // The people are still where they were when the order ended.
        CHECK(mu::rules::FindClickPath(m_ground, m_hero.Walk().Cell(), target).cells.empty());
        ++(arrived ? m_seen->arrived : m_seen->stoppedNear);
    }

private:
    static constexpr GridSize kSize{.columns = 40, .rows = 30};

    struct Waiting {
        Request cells;
        int answeredAt = 0;
        Fate fate = Fate::Whole;
    };

    [[nodiscard]] std::uint32_t Draw(std::uint32_t below) {
        return static_cast<std::uint32_t>(m_random() % below);
    }

    // Ground, safe zone, and one cell in five that the server blocks, some of them only there.
    [[nodiscard]] std::vector<std::uint8_t> DrawValues() {
        constexpr std::uint32_t kKinds = 6;
        constexpr std::array<std::uint8_t, kKinds> kBlocked{2, 4, 8, 16, 32, 64};
        std::vector<std::uint8_t> values;
        while (values.size() < kSize.CellCount()) {
            const bool isBlocked = Draw(5) == 0;
            values.push_back(isBlocked ? kBlocked.at(Draw(kKinds)) : static_cast<std::uint8_t>(Draw(2)));
        }
        return values;
    }

    // Any cell of the map, or one around it.
    [[nodiscard]] GridCell DrawCell() {
        const auto column = static_cast<std::int32_t>(Draw(kSize.columns + 2U));
        const auto row = static_cast<std::int32_t>(Draw(kSize.rows + 2U));
        return {.x = column - 1, .y = row - 1};
    }

    // By the description of the server, and not by the rule of the program: only the values 0 and 1.
    [[nodiscard]] bool ServerLets(GridCell cell) const {
        return kSize.Contains(cell) && m_values.at(kSize.PlaceOf(cell)) <= 1;
    }

    [[nodiscard]] GridCell DrawFreeCell() {
        GridCell cell = DrawCell();
        while (!ServerLets(cell)) {
            cell = DrawCell();
        }
        return cell;
    }

    GridCell Order() {
        const GridCell target = DrawCell();
        m_hero.GoTo(target);
        m_orderAsked = false;
        return target;
    }

    // Gives the answer to the first request that has one, if its time came. The ones before it have none.
    void Answer() {
        const auto next = std::ranges::find_if(
            m_waiting, [](const Waiting& waiting) { return waiting.fate != Fate::Nothing; });
        if (next == m_waiting.end() || next->answeredAt > m_tick) {
            return;
        }
        const Waiting answered = *next;
        m_waiting.erase(m_waiting.begin(), next + 1);
        ++m_seen->fates.at(static_cast<std::size_t>(answered.fate));
        const GridCell from = DrawFreeCell();
        switch (answered.fate) {
        case Fate::Whole:
        case Fate::Nothing:
            m_hero.Obey(WholeWalk(answered.cells), &m_ground);
            break;
        case Fate::Earlier: {
            const auto steps = static_cast<std::uint32_t>(answered.cells.size() - 1);
            const GridCell end = answered.cells.at(1 + Draw(steps));
            m_hero.Obey({.from = answered.cells.front(), .to = end}, &m_ground);
            break;
        }
        case Fate::Correction:
            m_hero.Place(from);
            m_waiting.clear();
            break;
        case Fate::OtherWalk:
            m_hero.Obey({.from = from, .to = DrawFreeCell()}, &m_ground);
            m_waiting.clear();
            break;
        }
    }

    void Tick(Fate fate) {
        if (m_tick % 10 == 0) {
            m_ground.people.Clear();
            for (int person = 0; person < 40; ++person) {
                m_ground.people.Mark(DrawCell());
            }
        }
        const GridCell cell = m_hero.Walk().Cell();
        const bool stood = Stands(m_hero);
        const Request request = NextRequest(m_hero, m_ground);
        if (!request.empty()) {
            Check(request, cell, stood);
            const int answeredAt = m_tick + static_cast<int>(Draw(30));
            m_waiting.push_back({.cells = request, .answeredAt = answeredAt, .fate = fate});
            m_orderAsked = true;
        }
        if (m_hero.Advance() == TickOutcome::GaveUp) {
            ++m_seen->gaveUp;
            m_waiting.clear();
        }
        ++m_tick;
    }

    // The rules of CA-11 and of CA-10 for a request that goes now, with the hero on `cell`.
    void Check(const Request& request, GridCell cell, bool stood) {
        CAPTURE(m_tick);
        CHECK(request.front() == cell);
        REQUIRE(request.size() >= 2);
        CHECK(request.size() <= 14);
        CHECK(StepsOf(request).find('?') == std::string::npos);
        const auto isLet = [this](GridCell step) { return ServerLets(step); };
        CHECK(std::ranges::all_of(std::span(request).subspan(1), isLet));
        CHECK(std::ranges::equal(m_hero.Walk().CellsAhead(), std::span(request).subspan(1)));
        CHECK(m_waiting.size() < 4);
        if (m_orderAsked) {
            CHECK(stood);
            CHECK(m_waiting.empty());
        }
        ++m_seen->requests;
        m_seen->longest += request.size() == 14 ? 1 : 0;
        m_seen->goingOn += m_orderAsked ? 1 : 0;
        m_seen->turning += stood ? 0 : 1;
    }

    std::mt19937 m_random;
    Seen* m_seen;
    std::vector<std::uint8_t> m_values;
    WalkGround m_ground;
    HeroWalk m_hero;
    // The requests that the server did not answer yet, as far as the test knows.
    std::deque<Waiting> m_waiting;
    int m_tick = 0;
    bool m_orderAsked = false;
};

} // namespace

TEST_CASE("[0009-CA-11] an order of 20 steps goes in two requests, of 13 and 7") {
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    CHECK_FALSE(hero.Target().has_value());
    CHECK(NextRequest(hero, field).empty());

    hero.GoTo(kFarTarget);
    CHECK(hero.Target() == kFarTarget);
    const Request first = SureRequest(hero, field);
    CHECK(first.front() == kStart);
    CHECK(StepsOf(first) == "5555555555555");
    // The hero walks what was asked for, and the rest of the path waits.
    CHECK(std::ranges::equal(hero.Walk().CellsAhead(), std::span(first).subspan(1)));
    REQUIRE(hero.CellsToAsk().size() == 7);
    CHECK(hero.CellsToAsk().back() == kFarTarget);
    CHECK(NextRequest(hero, field).empty());

    WalkFor(hero, 1);
    hero.Obey(WholeWalk(first), &field);
    WalkFor(hero, 108);
    CHECK(hero.Walk().Cell() == kFirstEnd);
    const Request second = SureRequest(hero, field);
    CHECK(second.front() == kFirstEnd);
    CHECK(StepsOf(second) == "5555555");
    CHECK(hero.CellsToAsk().empty());
    // The two take the ticks of one walk of 20 steps: 20 × 333.3 ms are 166.7 ticks.
    WalkFor(hero, 1);
    hero.Obey(WholeWalk(second), &field);
    WalkFor(hero, 56);
    CHECK_FALSE(Stands(hero));
    WalkFor(hero, 1);
    CHECK(Stands(hero));
    CHECK(hero.Walk().Cell() == kFarTarget);

    CHECK(NextRequest(hero, field).empty());
    CHECK_FALSE(hero.Target().has_value());
    CHECK(hero.Counts() == RequestCounts{.asked = 2, .confirmed = 2});
}

TEST_CASE("[0009-CA-08] an order far away goes on alone, path after path") {
    constexpr GridCell kTarget{.x = 140, .y = 120};
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    hero.GoTo(kTarget);
    const std::vector<Sent> sent = RunOrder(hero, field, 3);
    // The three paths of the plan: 8 steps, 8 and 24, the last one in two requests.
    REQUIRE(sent.size() == 4);
    CHECK(StepsOf(sent.at(0).cells) == "33334444");
    CHECK(StepsOf(sent.at(1).cells) == "33334444");
    CHECK(StepsOf(sent.at(2).cells) == "3333333333334");
    CHECK(StepsOf(sent.at(3).cells) == "44444444444");
    CHECK(sent.at(1).cells.front() == GridCell{.x = 108, .y = 104});
    CHECK(sent.at(2).cells.front() == GridCell{.x = 116, .y = 108});
    CHECK(hero.Walk().Cell() == kTarget);
}

TEST_CASE("[0009-CA-08] an order to a blocked cell ends beside it") {
    constexpr GridCell kTarget{.x = 105, .y = 100};
    WalkGround walled = MakeGround({{.left = 104, .right = 106, .top = 99, .bottom = 101}});
    WalkGround occupied = MakeGround({}, {kTarget});
    HeroWalk toWall(kStart);
    toWall.GoTo(kTarget);
    CHECK(RunOrder(toWall, walled, 3).size() == 1);
    CHECK(toWall.Walk().Cell() == GridCell{.x = 103, .y = 100});
    HeroWalk toSomeone(kStart);
    toSomeone.GoTo(kTarget);
    CHECK(RunOrder(toSomeone, occupied, 3).size() == 1);
    CHECK(toSomeone.Walk().Cell() == GridCell{.x = 104, .y = 99});
}

TEST_CASE("[0009-CA-09] the hero walks by the corners in the ticks of the plan") {
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    hero.GoTo({.x = 103, .y = 103});
    CHECK(StepsOf(SureRequest(hero, field)) == "444");
    WalkFor(hero, 35);
    CHECK_FALSE(Stands(hero));
    WalkFor(hero, 1);
    CHECK(Stands(hero));
    CHECK(hero.Walk().Cell() == GridCell{.x = 103, .y = 103});
}

TEST_CASE("[0009-CA-10] the next request waits for the end of the last one and for its answer") {
    WalkGround field = MakeGround();
    // The first request goes in the tick 1 and ends in the tick 109. The server walks it from the answer on,
    // and has the hero on its end when the last of the 13 steps begins, which is 100 ticks later.
    struct Order {
        int delay;
        int nextAskedAt;
    };
    for (const Order order :
         {Order{.delay = 1, .nextAskedAt = 110}, Order{.delay = 9, .nextAskedAt = 110},
          Order{.delay = 10, .nextAskedAt = 111}, Order{.delay = 45, .nextAskedAt = 146},
          Order{.delay = 108, .nextAskedAt = 209}, Order{.delay = 109, .nextAskedAt = 210},
          Order{.delay = 110, .nextAskedAt = 211}, Order{.delay = 130, .nextAskedAt = 231}}) {
        CAPTURE(order.delay);
        HeroWalk hero(kStart);
        hero.GoTo(kFarTarget);
        const std::vector<Sent> sent = RunOrder(hero, field, order.delay);
        REQUIRE(sent.size() == 2);
        CHECK(sent.at(0).tick == 1);
        CHECK(sent.at(1).tick == order.nextAskedAt);
        CHECK(hero.Walk().Cell() == kFarTarget);
    }
}

TEST_CASE("[0009-CA-10] a request that gets late to the server is not followed by one that it corrects") {
    // The round of the 30 minutes (CA-20), on an open field, for 4 minutes. One in three requests is late, as
    // when the network stops for a while: 45 ticks are the 1.8 s of the rehearsal in which the real server
    // corrected the hero, who asked for the next walk with the server still four steps behind.
    constexpr std::array kRound{GridCell{.x = 152, .y = 132}, GridCell{.x = 152, .y = 128},
                                GridCell{.x = 176, .y = 128}, GridCell{.x = 176, .y = 140},
                                GridCell{.x = 186, .y = 150}, GridCell{.x = 186, .y = 128}};
    WalkGround field = MakeGround();
    // Within a step, a few steps, the whole of a short walk and more than any walk.
    for (const int late : {0, 7, 12, 23, 45, 110, 200}) {
        CAPTURE(late);
        HeroWalk hero(kRound.back());
        ServerWithItsOwnPace server(kRound.back());
        std::size_t next = 0;
        int requests = 0;
        for (int tick = 1; tick <= 6'000; ++tick) {
            server.RunTick(hero, field, tick);
            // The next order goes as soon as the hero stands on the end of the last one, as a person clicks.
            if (!hero.Target().has_value() && !hero.Walk().IsWalking()) {
                hero.GoTo(kRound.at(next));
                next = (next + 1) % kRound.size();
            }
            if (Request request = NextRequest(hero, field); !request.empty()) {
                ++requests;
                server.Take(std::move(request), tick, requests % 3 == 0 ? late : 0);
            }
            REQUIRE(hero.Advance() == TickOutcome::Walked);
        }
        CHECK(server.Corrections() == 0);
        // The waits are only the ones of the late requests: the hero goes on with the round.
        CHECK(requests >= 30);
        CHECK(hero.Counts().corrected == 0);
        CHECK(hero.Counts().unanswered == 0);
    }
}

TEST_CASE("[0009-CA-10] a click only waits when the hero stands and the answer came late") {
    constexpr GridCell kNear{.x = 100, .y = 105};
    constexpr GridCell kClicked{.x = 104, .y = 105};
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    hero.GoTo(kNear);
    const Request first = SureRequest(hero, field);
    SUBCASE("on the way, it goes at once after a late answer") {
        WalkFor(hero, 30);
        hero.Obey(WholeWalk(first), &field);
        hero.GoTo(kClicked);
        CHECK(SureRequest(hero, field).back() == kClicked);
    }
    SUBCASE("standing, it goes at once without an answer, because there may never be one") {
        WalkFor(hero, 60);
        REQUIRE(Stands(hero));
        hero.GoTo(kClicked);
        CHECK(SureRequest(hero, field).back() == kClicked);
    }
    SUBCASE("standing, it waits for the server that began late, and is not lost") {
        WalkFor(hero, 60);
        hero.Obey(WholeWalk(first), &field);
        hero.GoTo(kClicked);
        // Four of the five steps, which are 33.3 ticks.
        for (int tick = 0; tick < 34; ++tick) {
            CAPTURE(tick);
            CHECK(NextRequest(hero, field).empty());
            CHECK(hero.Target() == kClicked);
            WalkFor(hero, 1);
        }
        const Request second = SureRequest(hero, field);
        CHECK(second.front() == kNear);
        CHECK(second.back() == kClicked);
    }
}

TEST_CASE("[0009-CA-12] a hero that repeats the requests of another one walks the same, without the map") {
    WalkGround field = MakeGround({{.left = 98, .right = 103, .top = 104, .bottom = 104}});
    HeroWalk ordered(kStart);
    HeroWalk repeating(kStart);
    std::vector<Request> requests;
    // The order goes around the wall; a new one replaces it in the middle of a step, and the last one ends
    // earlier than it asked.
    ordered.GoTo(kFarTarget);
    for (int tick = 1; tick <= 400; ++tick) {
        CAPTURE(tick);
        if (tick == 60) {
            ordered.GoTo({.x = 108, .y = 108});
        }
        if (tick == 200) {
            ordered.GoTo({.x = 108, .y = 120});
        }
        // The answer to the only request that waits, if there is one, every 7 ticks.
        const RequestCounts& counts = ordered.Counts();
        if (tick % 7 == 0 && counts.asked == counts.confirmed + counts.shortened + 1) {
            const Request& last = requests.back();
            const bool isShort = tick > 200;
            const ServerWalk answer{.from = last.front(), .to = isShort ? last.at(2) : last.back()};
            ordered.Obey(answer, &field);
            repeating.Obey(answer, nullptr);
        }
        const Request request = NextRequest(ordered, field);
        if (!request.empty()) {
            repeating.Repeat(request);
            requests.push_back(request);
        }
        REQUIRE(ordered.Advance() == repeating.Advance());
        REQUIRE(ordered.Walk().Position() == repeating.Walk().Position());
        REQUIRE(ordered.Walk().Direction() == repeating.Walk().Direction());
        REQUIRE(ordered.Counts() == repeating.Counts());
        CHECK_FALSE(repeating.Target().has_value());
        CHECK(repeating.CellsToAsk().empty());
    }
    CHECK(requests.size() >= 3);
    CHECK(repeating.Counts().shortened == 1);
    CHECK(Stands(repeating));
}

TEST_CASE("[0009-CA-12] a hero repeats the longest walk that a command can carry") {
    Request longest;
    for (std::int32_t step = 0; step <= 15; ++step) {
        longest.push_back({.x = 100, .y = 100 + step});
    }
    HeroWalk hero(kStart);
    hero.Repeat(longest);
    CHECK(hero.Walk().CellsAhead().size() == 15);
    // 15 × 333.3 ms are 125 ticks.
    WalkFor(hero, 124);
    CHECK_FALSE(Stands(hero));
    WalkFor(hero, 1);
    CHECK(Stands(hero));
    CHECK(hero.Walk().Cell() == longest.back());
    CHECK(hero.Counts() == RequestCounts{.asked = 1});
}

TEST_CASE("[0009-CA-12] a repeated request ends the order of the player") {
    WalkGround field = MakeGround();
    HeroWalk hero = OrderedFar(field);
    WalkFor(hero, 10);
    hero.Repeat(Request{{.x = 100, .y = 102}, {.x = 101, .y = 102}});
    CHECK_FALSE(hero.Target().has_value());
    CHECK(hero.CellsToAsk().empty());
    WalkFor(hero, 60);
    CHECK(NextRequest(hero, field).empty());
    CHECK(hero.Walk().Cell() == GridCell{.x = 101, .y = 102});
}

TEST_CASE("[0009-CA-11] a new order goes at once, from the cell where the hero is") {
    WalkGround field = MakeGround();
    HeroWalk hero = OrderedFar(field);
    // On the way from (100, 101) to (100, 102).
    WalkFor(hero, 10);
    CHECK_FALSE(Stands(hero));
    hero.GoTo({.x = 104, .y = 102});
    const Request turned = SureRequest(hero, field);
    CHECK(turned.front() == GridCell{.x = 100, .y = 102});
    CHECK(StepsOf(turned) == "3333");
    // The rest of the order before is forgotten.
    CHECK(hero.CellsToAsk().empty());
    hero.Obey({.from = kStart, .to = kFirstEnd}, &field);
    CHECK(hero.Target() == GridCell{.x = 104, .y = 102});
    hero.Obey(WholeWalk(turned), &field);
    WalkFor(hero, 60);
    CHECK(NextRequest(hero, field).empty());
    CHECK_FALSE(hero.Target().has_value());
    CHECK(hero.Walk().Cell() == GridCell{.x = 104, .y = 102});
}

TEST_CASE("[0009-CA-11] the fifth order waits until one of the four requests is answered") {
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    std::vector<Request> requests;
    for (const GridCell target : {GridCell{.x = 100, .y = 105}, GridCell{.x = 105, .y = 100},
                                  GridCell{.x = 100, .y = 95}, GridCell{.x = 95, .y = 100}}) {
        hero.GoTo(target);
        requests.push_back(SureRequest(hero, field));
        CHECK(requests.back().size() == 6);
    }
    constexpr GridCell kFifth{.x = 97, .y = 97};
    hero.GoTo(kFifth);
    CHECK(NextRequest(hero, field).empty());
    CHECK(hero.Target() == kFifth);
    hero.Obey(WholeWalk(requests.front()), &field);
    CHECK(SureRequest(hero, field).back() == kFifth);
}

TEST_CASE("[0009-CA-10] an order ends when the server does something else than what it asked for") {
    WalkGround field = MakeGround();
    struct Told {
        std::string_view what;
        void (*tell)(HeroWalk& hero, WalkGround& ground);
        // Where the hero ends.
        GridCell end;
    };
    const std::array told{
        Told{.what = "a request with an earlier end",
             .tell =
                 [](HeroWalk& hero, WalkGround& ground) {
                     hero.Obey({.from = kStart, .to = {.x = 100, .y = 105}}, &ground);
                 },
             .end = {.x = 100, .y = 105}},
        Told{.what = "a walk that nobody asked for",
             .tell =
                 [](HeroWalk& hero, WalkGround& ground) {
                     hero.Obey({.from = {.x = 98, .y = 100}, .to = {.x = 100, .y = 104}}, &ground);
                     CHECK(hero.Walk().Cell() == GridCell{.x = 98, .y = 100});
                     CHECK(StepsOf(hero.Walk().CellsAhead()).size() == 3);
                 },
             .end = {.x = 100, .y = 104}},
        Told{.what = "a correction",
             .tell =
                 [](HeroWalk& hero, WalkGround& /*ground*/) {
                     hero.Place({.x = 98, .y = 100});
                     CHECK(Stands(hero));
                 },
             .end = {.x = 98, .y = 100}},
        Told{.what = "the end of the session",
             .tell = [](HeroWalk& hero, WalkGround& /*ground*/) { hero.Stop(); },
             // The step that already began goes to its end.
             .end = {.x = 100, .y = 102}},
    };
    for (const Told& one : told) {
        CAPTURE(one.what);
        HeroWalk hero = OrderedFar(field);
        WalkFor(hero, 10);
        REQUIRE(hero.Target().has_value());
        one.tell(hero, field);
        CHECK_FALSE(hero.Target().has_value());
        CHECK(hero.CellsToAsk().empty());
        for (int tick = 0; tick < 200; ++tick) {
            CHECK(NextRequest(hero, field).empty());
            REQUIRE(hero.Advance() == TickOutcome::Walked);
        }
        CHECK(hero.Walk().Cell() == one.end);
    }
}

TEST_CASE("[0009-CA-10] an order ends when the server does not answer for 10 seconds") {
    WalkGround field = MakeGround();
    HeroWalk hero = OrderedFar(field);
    WalkFor(hero, 250);
    CHECK(hero.Walk().Cell() == kFirstEnd);
    CHECK(hero.Target() == kFarTarget);
    CHECK(hero.Advance() == TickOutcome::GaveUp);
    CHECK(hero.Walk().Cell() == kStart);
    CHECK_FALSE(hero.Target().has_value());
    CHECK(NextRequest(hero, field).empty());
}

TEST_CASE("[0009-CA-10] an order that did not ask yet is newer than what the server tells") {
    constexpr GridCell kNewer{.x = 104, .y = 102};
    WalkGround field = MakeGround();
    struct Told {
        std::string_view what;
        void (*tell)(HeroWalk& hero, WalkGround& ground);
        // From where the order goes.
        GridCell origin;
    };
    const std::array told{
        Told{.what = "a request with an earlier end",
             .tell =
                 [](HeroWalk& hero, WalkGround& ground) {
                     hero.Obey({.from = kStart, .to = {.x = 100, .y = 105}}, &ground);
                 },
             .origin = {.x = 100, .y = 102}},
        Told{.what = "a walk that nobody asked for",
             .tell =
                 [](HeroWalk& hero, WalkGround& ground) {
                     hero.Obey({.from = {.x = 98, .y = 100}, .to = {.x = 100, .y = 104}}, &ground);
                 },
             .origin = {.x = 98, .y = 100}},
        Told{.what = "a correction",
             .tell = [](HeroWalk& hero, WalkGround& /*ground*/) { hero.Place({.x = 98, .y = 100}); },
             .origin = {.x = 98, .y = 100}},
    };
    for (const Told& one : told) {
        CAPTURE(one.what);
        HeroWalk hero = OrderedFar(field);
        WalkFor(hero, 10);
        hero.GoTo(kNewer);
        one.tell(hero, field);
        CHECK(hero.Target() == kNewer);
        const Request request = SureRequest(hero, field);
        CHECK(request.front() == one.origin);
        CHECK(request.back() == kNewer);
    }

    // The end of the session ends it too: nobody would answer.
    HeroWalk hero = OrderedFar(field);
    hero.GoTo(kNewer);
    hero.Stop();
    CHECK_FALSE(hero.Target().has_value());
    CHECK(NextRequest(hero, field).empty());
}

TEST_CASE("[0009-CA-10] the fifth order goes after the four requests before it give up") {
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    for (int order = 0; order < 4; ++order) {
        hero.GoTo(kFarTarget);
        REQUIRE_FALSE(NextRequest(hero, field).empty());
    }
    constexpr GridCell kFifth{.x = 97, .y = 97};
    hero.GoTo(kFifth);
    for (int tick = 0; tick < 250; ++tick) {
        CHECK(NextRequest(hero, field).empty());
        REQUIRE(hero.Advance() == TickOutcome::Walked);
    }
    CHECK(hero.Advance() == TickOutcome::GaveUp);
    const Request request = SureRequest(hero, field);
    CHECK(request.front() == kStart);
    CHECK(request.back() == kFifth);
}

TEST_CASE("[0009-CA-11] an order to the cell of the hero, in the middle of a path, brings them back to it") {
    WalkGround field = MakeGround();
    HeroWalk hero = OrderedFar(field);
    WalkFor(hero, 10);
    constexpr GridCell kHere{.x = 100, .y = 102};
    REQUIRE(hero.Walk().Cell() == kHere);
    hero.GoTo(kHere);
    // There is no path while they are on it, and there is one as soon as they leave.
    int ticks = 0;
    Request back;
    while (back.empty()) {
        REQUIRE(ticks < 100);
        back = NextRequest(hero, field);
        CHECK(hero.Target() == kHere);
        REQUIRE(hero.Advance() == TickOutcome::Walked);
        ++ticks;
    }
    CHECK(back.front() == GridCell{.x = 100, .y = 103});
    CHECK(StepsOf(back) == "1");

    // Whoever stands on it has nothing to do.
    HeroWalk standing(kStart);
    standing.GoTo(kStart);
    CHECK(NextRequest(standing, field).empty());
    CHECK_FALSE(standing.Target().has_value());
}

TEST_CASE("[0009-CA-11] without the map of the hero, nothing is asked for") {
    WalkGround field = MakeGround();
    HeroWalk hero(kStart);
    hero.GoTo(kFarTarget);
    CHECK(hero.NextRequest(nullptr).empty());
    CHECK_FALSE(hero.Target().has_value());
    // The same order goes with the map.
    hero.GoTo(kFarTarget);
    CHECK_FALSE(NextRequest(hero, field).empty());

    // A walk that nobody asked for ends at once: nobody knows the cells between the two.
    hero.Obey({.from = {.x = 98, .y = 100}, .to = {.x = 100, .y = 104}}, nullptr);
    CHECK(Stands(hero));
    CHECK(hero.Walk().Cell() == GridCell{.x = 100, .y = 104});
}

TEST_CASE("[0009-CA-10] a walk that nobody asked for ends at once when no path goes to its end") {
    // Someone closes the only way, in the safe zone, where a click would walk through them.
    WalkGround corridor = MakeGround({{.left = 95, .right = 115, .top = 99, .bottom = 99},
                                      {.left = 95, .right = 115, .top = 101, .bottom = 101},
                                      {.left = 95, .right = 95, .top = 100, .bottom = 100},
                                      {.left = 96, .right = 115, .top = 100, .bottom = 100, .value = 1}},
                                     {{.x = 103, .y = 100}});
    constexpr GridCell kEnd{.x = 110, .y = 100};
    REQUIRE(StepsOf(mu::rules::FindClickPath(corridor, kStart, kEnd).cells) == "3333333333");
    HeroWalk hero(kStart);
    hero.Obey({.from = kStart, .to = kEnd}, &corridor);
    CHECK(Stands(hero));
    CHECK(hero.Walk().Cell() == kEnd);
}

TEST_CASE(
    "[0009-CA-11] no request is longer than 13 steps, starts elsewhere or goes through a blocked cell") {
    constexpr std::uint32_t kWalks = 80;
    constexpr int kTicks = 4'000;
    constexpr int kOrders = 10;
    // In turns, orders that take the place of one another and orders that have the time to end.
    constexpr std::array<std::uint32_t, 2> kTicksPerOrder{15, 400};
    Seen seen;
    for (std::uint32_t seed = 1; seed <= kWalks; ++seed) {
        CAPTURE(seed);
        RandomWalk walk(seed, seen);
        walk.RunWithEverything(kTicks, kTicksPerOrder.at(seed % kTicksPerOrder.size()));
        for (int order = 0; order < kOrders; ++order) {
            walk.RunOneOrder();
        }
    }
    // Everything did happen, many times.
    CHECK(seen.requests > 4'000);
    CHECK(seen.longest > 1'000);
    CHECK(seen.goingOn > 400);
    CHECK(seen.turning > 2'000);
    CHECK(seen.gaveUp > 30);
    CHECK(seen.arrived > 400);
    CHECK(seen.stoppedNear > 200);
    for (std::size_t fate = 0; fate + 1 < kFates; ++fate) {
        CAPTURE(fate);
        CHECK(seen.fates.at(fate) > 400);
    }
}
