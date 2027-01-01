#pragma once

// A session in which everybody walks, for the tests of the memory of the frames (CA-17 of slice 9, INV-13;
// FrameAllocationTest.cpp and MapWalkFrameAllocationTest.cpp): the map where they walk, a server in memory
// that answers each request of the character in one of the ways of the plan ("A previsão, caso a caso") and
// has more than two hundred others walk all the time, the player who orders the character, what a client had
// in each frame, and the same session recorded. After the way to the world, nothing here asks for memory: the
// messages are made before, and the answers are written over a message that is already there.
//
// Everything goes by the requests and by the frames, and nothing by a clock, so each run has the same walks.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/Transport.hpp"
#include "Mu/Recording/Recorder.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/Net/Connection.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

#include "MeasuredFrames.hpp"
#include "SessionMessages.hpp"
#include "WalkTestMap.hpp"

namespace walking_session {

using mu::world::Cell;
using mu::world::ObjectId;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using session_messages::Bytes;

inline constexpr ObjectId kHero{0x0200};
// A player who goes again and again to the cell where another one stands, which takes both searches of a way.
inline constexpr ObjectId kVisitor{0x0201};
inline constexpr ObjectId kStander{0x0202};
// A monster who comes into view on its way and leaves.
inline constexpr ObjectId kWanderer{0x0021};
// One who walks the longest way, of 26 steps, and one whose way is longer than anybody walks, 36 steps, and
// who is at its end at once.
inline constexpr ObjectId kLongWalker{0x0301};
inline constexpr ObjectId kJumper{0x0302};
// The others, from this id on, in rows of kCrowdInARow. A test may have fewer of them.
inline constexpr std::uint16_t kFirstOfCrowd = 0x1000;
inline constexpr std::size_t kCrowd = 200;
inline constexpr std::size_t kCrowdInARow = 20;

// Where the character starts, and where each cycle of the answers puts it back.
inline constexpr Cell kHome{128, 128};
// The points that the player sends the character to, one after the other: one at the end of a way of more
// than one request, a wall, which it only comes near, and the start.
inline constexpr GridCell kFar{.x = 148, .y = 128};
inline constexpr GridCell kInTheWall{.x = 151, .y = 122};
inline constexpr std::array<GridCell, 3> kRound{kFar, kInTheWall, GridCell{.x = 128, .y = 128}};
// Where a click in the middle of a request sends it.
inline constexpr GridCell kDetour{.x = 134, .y = 122};
// Where the server has it walk when nobody asked for that, away from every way between the points. In the
// first cycle it is farther, at the end of a way longer than any other, so the lists that draw the way are at
// their largest from then on.
inline constexpr Cell kUnaskedEnd{132, 133};
inline constexpr Cell kFirstUnaskedEnd{112, 126};

inline constexpr Cell kVisitorStart{138, 132};
inline constexpr Cell kStanderCell{144, 132};
inline constexpr Cell kLongStart{116, 100};
inline constexpr Cell kLongEnd{118, 100};
inline constexpr Cell kJumpStart{122, 95};
inline constexpr Cell kJumpEnd{124, 95};

// The map: an open field with the wall of the round and two blocks, each with a passage one cell wide that
// goes up and comes down again, for the two long ways.
[[nodiscard]] inline nexum::gridrpg::AttributeGrid Map() {
    using walk_test_map::Area;
    constexpr std::uint8_t kOpen = 0;
    return walk_test_map::MakeGrid(
        {Area{.left = 150, .right = 152, .top = 121, .bottom = 123},
         Area{.left = 115, .right = 119, .top = 99, .bottom = 114},
         Area{.left = 116, .right = 116, .top = 100, .bottom = 113, .value = kOpen},
         Area{.left = 118, .right = 118, .top = 100, .bottom = 113, .value = kOpen},
         Area{.left = 117, .right = 117, .top = 113, .bottom = 113, .value = kOpen},
         Area{.left = 121, .right = 125, .top = 94, .bottom = 114},
         Area{.left = 122, .right = 122, .top = 95, .bottom = 113, .value = kOpen},
         Area{.left = 124, .right = 124, .top = 95, .bottom = 113, .value = kOpen},
         Area{.left = 123, .right = 123, .top = 113, .bottom = 113, .value = kOpen}});
}

// What the server does with a request of the character.
enum class Answer : std::uint8_t {
    // Walks all of it.
    Whole,
    // Walks only its first step.
    Shorter,
    // Has it walk somewhere else, which nobody asked for.
    Unasked,
    // Puts it on kHome.
    Corrected,
    // Says nothing, and the client gives up after 10 seconds.
    None,
};

// The answers, one for each request, and again from the first one. The last one puts the character where it
// was at the start, so every cycle has the same walks, but for the first walk that nobody asked for.
inline constexpr std::array kAnswers{Answer::Whole, Answer::Whole, Answer::Whole,   Answer::Whole,
                                     Answer::Whole, Answer::Whole, Answer::Shorter, Answer::None,
                                     Answer::Whole, Answer::Whole, Answer::Unasked, Answer::Corrected};
// The request of each cycle in the middle of which the player changes their mind, and how many frames after
// it left.
inline constexpr std::size_t kClickedRequest = 3;
inline constexpr std::uint64_t kFramesToTheClick = 10;
// The request of each cycle that the server does not answer.
inline constexpr std::size_t kUnansweredRequest = 7;
static_assert(kAnswers[kUnansweredRequest] == Answer::None);

// The server, as a transport of the live one of MuClient. Its first frames bring the way to the world, and
// may ask for memory.
class WalkingServer final : public mu::online::Transport {
public:
    // At most kCrowd in the crowd.
    explicit WalkingServer(std::size_t crowd = kCrowd)
        : m_stages{
              {session_messages::Hello(), session_messages::ServerList(), session_messages::ConnectionInfo()},
              {session_messages::GameServerEntered(), session_messages::LoginResponse(1),
               session_messages::CharacterList({"test0Dk"}),
               session_messages::CharacterInformationAt(kHome.x, kHome.y),
               session_messages::HeroEnteredAt(kHome.x, kHome.y, kHome.x, kHome.y),
               Standing(kVisitor, kVisitorStart), Standing(kStander, kStanderCell),
               Standing(kLongWalker, kLongStart), Standing(kJumper, kJumpStart), CrowdCameIntoView(crowd)}},
          m_visitor(ThereAndBack(kVisitor, kVisitorStart, kStanderCell)),
          m_longWalker(ThereAndBack(kLongWalker, kLongStart, kLongEnd)),
          m_jumper(ThereAndBack(kJumper, kJumpStart, kJumpEnd)),
          m_wandererEntered(session_messages::NpcEnteredAt(130, 118, 134, 119)),
          m_wandererLeft(session_messages::NpcLeftTheView()) {
        m_crowd.reserve(crowd);
        for (std::size_t index = 0; index < crowd; ++index) {
            const Cell start = StartOfCrowd(index);
            m_crowd.push_back(
                ThereAndBack(IdOfCrowd(index), start, Cell{static_cast<std::uint8_t>(start.x + 4), start.y}));
        }
    }

