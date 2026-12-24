// CA-16 of slice 8 (INV-13): the frames of MuClient with the map tool, whole, ask for no memory with a replay
// running in them and the five panels open. The program is the real one (App/Private/MapApp.hpp), in its
// window, with its workers, its session and its cache; the frames are those of its Iterate: the tools with
// their events, the network, the clocks, the readings, the ticks, which apply the events that the replay
// brings in these same frames, and the drawing. Two things of a frame are given by the test (MapApp::Frame):
// its times, so nothing depends on how fast the computer is, and its drawing, which goes to a target without
// a window of the same GPU, as in the other tests of the frames (docs/modules/mu-maptool.md, "Testes").
//
// What is not a common frame happens before the count, and may ask for memory: the start of the program, the
// reading and the first image of a map, and the first frames of each window and of each thing that the
// person does.
#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "ClientSession.hpp"
#include "MapApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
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
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/TestSupport/ExpectedGpuBackend.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "MeasuredFrames.hpp"
#include "ScriptedTransport.hpp"
#include "SessionMessages.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"

namespace {

namespace platform = nexum::platform;
namespace render = nexum::render;
using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using map_shell::Require;
using measured_frames::kFrameTimes;
using measured_frames::kMeasuredFrames;
using mu::app::MapApp;
using mu::online::OnlineClient;
using mu::online::ReplayServer;
using mu::online::ServerState;
using mu::recording::Recording;
using mu::world::ObjectId;
using nexum::core::Vec2;
using nexum::time::Seconds;
using platform::AppStatus;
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
        client.ApplyEvents(now);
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

// The five panels, by the end of the names of their windows: the shell names the window of a panel with its
// text and, after ###, its fixed name (ToolShell.hpp).
constexpr std::array<std::string_view, 5> kPanelWindows{"###Inspector", "###Map", "###Maps", "###Layers",
                                                        "###Around"};
constexpr std::size_t kPanelCount = kPanelWindows.size();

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
struct Shown {
    // The frames in which ImGui drew the window of each panel, in the order of kPanelWindows.
    std::array<int, kPanelCount> panels{};
    // The frames whose drawing reached the target, with the image of the map and the tools.
    int drawn = 0;
    // The frames in which the Inspector had a cell, or the other player.
    int withCell = 0;
    int withPlayer = 0;
    // The frames that ended with the wanderer in view, and those with the character at each of its cells.
    int withWanderer = 0;
    int heroAtStart = 0;
    int heroAtEnd = 0;
    // The frames that ran at least one tick.
    std::size_t withTicks = 0;
};

// MuClient with the map tool and the replay of `recorded`, over a cache in memory with the index of 60 maps
// and the map of the character. The arrangement of its windows goes to a folder of the test.
class ProgramOfTest {
public:
    ProgramOfTest(const Recording& recorded, nexum::debug::Logger& log) {
        // CTest may run the two runs of this program on Windows at the same time.
        const bool named =
            platform::EnvironmentPath(nexum::test_support::kExpectedGpuBackendVariable).has_value();
        mu::app::ClientOptions options;
        options.userFolder =
            nexum::test_support::FreshFolder("map_app_frames", named ? "named_backend" : "any_backend")
                .string();
        auto cache = std::make_unique<nexum::assets::Vfs>();
        std::vector<map_test_cache::CacheFile> files{map_test_cache::IndexOfManyMaps(),
                                                     map_test_cache::LargeMap()};
        const auto mounted = cache->Mount(
            std::make_unique<viewer_setup::MemorySource>(std::move(files), std::chrono::milliseconds{0}), 1);
        REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
        mu::app::OnlineParts parts;
        auto server = std::make_unique<ReplayServer>(recorded, log);
        m_server = server.get();
        parts.server = std::move(server);
        parts.client = std::make_unique<OnlineClient>(*parts.server, log, std::nullopt);
        m_client = parts.client.get();
        m_app = Require(MapApp::Create(options, std::move(cache),
                                       mu::app::ClientSession(std::move(parts), nullptr, log), log));
        const platform::PixelSize size = m_app->Window().Size();
        m_target.emplace(Require(render::OffscreenTarget::Create(
            m_app->Window().Device(), render::TargetSize{.width = size.width, .height = size.height})));
        m_draw = [this](const render::SceneList& scene, const render::OverlayList& tools) {
            return DrawWithoutTheWindow(scene, tools);
        };
    }

    [[nodiscard]] MapApp& App() noexcept { return *m_app; }
    [[nodiscard]] const ReplayServer& Server() const noexcept { return *m_server; }
    [[nodiscard]] const OnlineClient& Client() const noexcept { return *m_client; }
    [[nodiscard]] render::OffscreenTarget& Target() noexcept { return *m_target; }
    [[nodiscard]] const Shown& Counts() const noexcept { return m_shown; }
    void ForgetCounts() noexcept { m_shown = {}; }

