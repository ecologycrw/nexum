// CA-16 of slice 8 (INV-13): the frames of MuClient with the map tool, whole, ask for no memory with a replay
// running in them and the five panels open. The program is the real one, in its window, with its workers, its
// session and its cache (MapAppFrames.hpp); the frames are those of its Iterate: the tools with their events,
// the network, the clocks, the readings, the ticks, which apply the events that the replay brings in these
// same frames, and the drawing. The frames in which everybody walks are in MapWalkFrameAllocationTest.cpp.
//
// What is not a common frame happens before the count, and may ask for memory: the start of the program, the
// reading and the first image of a map, and the first frames of each window and of each thing that the
// person does.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/MapTool/MapsPanel.hpp"
#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ReplayServer.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Recording/Recorder.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

#include "ClientSession.hpp"
#include "MapAppFrames.hpp"
#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "MeasuredFrames.hpp"
#include "ScriptedTransport.hpp"
#include "SessionMessages.hpp"
#include "ViewerShell.hpp"

namespace {

namespace platform = nexum::platform;
using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using map_app_frames::ProgramInMemory;
using map_shell::Require;
using measured_frames::kMeasuredFrames;
using mu::online::OnlineClient;
using mu::online::ReplayServer;
using mu::online::ServerState;
using mu::recording::Recording;
using mu::world::ObjectId;
using nexum::core::Vec2;
using nexum::time::Seconds;
using platform::EventKind;
using session_messages::Bytes;

// The objects of the session: the character, another player and a crowd of NPCs and monsters, always in
// view, and a monster that comes and goes.
constexpr ObjectId kHero{0x0200};
constexpr ObjectId kOtherPlayer{0x0201};
constexpr ObjectId kWanderer{0x0021};
constexpr std::uint8_t kCrowd = 24;

// The player test1Dk (0x0201) standing at (140, 120): the C2 12 of HeroEntered with another id, another
// digit in the name and other cells.
[[nodiscard]] Bytes OtherPlayerEntered() {
    Bytes player = session_messages::HeroEntered();
    player[4] = std::byte{0x01};
    player[6] = player[8] = std::byte{140};
    player[7] = player[9] = std::byte{120};
    player[20] = std::byte{'1'};
    return player;
}

// The crowd, in a C2 13 with an entry of 10 bytes for each, as the one of NpcCameIntoView: more lines than
// the panel "Em volta" has room for, in rows of 6 near the character.
[[nodiscard]] Bytes CrowdCameIntoView() {
    Bytes crowd =
        session_messages::Make({0xC2, 0x00, static_cast<std::uint8_t>(5 + (10 * kCrowd)), 0x13, kCrowd});
    for (std::uint8_t index = 0; index < kCrowd; ++index) {
        const auto x = static_cast<std::uint8_t>(142 + (index % 6));
        const auto y = static_cast<std::uint8_t>(114 + (index / 6));
        const auto rotation = static_cast<std::uint8_t>((index % 8) << 4U);
        const Bytes one = session_messages::Make({0x01, index, 0x00, index, x, y, x, y, rotation, 0x00});
        crowd.insert(crowd.end(), one.begin(), one.end());
    }
    return crowd;
}

// The walk of an object (C1 D4) and its place, corrected by the server (C1 15), as in HeroWalked and
// HeroPlaced.
[[nodiscard]] Bytes Walked(ObjectId id, mu::world::Cell from, mu::world::Cell to) {
    return session_messages::Make({0xC1, 0x0A, 0xD4, static_cast<std::uint8_t>(id.value >> 8U),
                                   static_cast<std::uint8_t>(id.value & 0xFFU), from.x, from.y, to.x, to.y,
                                   0x30});
}
[[nodiscard]] Bytes Placed(ObjectId id, mu::world::Cell cell) {
    return session_messages::Make({0xC1, 0x08, 0x15, static_cast<std::uint8_t>(id.value >> 8U),
                                   static_cast<std::uint8_t>(id.value & 0xFFU), cell.x, cell.y, 0x00});
}

// The stats of CurrentStats with this health.
[[nodiscard]] Bytes HealthOf(std::uint8_t health) {
    Bytes stats = session_messages::CurrentStats();
    stats[4] = std::byte{health};
    return stats;
}

// What the server says in the steady game, a step in each tick of the recording, and again from the first
// one: the wanderer comes and goes, the character and the other player walk and are placed, and the health of
// the character goes down and up. Every object ends a round where it started.
constexpr std::size_t kSteps = 4;

[[nodiscard]] std::array<std::vector<Bytes>, kSteps> StepsOfTheWorld() {
    return {{{session_messages::NpcCameIntoView(), session_messages::HeroWalked()},
             {session_messages::HeroPlaced(), HealthOf(104), Walked(kOtherPlayer, {140, 120}, {141, 119})},
             {Placed(kHero, {145, 123}), Walked(kWanderer, {135, 124}, {137, 125})},
             {session_messages::NpcLeftTheView(), HealthOf(110), Placed(kOtherPlayer, {140, 120})}}};
}
constexpr std::size_t kFewestMessagesInAStep = 2;

// A session recorded before the frames, through the live server and the recorder of MuClient, over a
// transport in memory: the way to the world, and then `ticks` ticks, one every 40 ms, each with a step of the
// world.
[[nodiscard]] Recording RecordTheWorld(nexum::debug::Logger& log, std::size_t ticks) {
    test_transport::ScriptedTransport transport;
    mu::recording::Recorder recorder = measured_frames::MakeRecorder(log);
    mu::online::LiveServer server(measured_frames::TestOptions(), transport, log, &recorder);
    OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    Seconds now{0.0};
    const auto tick = [&](const std::vector<Bytes>& messages) {
        for (const Bytes& message : messages) {
            transport.Message(message);
        }
        now += Seconds{nexum::time::kTickDuration};
        client.TakeEvents(now);
        client.AdvanceClock(now);
        client.Tick(now);
    };
    transport.Connected();
    tick({session_messages::Hello(), session_messages::ServerList(), session_messages::ConnectionInfo()});
    transport.Connected();
    tick({session_messages::GameServerEntered(), session_messages::LoginResponse(1),
          session_messages::CharacterList({"test0Dk"}), session_messages::CharacterInformation(),
          session_messages::HeroEntered(), OtherPlayerEntered(), CrowdCameIntoView()});
    REQUIRE(server.State() == mu::session::SessionState::InWorld);
    const auto steps = StepsOfTheWorld();
    for (std::size_t step = 0; step < ticks; ++step) {
        tick(steps[step % kSteps]);
    }
    REQUIRE(client.View().Objects().size() == std::size_t{kCrowd} + 2);
    REQUIRE(client.View().IgnoredEvents() == 0);
    recorder.Finish(client.View(), now, mu::recording::EndReason::Closed);
    REQUIRE_FALSE(recorder.Full());
    return measured_frames::ReadBack(recorder.Bytes());
}

// Where an event of the person happens.
enum class Place : std::uint8_t {
    // Over the map, away from its middle and from the marks, and a little away from there.
    Map,
    MapFarther,
    // The line of the first map in the panel Maps, and, in the panel Around, the first line of the list, the
    // one of the other player, which no object that comes or goes moves, and the key that follows the
    // character. Each one is where the last frame drew it.
    LineOfMap,
    LineOfPlayer,
    FollowKey,
    // Where the pointer already is.
    Same,
};

struct Act {
    EventKind kind = EventKind::PointerMoved;
    Place place = Place::Same;
    float wheel = 0.0F;
};

// The frames between two acts of the person. ImGui takes the events at the start of its next frame, and a
// change of the pointer and one of a button in frames of their own. There are always more ticks in them than
// the steps of the world, so each act of a round meets every step.
constexpr int kActPeriod = 10;

void AddClick(std::vector<Act>& acts, Place place) {
    acts.push_back({.kind = EventKind::PointerMoved, .place = place});
    acts.push_back({.kind = EventKind::MouseButtonPressed});
    acts.push_back({.kind = EventKind::MouseButtonReleased});
}

// The wheel at a place, by so many steps and back.
void AddWheel(std::vector<Act>& acts, Place place, float steps) {
    acts.push_back({.kind = EventKind::PointerMoved, .place = place});
    acts.push_back({.kind = EventKind::WheelTurned, .wheel = steps});
    acts.push_back({.kind = EventKind::WheelTurned, .wheel = -steps});
}

// A round of what a developer does with the tool while the session goes on: the zoom, nearer and back; a
// click on a cell, which the Inspector shows; a click on the line of the other player, whom the Inspector
// shows and who goes to the middle of the map; a drag of the map; the key that follows the character again;
// and the two lists, to their ends and back.
[[nodiscard]] std::vector<Act> RoundOfActs() {
    std::vector<Act> acts;
    AddWheel(acts, Place::Map, 3.0F);
    AddClick(acts, Place::Map);
    AddClick(acts, Place::LineOfPlayer);
    acts.push_back({.kind = EventKind::PointerMoved, .place = Place::Map});
    acts.push_back({.kind = EventKind::MouseButtonPressed});
    acts.push_back({.kind = EventKind::PointerMoved, .place = Place::MapFarther});
    acts.push_back({.kind = EventKind::MouseButtonReleased});
    AddClick(acts, Place::FollowKey);
    AddWheel(acts, Place::LineOfMap, -1000.0F);
    AddWheel(acts, Place::LineOfPlayer, -1000.0F);
    return acts;
}

// What the measured frames showed, in plain numbers, so that counting asks for no memory.
struct SeenInTheTool {
    // The frames in which the Inspector had a cell, or the other player.
    int withCell = 0;
    int withPlayer = 0;
    // The frames that ended with the wanderer in view, and those with the character at each of its cells.
    int withWanderer = 0;
    int heroAtStart = 0;
    int heroAtEnd = 0;
};

// MuClient with the map tool and the replay of `recorded`, over a cache with the index of 60 maps and the map
// of the character.
class ProgramOfTest {
public:
    ProgramOfTest(const Recording& recorded, nexum::debug::Logger& log)
        : m_program("replay", mu::app::ClientOptions{},
                    {map_test_cache::IndexOfManyMaps(), map_test_cache::LargeMap()},
                    PartsOf(recorded, log, m_server), log) {}