    [[nodiscard]] static ObjectId IdOfCrowd(std::size_t index) noexcept {
        return ObjectId{static_cast<std::uint16_t>(kFirstOfCrowd + index)};
    }

    void Open(const mu::session::Endpoint& endpoint) override { m_epoch = endpoint.epoch; }
    void Close() override {}

    // Takes a request to walk (C1, the length and D4; section 8 of the protocol spec), and only counts the
    // other messages, as the ping.
    nexum::core::Result<void> Send(std::span<const std::byte> message) override {
        ++m_sent;
        if (message.size() > kRequestHeader && message[2] == std::byte{0xD4}) {
            TakeRequest(message);
        }
        return {};
    }

    std::size_t Deliver(mu::session::Session& session, Seconds now) override {
        // Every event of this call belongs to the connection open when it starts, even if the session opens
        // another one while it handles them.
        const mu::session::SessionEpoch epoch = m_epoch;
        const std::uint64_t before = m_delivered;
        const auto hand = [&](std::span<const std::byte> message) {
            session.Handle(epoch, {.kind = nexum::net::EventKind::Message, .message = message, .reason = {}},
                           now);
            ++m_delivered;
        };
        if (m_nextStage < m_stages.size()) {
            const std::vector<Bytes>& stage = m_stages[m_nextStage++];
            session.Handle(epoch, {.kind = nexum::net::EventKind::Connected, .message = {}, .reason = {}},
                           now);
            std::ranges::for_each(stage, hand);
            return stage.size() + 1;
        }
        HandTheOthers(hand);
        HandTheAnswers(hand);
        ++m_frame;
        return static_cast<std::size_t>(m_delivered - before);
    }