    // The first frames, drawn into the window: the ticks that bring the character, and then frames without
    // time, so no tick, until the workers read the list and the map and the window shows them. The replay is
    // then always at the same place, however long the workers and the window took.
    void OpenTheMap() {
        for (int frame = 0; frame < 5; ++frame) {
            FrameInWindow(Seconds{nexum::time::kTickDuration});
        }
        REQUIRE(m_client->View().HeroState().loaded);
        const nexum::time::MonotonicClock clock;
        while (!ShowsTheMap() && clock.Elapsed() < viewer_setup::kPatience) {
            FrameInWindow(Seconds{0.0});
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(ShowsTheMap());
        m_opening = m_app->Tools().ShownMap()->opening;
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
            const Seconds frameTime{kFrameTimes[m_nextTime]};
            m_nextTime = (m_nextTime + 1) % kFrameTimes.size();
            m_now += frameTime;
            m_shown.withTicks += m_ticks.AdvanceFrame(frameTime).count > 0 ? 1U : 0U;
            good = m_app->Frame(m_now, frameTime, m_draw) == AppStatus::Continue && good;
            CountWhatWasShown();
            ++m_frames;
            failed += good ? 0 : 1;
        }
        return failed;
    }

private:
    void FrameInWindow(Seconds frameTime) {
        m_now += frameTime;
        static_cast<void>(m_ticks.AdvanceFrame(frameTime));
        REQUIRE(m_app->Frame(m_now, frameTime) == AppStatus::Continue);
    }

    // Whether the window showed the last frame, with the tools and the image of the map, and the list came.
    [[nodiscard]] bool ShowsTheMap() {
        return m_app->Tools().List().State() == mu::maptool::MapListState::Listed &&
               m_app->Tools().ShownMap() != nullptr && m_app->Window().LastFrameStats().overlay.draws > 0;
    }

    [[nodiscard]] nexum::core::Result<render::FrameOutcome>
    DrawWithoutTheWindow(const render::SceneList& scene, const render::OverlayList& tools) {
        auto& window = m_app->Window();
        auto drawn = m_target->DrawScene(scene, window.Meshes(), window.Textures(), tools);
        if (!drawn) {
            return tl::unexpected(drawn.error());
        }
        const mu::maptool::AskedMap* const map = m_app->Tools().ShownMap();
        const bool whole = m_target->LastFrameStats().overlay.draws > 0 && map != nullptr;
        m_shown.drawn += whole && map->opening == m_opening ? 1 : 0;
        return render::FrameOutcome::Shown;
    }

    [[nodiscard]] std::optional<Vec2> At(Place place) const {
        const platform::PixelSize size = m_app->Window().Size();
        const Vec2 over{0.4F * static_cast<float>(size.width), 0.35F * static_cast<float>(size.height)};
        switch (place) {
        case Place::Map:
            return over;
        case Place::MapFarther:
            return Vec2{over.x + 60.0F, over.y + 40.0F};
        case Place::LineOfMap:
            return m_app->Tools().Maps().LineMiddle(0);
        case Place::LineOfPlayer:
            return m_app->Tools().Around().LineMiddle(kOtherPlayer);
        case Place::FollowKey:
            return m_app->Tools().Around().FollowKeyMiddle();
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
        platform::Event event;
        event.kind = act.kind;
        event.window = m_app->Window().PlatformWindow().Id();
        event.pointer = m_pointer;
        event.button = platform::MouseButton::Left;
        event.wheel = Vec2{0.0F, act.wheel};
        return m_app->OnEvent(event) == AppStatus::Continue;
    }

    // What the last frame drew, from the drawing that ImGui made, where each window has its list
    // (ImDrawList::_OwnerName, its name), what is chosen, and where the ticks left the world.
    void CountWhatWasShown() {
        std::array<bool, kPanelCount> drawn{};
        if (const ImDrawData* const drawData = ImGui::GetDrawData(); drawData != nullptr) {
            for (const ImDrawList* const drawList : drawData->CmdLists) {
                const std::string_view owner = drawList->_OwnerName != nullptr ? drawList->_OwnerName : "";
                for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
                    const bool its = owner.ends_with(kPanelWindows[panel]) && drawList->VtxBuffer.Size > 0;
                    drawn[panel] = drawn[panel] || its;
                }
            }
        }
        for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
            m_shown.panels[panel] += drawn[panel] ? 1 : 0;
        }
        if (const auto chosen = m_app->Tools().Shell().Choice().Current()) {
            const auto cell = mu::maptool::ChosenCellOf(chosen->value, m_app->Tools().Opening().Asked());
            m_shown.withCell += cell ? 1 : 0;
            m_shown.withPlayer += chosen->value == mu::maptool::ValueOfObject(kOtherPlayer) ? 1 : 0;
        }
        const mu::world::WorldView& world = m_client->View();
        m_shown.withWanderer += world.Find(kWanderer) != nullptr ? 1 : 0;
        const mu::world::Cell hero = world.HeroState().position;
        m_shown.heroAtStart += hero == mu::world::Cell{.x = 145, .y = 123} ? 1 : 0;
        m_shown.heroAtEnd += hero == mu::world::Cell{.x = 144, .y = 126} ? 1 : 0;
    }