    [[nodiscard]] ProgramInMemory& Program() noexcept { return m_program; }
    [[nodiscard]] const ReplayServer& Server() const noexcept { return *m_server; }
    [[nodiscard]] const SeenInTheTool& Seen() const noexcept { return m_seen; }
    void ForgetCounts() noexcept {
        m_seen = {};
        m_program.ForgetCounts();
    }

    // The frames of one round of the acts.
    [[nodiscard]] int RoundFrames() const noexcept { return static_cast<int>(m_acts.size()) * kActPeriod; }

    // Runs `count` whole frames, with the acts of the person, and returns how many failed: a plain number, so
    // that keeping it asks for no memory.
    [[nodiscard]] int Run(int count) {
        int failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            bool good = true;
            if (m_frames % kActPeriod == 0) {
                good = Do(m_acts[m_nextAct]);
                m_nextAct = (m_nextAct + 1) % m_acts.size();
            }
            good = m_program.Frame() && good;
            CountWhatWasSeen();
            ++m_frames;
            failed += good ? 0 : 1;
        }
        return failed;
    }

private:
    // The parts of the session, whose server the test looks at.
    [[nodiscard]] static mu::app::OnlineParts PartsOf(const Recording& recorded, nexum::debug::Logger& log,
                                                      const ReplayServer*& given) {
        mu::app::OnlineParts parts;
        auto server = std::make_unique<ReplayServer>(recorded, log);
        given = server.get();
        parts.server = std::move(server);
        parts.client = std::make_unique<OnlineClient>(*parts.server, log, std::nullopt);
        return parts;
    }