    // The frames that bring the way to the world.
    [[nodiscard]] int StageCount() const noexcept { return static_cast<int>(m_stages.size()); }
    // The messages that came, and the requests to walk and the other messages that left.
    [[nodiscard]] std::uint64_t Delivered() const noexcept { return m_delivered; }
    [[nodiscard]] std::uint64_t Requests() const noexcept { return m_requests; }
    [[nodiscard]] std::uint64_t OtherMessagesSent() const noexcept { return m_sent - m_requests; }
    // The place of the last request in the cycle of the answers, and the frames since it left; nothing before
    // the first one.
    [[nodiscard]] std::optional<std::size_t> PlaceInCycle() const noexcept {
        return m_requests == 0 ? std::nullopt : std::optional((m_requests - 1) % kAnswers.size());
    }
    [[nodiscard]] std::uint64_t FramesSinceTheRequest() const noexcept { return m_frame - m_requestFrame; }

private:
    // The two walks of somebody who goes to a cell and comes back.
    struct Walks {
        Bytes there;
        Bytes back;
    };

    // A message that waits for its frame. It has room for the walk (10 bytes) and for the correction (8).
    struct Waiting {
        std::uint64_t frame = 0;
        std::array<std::byte, 10> bytes{};
        std::size_t size = 0;
    };

    static constexpr std::size_t kRequestHeader = 6;
    // An answer takes this many frames, so a click may leave before the answer to the request before it.
    static constexpr std::uint64_t kAnswerFrames = 3;
    // Everybody walks one way in this many frames, about 54 ticks, and back in the next ones; the longest way
    // takes 224 ticks, and has more of them.
    static constexpr std::uint64_t kTurnFrames = 40;
    static constexpr std::uint64_t kLongTurnFrames = 200;

    [[nodiscard]] static Bytes Standing(ObjectId id, Cell cell) {
        return session_messages::PlayerEnteredAt(id.value, cell.x, cell.y, cell.x, cell.y);
    }
    [[nodiscard]] static Walks ThereAndBack(ObjectId id, Cell start, Cell end) {
        return {.there = session_messages::WalkedBetween(id.value, start.x, start.y, end.x, end.y),
                .back = session_messages::WalkedBetween(id.value, end.x, end.y, start.x, start.y)};
    }
    [[nodiscard]] static Cell StartOfCrowd(std::size_t index) noexcept {
        return {static_cast<std::uint8_t>(100 + (3 * (index % kCrowdInARow))),
                static_cast<std::uint8_t>(136 + (index / kCrowdInARow))};
    }

    // The crowd, in a C2 13 with an entry of 10 bytes for each, as the one of NpcEnteredAt.
    [[nodiscard]] static Bytes CrowdCameIntoView(std::size_t count) {
        REQUIRE(count <= kCrowd);
        const std::size_t size = 5 + (10 * count);
        Bytes crowd = session_messages::Make({0xC2, static_cast<std::uint8_t>(size >> 8U),
                                              static_cast<std::uint8_t>(size & 0xFFU), 0x13,
                                              static_cast<std::uint8_t>(count)});
        for (std::size_t index = 0; index < count; ++index) {
            const ObjectId id = IdOfCrowd(index);
            const Cell cell = StartOfCrowd(index);
            const Bytes one = session_messages::Make(
                {static_cast<std::uint8_t>(id.value >> 8U), static_cast<std::uint8_t>(id.value & 0xFFU), 0x00,
                 static_cast<std::uint8_t>(index % 60), cell.x, cell.y, cell.x, cell.y, 0x30, 0x00});
            crowd.insert(crowd.end(), one.begin(), one.end());
        }
        return crowd;
    }