    std::unique_ptr<MapApp> m_app;
    // The program owns them.
    const ReplayServer* m_server = nullptr;
    const OnlineClient* m_client = nullptr;
    // It goes before the program, which has its GPU.
    std::optional<render::OffscreenTarget> m_target;
    MapApp::FrameDrawing m_draw;
    std::vector<Act> m_acts = RoundOfActs();
    std::size_t m_nextAct = 0;
    Vec2 m_pointer{0.0F, 0.0F};
    // The time of the frames, and the ticks that the program runs with it.
    Seconds m_now{0.0};
    std::size_t m_nextTime = 0;
    nexum::time::TickClock m_ticks;
    int m_frames = 0;
    std::uint64_t m_opening = 0;
    Shown m_shown;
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
    const auto backend =
        nexum::test_support::CheckExpectedGpuBackend(program.App().Window().Device().Description().backend);
    REQUIRE_MESSAGE(backend.has_value(), (backend ? "" : backend.error().message));
    program.OpenTheMap();

    // The warm-up of the tools of the viewer (ViewerFrameAllocationTest.cpp, MeasureFrames): a round, in
    // which ImGui makes each window and list that the acts need, and, after the GPU has run everything, a
    // second one, in which the two command buffers that the measured frames take do every kind of frame.
    REQUIRE(program.Run(program.RoundFrames()) == 0);
    REQUIRE(program.App().Window().Device().WaitForIdle().has_value());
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
    const Shown shown = program.Counts();
    CHECK(program.Server().Status().state == ServerState::InWorld);
    const std::size_t ticks = program.Server().Ticks() - ticksBefore;
    CHECK(ticks == shown.withTicks);
    CHECK(ticks > 600);
    CHECK(program.Server().Messages() - messagesBefore + kFewestMessagesInAStep >=
          ticks * kFewestMessagesInAStep);
    CHECK(program.Server().Checkpoints() - checkpointsBefore >= 4);
    CHECK(program.Client().DroppedEvents() == 0);
    CHECK(program.Client().View().IgnoredEvents() == 0);
    // Each event that changes the world writes a line.
    CHECK(sink.Messages() - linesBefore > ticks);
    // The world changed under the panels: the wanderer came and went, and the character walked.
    CHECK(shown.withWanderer > 100);
    CHECK(shown.withWanderer < kMeasuredFrames - 100);
    CHECK(shown.heroAtStart > 100);
    CHECK(shown.heroAtEnd > 100);

    // Every frame drew the five panels and reached the target, with the image of the map; the Inspector had a
    // cell in some frames, and the other player in others.
    for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
        const std::string_view window = kPanelWindows[panel];
        CAPTURE(window);
        CHECK(shown.panels[panel] == kMeasuredFrames);
        CHECK(program.App().Tools().Shell().IsPanelOpen(window.substr(3)));
    }
    CHECK(shown.drawn == kMeasuredFrames);
    CHECK(shown.withCell > 100);
    CHECK(shown.withPlayer > 100);
    CHECK(shown.withCell + shown.withPlayer == kMeasuredFrames);

    // What the last of them left in the target: the marks of the objects and the colors of the map.
    const nexum::core::Image picture = Require(program.Target().ReadImage());
    for (const nexum::core::Rgba8 color : {mu::maptool::kHeroMarkColor, mu::maptool::kOtherPlayerMarkColor,
                                           mu::maptool::kNpcOrMonsterMarkColor, mu::maptool::kGroundColor,
                                           mu::maptool::kAttributeLayers.front().color}) {
        CAPTURE(int{color.r});
        CAPTURE(int{color.g});
        CAPTURE(int{color.b});
        CHECK(PixelsOf(picture, color) > 50);
    }
    // And the text of the panels, each with what it is for.
    const std::string text =
        viewer_shell::TextShownBy(program.App().Tools().Shell(), program.App().Window().Size());
    for (const std::string_view part : {"60 mapas", "World1, grade 1", "chão", "só o cliente anda",
                                        "Sessão: no mundo", "test0Dk (14", "test1Dk", "objetos em volta"}) {
        CAPTURE(part);
        CHECK(viewer_shell::Shows(text, part));
    }
}