    [[nodiscard]] std::optional<Vec2> At(Place place) const {
        const platform::PixelSize size = m_program.Size();
        const Vec2 over{0.4F * static_cast<float>(size.width), 0.35F * static_cast<float>(size.height)};
        switch (place) {
        case Place::Map:
            return over;
        case Place::MapFarther:
            return Vec2{over.x + 60.0F, over.y + 40.0F};
        case Place::LineOfMap:
            return m_program.Tools().Maps().LineMiddle(0);
        case Place::LineOfPlayer:
            return m_program.Tools().Around().LineMiddle(kOtherPlayer);
        case Place::FollowKey:
            return m_program.Tools().Around().FollowKeyMiddle();
        case Place::Same:
            return m_pointer;
        }
        return std::nullopt;
    }

    // Gives the window an event of the person, and says whether its place was on the screen and the program
    // goes on.
    [[nodiscard]] bool Do(const Act& act) {
        const std::optional<Vec2> place = At(act.place);
        if (!place) {
            return false;
        }
        m_pointer = *place;
        return m_program.Give(act.kind, m_pointer, platform::MouseButton::Left, act.wheel);
    }

    // What is chosen after the last frame, and where the ticks left the world.
    void CountWhatWasSeen() {
        if (const auto chosen = m_program.Tools().Shell().Choice().Current()) {
            const auto cell = mu::maptool::ChosenCellOf(chosen->value, m_program.Tools().Opening().Asked());
            m_seen.withCell += cell ? 1 : 0;
            m_seen.withPlayer += chosen->value == mu::maptool::ValueOfObject(kOtherPlayer) ? 1 : 0;
        }
        const mu::world::WorldView& world = m_program.Client().View();
        m_seen.withWanderer += world.Find(kWanderer) != nullptr ? 1 : 0;
        const mu::world::Cell hero = world.HeroState().position;
        m_seen.heroAtStart += hero == mu::world::Cell{.x = 145, .y = 123} ? 1 : 0;
        m_seen.heroAtEnd += hero == mu::world::Cell{.x = 144, .y = 126} ? 1 : 0;
    }

    // The program owns it.
    const ReplayServer* m_server = nullptr;
    ProgramInMemory m_program;
    std::vector<Act> m_acts = RoundOfActs();
    std::size_t m_nextAct = 0;
    Vec2 m_pointer{0.0F, 0.0F};
    int m_frames = 0;
    SeenInTheTool m_seen;
};