    // The messages about the others that come in this frame: a few of the crowd, and each one of the special
    // ones in a frame of the turn.
    template <typename Hand>
    void HandTheOthers(const Hand& hand) {
        const std::uint64_t frame = m_frame % kTurnFrames;
        const bool goes = (m_frame / kTurnFrames) % 2 == 0;
        for (std::size_t index = frame; index < m_crowd.size(); index += kTurnFrames) {
            hand(goes ? m_crowd[index].there : m_crowd[index].back);
        }
        if (frame == 1) {
            hand(goes ? m_visitor.there : m_visitor.back);
        } else if (frame == 2) {
            hand(m_wandererEntered);
        } else if (frame == 3) {
            hand(goes ? m_jumper.there : m_jumper.back);
        } else if (frame == kTurnFrames - 5) {
            hand(m_wandererLeft);
        }
        if (m_frame % kLongTurnFrames == 4) {
            hand((m_frame / kLongTurnFrames) % 2 == 0 ? m_longWalker.there : m_longWalker.back);
        }
    }

    template <typename Hand>
    void HandTheAnswers(const Hand& hand) {
        std::size_t handed = 0;
        while (handed < m_waitingCount && m_waiting.at(handed).frame <= m_frame) {
            const Waiting& answer = m_waiting.at(handed);
            hand(std::span<const std::byte>(answer.bytes).first(answer.size));
            ++handed;
        }
        std::copy(m_waiting.begin() + static_cast<std::ptrdiff_t>(handed),
                  m_waiting.begin() + static_cast<std::ptrdiff_t>(m_waitingCount), m_waiting.begin());
        m_waitingCount -= handed;
    }

    void TakeRequest(std::span<const std::byte> message) {
        const Answer kind = kAnswers.at(m_requests % kAnswers.size());
        ++m_requests;
        m_requestFrame = m_frame;
        const Cell source{std::to_integer<std::uint8_t>(message[3]),
                          std::to_integer<std::uint8_t>(message[4])};
        const auto steps = std::to_integer<std::size_t>(message[5] & std::byte{0x0F});
        Cell end = source;
        Cell first = source;
        for (std::size_t step = 0; step < steps; ++step) {
            const std::byte pair = message[kRequestHeader + (step / 2)];
            const std::byte direction = step % 2 == 0 ? pair >> 4U : pair & std::byte{0x0F};
            const mu::world::CellStep way =
                mu::world::kDirectionSteps.at(std::to_integer<std::size_t>(direction));
            end = {static_cast<std::uint8_t>(end.x + way.x), static_cast<std::uint8_t>(end.y + way.y)};
            if (step == 0) {
                first = end;
            }
        }
        switch (kind) {
        case Answer::Whole:
            TellTheWalk(source, end);
            return;
        case Answer::Shorter:
            TellTheWalk(source, first);
            return;
        case Answer::Unasked:
            TellTheWalk(source, m_requests <= kAnswers.size() ? kFirstUnaskedEnd : kUnaskedEnd);
            return;
        case Answer::Corrected:
            Tell({std::byte{0xC1}, std::byte{0x08}, std::byte{0x15}, std::byte{0x02}, std::byte{0x00},
                  std::byte{kHome.x}, std::byte{kHome.y}},
                 8);
            return;
        case Answer::None:
            return;
        }
    }

    // The walk of the character (C1 D4), as in session_messages::HeroWalked.
    void TellTheWalk(Cell from, Cell to) {
        Tell({std::byte{0xC1}, std::byte{0x0A}, std::byte{0xD4}, std::byte{0x02}, std::byte{0x00},
              std::byte{from.x}, std::byte{from.y}, std::byte{to.x}, std::byte{to.y}, std::byte{0x30}},
             10);
    }

    void Tell(const std::array<std::byte, 10>& bytes, std::size_t size) {
        m_waiting.at(m_waitingCount) = {.frame = m_frame + kAnswerFrames, .bytes = bytes, .size = size};
        ++m_waitingCount;
    }

    std::vector<std::vector<Bytes>> m_stages;
    std::size_t m_nextStage = 0;
    mu::session::SessionEpoch m_epoch;
    std::vector<Walks> m_crowd;
    Walks m_visitor;
    Walks m_longWalker;
    Walks m_jumper;
    Bytes m_wandererEntered;
    Bytes m_wandererLeft;
    // The answers that wait for their frame, in order: at most as many as the client may have without one.
    std::array<Waiting, 4> m_waiting{};
    std::size_t m_waitingCount = 0;
    // The frames in the world, and the one of the last request.
    std::uint64_t m_frame = 0;
    std::uint64_t m_requestFrame = 0;
    std::uint64_t m_requests = 0;
    std::uint64_t m_sent = 0;
    std::uint64_t m_delivered = 0;
};

// A log output that counts the lines that the walks write in the middle of the session, and the errors.
class WalkLogSink final : public nexum::debug::LogSink {
public:
    void Write(const nexum::debug::LogRecord& record) noexcept override {
        ++m_messages;
        m_errors += record.level == nexum::debug::LogLevel::Error ? 1U : 0U;
        m_gaveUp += record.message.starts_with("the server did not answer a walk in time") ? 1U : 0U;
        m_missed += record.message.starts_with("the character did not reach the point") ? 1U : 0U;
    }

    [[nodiscard]] std::uint64_t Messages() const noexcept { return m_messages; }
    [[nodiscard]] std::uint64_t Errors() const noexcept { return m_errors; }
    // The requests that the client gave up on, and the points of the round of --walk that were not reached.
    [[nodiscard]] std::uint64_t GaveUp() const noexcept { return m_gaveUp; }
    [[nodiscard]] std::uint64_t Missed() const noexcept { return m_missed; }

private:
    std::uint64_t m_messages = 0;
    std::uint64_t m_errors = 0;
    std::uint64_t m_gaveUp = 0;
    std::uint64_t m_missed = 0;
};

// The player, for the frames without the map tool, whose round and whose clicks order the same there: the
// character goes from one point of the round to the next, and in the middle of a request of each cycle it is
// sent to another cell.
class Player {
public:
    // Before the ticks of a frame.
    void Order(mu::online::OnlineClient& client, const WalkingServer& server) {
        const mu::rules::HeroWalk* const hero = client.WalkOfHero();
        if (hero == nullptr || client.CheckOrder() != mu::online::OrderOutcome::Taken) {
            return;
        }
        if (server.PlaceInCycle() != kClickedRequest) {
            m_changedTheirMind = false;
        } else if (!m_changedTheirMind && server.FramesSinceTheRequest() >= kFramesToTheClick) {
            m_changedTheirMind = true;
            static_cast<void>(client.OrderWalk(kDetour));
            return;
        }
        if (!hero->Target() && !hero->Walk().IsWalking()) {
            static_cast<void>(client.OrderWalk(kRound.at(m_next)));
            m_next = (m_next + 1) % kRound.size();
        }
    }

private:
    std::size_t m_next = 0;
    bool m_changedTheirMind = false;
};

// What a client had at the end of each frame, in plain numbers, so that counting asks for no memory.
struct WalksSeen {
    int frames = 0;
    // The frames in which the character walked, and in which it had an order.
    int heroWalked = 0;
    int heroOrdered = 0;
    // The most cells that it had in front of it, those of the requests and of the rest of the way.
    std::size_t longestWay = 0;
    // Those in which more than a quarter of the crowd walked, the visitor was on its way to the cell of the
    // one who stands, the long walker had more than 20 cells in front of it, and the jumper was at each end.
    int crowdWalked = 0;
    int visitorCame = 0;
    int longWay = 0;
    int jumperAtStart = 0;
    int jumperAtEnd = 0;
    // Those with the wanderer in view, on its way.
    int wandererWalked = 0;