// How many pixels of the image have this color, as the GPUs round it.
[[nodiscard]] std::size_t PixelsOf(const nexum::core::Image& picture, nexum::core::Rgba8 color) {
    std::size_t count = 0;
    for (std::uint32_t y = 0; y < picture.Height(); ++y) {
        for (std::uint32_t x = 0; x < picture.Width(); ++x) {
            count += map_shell::Close(picture.At(x, y), color) ? 1U : 0U;
        }
    }
    return count;
}

} // namespace

// The counter sees the requests made through new, which ImGui also uses (Engine/Authoring), and through the
// memory functions of SDL, on the thread of the frame; the controls are the last test cases of
// FrameAllocationTest.cpp, in the same program. The workers read the map before the measured frames, and what
// they ask for is not counted.
TEST_CASE("[0008-CA-16] after two rounds of the person as warm-up, 1000 frames of the map tool of MuClient, "
          "with a replay running and the five panels open, ask for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    measured_frames::CountingLogSink sink;
    nexum::debug::Logger log(sink);
    // More ticks than the frames of the test can take, one each at most.
    const Recording recorded = RecordTheWorld(log, std::size_t{2} * kMeasuredFrames);
    ProgramOfTest program(recorded, log);
    ProgramInMemory& tool = program.Program();
    tool.OpenTheMap();

    // The warm-up of the tools of the viewer (ViewerFrameAllocationTest.cpp, MeasureFrames): a round, in
    // which ImGui makes each window and list that the acts need, and, after the GPU has run everything, a
    // second one, in which the two command buffers that the measured frames take do every kind of frame.
    REQUIRE(program.Run(program.RoundFrames()) == 0);
    REQUIRE(tool.WaitForIdle());
    REQUIRE(program.Run(program.RoundFrames()) == 0);
    program.ForgetCounts();

    const std::size_t ticksBefore = program.Server().Ticks();
    const std::size_t messagesBefore = program.Server().Messages();
    const std::size_t checkpointsBefore = program.Server().Checkpoints();
    const std::uint64_t linesBefore = sink.Messages();
    int failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = program.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);

    // The replay ran in the measured frames, and is still in the middle of the recording without a
    // difference: each frame with ticks applied and compared a tick of the recording, with the messages of a
    // step of the world, and there is a checkpoint every 5 s of the recording.
    const SeenInTheTool seen = program.Seen();
    CHECK(program.Server().Status().state == ServerState::InWorld);
    const std::size_t ticks = program.Server().Ticks() - ticksBefore;
    CHECK(ticks == tool.Counts().withTicks);
    CHECK(ticks > 600);
    CHECK(program.Server().Messages() - messagesBefore + kFewestMessagesInAStep >=
          ticks * kFewestMessagesInAStep);
    CHECK(program.Server().Checkpoints() - checkpointsBefore >= 4);
    CHECK(tool.Client().DroppedEvents() == 0);
    CHECK(tool.Client().View().IgnoredEvents() == 0);
    // Each event that changes the world writes a line.
    CHECK(sink.Messages() - linesBefore > ticks);
    // The world changed under the panels: the wanderer came and went, and the character walked.
    CHECK(seen.withWanderer > 100);
    CHECK(seen.withWanderer < kMeasuredFrames - 100);
    CHECK(seen.heroAtStart > 100);
    CHECK(seen.heroAtEnd > 100);

    // Every frame drew the five panels and reached the target, with the image of the map; the Inspector had a
    // cell in some frames, and the other player in others.
    map_app_frames::CheckEveryFrameDrewTheTool(tool, kMeasuredFrames);
    CHECK(seen.withCell > 100);
    CHECK(seen.withPlayer > 100);
    CHECK(seen.withCell + seen.withPlayer == kMeasuredFrames);

    // What the last of them left in the target: the marks of the objects and the colors of the map.
    const nexum::core::Image picture = Require(tool.Target().ReadImage());
    for (const nexum::core::Rgba8 color : {mu::maptool::kHeroMarkColor, mu::maptool::kOtherPlayerMarkColor,
                                           mu::maptool::kNpcOrMonsterMarkColor, mu::maptool::kGroundColor,
                                           mu::maptool::kAttributeLayers.front().color}) {
        CAPTURE(int{color.r});
        CAPTURE(int{color.g});
        CAPTURE(int{color.b});
        CHECK(PixelsOf(picture, color) > 50);
    }
    // And the text of the panels, each with what it is for.
    const std::string text = viewer_shell::TextShownBy(tool.Tools().Shell(), tool.Size());
    for (const std::string_view part : {"60 mapas", "World1, grade 1", "chão", "só o cliente anda",
                                        "Sessão: no mundo", "test0Dk (14", "test1Dk", "objetos em volta"}) {
        CAPTURE(part);
        CHECK(viewer_shell::Shows(text, part));
    }
}