    // `crowd` is how many the crowd of the session has.
    void Look(const mu::online::OnlineClient& client, std::size_t crowd = kCrowd) {
        ++frames;
        if (const mu::rules::HeroWalk* const hero = client.WalkOfHero()) {
            heroWalked += hero->Walk().IsWalking() ? 1 : 0;
            heroOrdered += hero->Target() ? 1 : 0;
            longestWay = std::max(longestWay, hero->Walk().CellsAhead().size() + hero->CellsToAsk().size());
        }
        // One in every eight says it for all.
        constexpr std::size_t kEach = 8;
        std::size_t walking = 0;
        for (std::size_t index = 0; index < crowd; index += kEach) {
            if (IsWalking(client, WalkingServer::IdOfCrowd(index))) {
                ++walking;
            }
        }
        crowdWalked += walking * 4 > crowd / kEach ? 1 : 0;
        const auto* const visitor = client.WalkOf(kVisitor);
        const bool isComing = visitor != nullptr && !visitor->CellsAhead().empty() &&
                              visitor->CellsAhead().back() == mu::world::GridCellOf(kStanderCell);
        visitorCame += isComing ? 1 : 0;
        const auto* const longWalker = client.WalkOf(kLongWalker);
        longWay += longWalker != nullptr && longWalker->CellsAhead().size() > 20 ? 1 : 0;
        const auto* const jumper = client.WalkOf(kJumper);
        const bool jumperStands = jumper != nullptr && !jumper->IsWalking();
        jumperAtStart += jumperStands && jumper->Cell() == mu::world::GridCellOf(kJumpStart) ? 1 : 0;
        jumperAtEnd += jumperStands && jumper->Cell() == mu::world::GridCellOf(kJumpEnd) ? 1 : 0;
        wandererWalked += IsWalking(client, kWanderer) ? 1 : 0;
    }

    [[nodiscard]] static bool IsWalking(const mu::online::OnlineClient& client, ObjectId id) {
        const auto* const walk = client.WalkOf(id);
        return walk != nullptr && walk->IsWalking();
    }
};

// Everybody walked in the frames, in each of the ways that they have.
inline void CheckEverybodyWalked(const WalksSeen& seen) {
    CHECK(seen.heroWalked > seen.frames / 3);
    CHECK(seen.crowdWalked > seen.frames / 3);
    CHECK(seen.visitorCame > seen.frames / 10);
    CHECK(seen.longWay > seen.frames / 20);
    CHECK(seen.jumperAtStart > seen.frames / 4);
    CHECK(seen.jumperAtEnd > seen.frames / 4);
    CHECK(seen.jumperAtStart + seen.jumperAtEnd == seen.frames);
    CHECK(seen.wandererWalked > seen.frames / 10);
}

// The session of the server and of the player, recorded in frames of the times of the measured ones
// (MeasuredFrames.hpp), so a replay in such frames goes at the same pace.
[[nodiscard]] inline mu::recording::Recording RecordWalks(nexum::debug::Logger& log, int frames) {
    WalkingServer transport;
    mu::recording::Recorder recorder = measured_frames::MakeRecorder(log);
    mu::online::LiveServer server(measured_frames::TestOptions(), transport, log, &recorder);
    mu::online::OnlineClient client(server, log, std::nullopt);
    Player player;
    nexum::time::TickClock ticks;
    client.Start(Seconds{0.0});
    Seconds now{0.0};
    for (int frame = 0; frame < frames; ++frame) {
        const Seconds frameTime{measured_frames::kFrameTimes[static_cast<std::size_t>(frame) %
                                                             measured_frames::kFrameTimes.size()]};
        now += frameTime;
        client.TakeEvents(now);
        client.AdvanceClock(now);
        if (client.NeedsMapOfHero()) {
            client.SetMapOfHero(Map());
        }
        player.Order(client, transport);
        const auto due = ticks.AdvanceFrame(frameTime).count;
        for (auto tick = due; tick > 0; --tick) {
            client.Tick(now);
        }
    }
    REQUIRE(server.State() == mu::session::SessionState::InWorld);
    REQUIRE(client.View().IgnoredEvents() == 0);
    REQUIRE(recorder.Commands() > kAnswers.size());
    // The messages of a last frame without a tick wait for one.
    client.ApplyEvents();
    client.EndTick(now);
    recorder.Finish(client.View(), now, mu::recording::EndReason::Closed);
    REQUIRE_FALSE(recorder.Full());
    return measured_frames::ReadBack(recorder.Bytes());
}

} // namespace walking_session
