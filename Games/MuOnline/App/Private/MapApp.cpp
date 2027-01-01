#include "MapApp.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <utility>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/CountText.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "TickWait.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using platform::AppStatus;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};
constexpr nexum::debug::LogCategory kRender{"render"};
constexpr nexum::debug::LogCategory kMap = kMapTool.category;

// The tool draws no mesh, and a store has at least one place.
constexpr std::uint32_t kMeshCapacity = 1;
// The image of the map, whose texture goes back to the store before the next one comes, and the room of the
// textures of ImGui, the same as in the viewer.
constexpr std::uint32_t kTextureCapacity = 1 + viewer::ViewerTools::kGuiTextureRoom;

} // namespace

core::Result<std::unique_ptr<MapApp>> MapApp::Create(const ClientOptions& options,
                                                     std::unique_ptr<nexum::assets::Vfs> cache,
                                                     ClientSession session, nexum::debug::Logger& log) {
    auto window = ToolWindow::Open(options,
                                   ToolWindowOptions{.width = kWindowWidth,
                                                     .height = kWindowHeight,
                                                     .meshCapacity = kMeshCapacity,
                                                     .textureCapacity = kTextureCapacity,
                                                     .groundRoom = ground::kGroundRoom,
                                                     .category = kMap},
                                   log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    const bool endsWithSession = options.frameLimit.has_value() || options.worldSeconds.has_value();
    auto app = std::make_unique<MapApp>(std::move(*window), std::move(cache), std::move(session),
                                        endsWithSession, log);
    if (auto started = app->Start(options); !started) {
        return tl::unexpected(started.error());
    }
    return app;
}

MapApp::MapApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, ClientSession session,
               bool endsWithSession, nexum::debug::Logger& log)
    : m_log(&log), m_window(std::move(window)), m_vfs(std::move(vfs)), m_emptyWorld(log),
      m_session(std::move(session)), m_endsWithSession(endsWithSession),
      m_reports(log, nexum::time::Seconds{0.0}) {}

MapApp::~MapApp() {
    if (m_tools) {
        m_reports.WriteRunSummary();
        m_window.WriteProcessorTimes();
        m_window.KeepArrangement(m_tools->Shell());
    }
}

core::Result<void> MapApp::Start(const ClientOptions& options) {
    // Before the workers, which read the VFS, and before the first frame (INV-06). Without the data, the
    // monsters show the numbers of their types, and the Inspector says why.
    m_characters = ReadDataOfCharacters(*m_vfs, kMapTool, *m_log);
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    m_workers = std::move(*workers);
    online::OnlineClient* const client = m_session.Client();
    m_tools = std::make_unique<maptool::MapTools>(
        *m_workers, m_vfs.get(),
        maptool::SessionInView{.server = m_session.Server(),
                               .world = client != nullptr ? &client->View() : &m_emptyWorld,
                               .client = client},
        m_characters,
        maptool::ToolsOnGpu{
            .textures = &m_window.Textures(), .grounds = m_window.Grounds(), .start = options.at},
        *m_log);
    m_window.ReadArrangement(options, m_tools->Shell());
    m_log->Info(kMap, client != nullptr ? "the map tool opened with a session"
                                        : "the map tool opened without a session");
    if (client != nullptr && !options.walkPoints.empty()) {
        m_round.emplace(*client, options.walkPoints, *m_log);
        m_log->Info(kMap, "the character goes around " +
                              Counted(options.walkPoints.size(), "point", "points") +
                              ", as --walk asked, from when its map is open");
    }
    if (auto titled = m_window.PlatformWindow().SetTitle("Nexum: map tool"); !titled) {
        return titled;
    }
    m_session.Start(m_clock.Elapsed());
    return {};
}

AppStatus MapApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    return Frame(m_clock.Elapsed(), frameTime);
}

AppStatus MapApp::Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime) {
    return Frame(now, frameTime, [this](const render::SceneList& scene, const render::OverlayList& tools) {
        return m_window.Draw(scene, tools);
    });
}

// The order of the frame of docs/ARCHITECTURE.md.
AppStatus MapApp::Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime, const FrameDrawing& draw) {
    m_window.StartFrame();
    // 1. Input: the events reached the tools before the frame, through OnEvent, and the panels may ask for
    // another map, which a worker reads. They show the world and the walks as the ticks of the frame before
    // left them, so the part of a tick is still the one of that frame.
    m_window.FollowTools(m_tools->Frame(m_window.Size(), frameTime, m_ticks.Alpha()), m_tools->Shell());
    // 2. Network and 3. wall clocks, of the session and of the reports.
    RunNetwork(now);
    m_reports.WriteWhenDue(now);
    // 4. Loads: the list and the map that the workers read, for the tools of the next frame, a little of the
    // ground to the GPU, and the map of the character, for the ticks of this one.
    m_workers->Poll();
    m_tools->SendGround();
    GiveMapOfHero();
    // 5. Fixed ticks, with the events of the session.
    RunTicks(now, frameTime);
    // 6. Drawing: only reads. ShowFrame gets a reference to it, which a std::function keeps in itself: what
    // the drawing takes along is more than that of the C++ libraries of Linux and of macOS has room for, and
    // it would ask for memory at every frame (INV-13).
    const auto drawFrame = [this, now, &draw] { return Draw(now, draw); };
    const core::Result<bool> seen = m_window.ShowFrame(std::cref(drawFrame));
    if (!seen) {
        m_log->Error(kRender, seen.error().message);
        return End(AppStatus::Failure);
    }
    const bool last = m_window.CountFrame();
    if (const AppStatus session = CheckSession(now); session != AppStatus::Continue) {
        return session;
    }
    if (last) {
        m_window.WriteFrameCount();
        return End(AppStatus::Success);
    }
    if (!*seen) {
        WaitForNextTick(m_ticks, m_clock, now);
    }
    return AppStatus::Continue;
}

void MapApp::RunNetwork(nexum::time::Seconds now) {
    if (m_session.IsRunning()) {
        m_session.Client()->TakeEvents(now);
        m_session.Client()->AdvanceClock(now);
    }
}

void MapApp::GiveMapOfHero() {
    online::OnlineClient* const client = m_session.Client();
    const nexum::gridrpg::AttributeGrid* const cells = m_tools->GridOfHero();
    if (client != nullptr && cells != nullptr && client->NeedsMapOfHero()) {
        client->SetMapOfHero(*cells);
    }
}

void MapApp::RunTicks(nexum::time::Seconds now, nexum::time::Seconds frameTime) {
    m_reports.RunTicks(frameTime, m_ticks.AdvanceFrame(frameTime), [this, now] {
        if (m_round) {
            m_round->Follow();
        }
        if (online::OnlineClient* const client = m_session.Client()) {
            client->Tick(now);
        }
        m_tools->Tick();
    });
}

core::Result<render::FrameOutcome> MapApp::Draw(nexum::time::Seconds now, const FrameDrawing& draw) {
    // The water has the clock of the program, which started before any map was open.
    m_tools->FillScene(m_scene, now);
    auto shown = draw(m_scene, m_tools->Overlay());
    if (shown && *shown == render::FrameOutcome::Shown) {
        WriteFirstFrames();
    }
    return shown;
}

void MapApp::WriteFirstFrames() {
    const maptool::AskedMap* const map = m_tools->ShownMap();
    if (map != nullptr && map->opening != m_openingInLog) {
        m_openingInLog = map->opening;
        m_log->Info(kMap, "the first frame of the map " +
                              assets::AttributeGridCacheName(map->numbers.folder, map->numbers.grid) +
                              " drew the tools with " +
                              Counted(m_window.LastFrameStats().overlay.draws, "command", "commands"));
    }
    const maptool::AskedMap& asked = m_tools->Opening().Asked();
    if (m_tools->ShowsGround() && asked.opening != m_groundInLog) {
        m_groundInLog = asked.opening;
        const render::PassStats ground = m_window.LastFrameStats().ground;
        m_log->Info(kMap, "the first frame of the ground of world" + std::to_string(asked.numbers.folder) +
                              " drew " + Counted(ground.draws, "part", "parts") + " with " +
                              std::to_string(ground.triangles) + " triangles");
    }
}

AppStatus MapApp::CheckSession(nexum::time::Seconds now) {
    const AppStatus answer = m_session.Check(now);
    if (answer == AppStatus::Continue) {
        return answer;
    }
    // The session ends here, and not when the window closes, so its recording and its summary do not count
    // the time that the window stays open after it.
    const AppStatus ended = End(answer);
    if (m_endsWithSession) {
        return ended;
    }
    m_log->Info(kMap, "the session is over, and the map tool stays open until somebody closes it");
    return AppStatus::Continue;
}

AppStatus MapApp::End(AppStatus status) {
    return m_session.End(status, m_clock.Elapsed());
}

AppStatus MapApp::OnEvent(const platform::Event& event) {
    const WindowAnswer answer = m_window.OnEvent(event);
    if (answer == WindowAnswer::Input && m_tools->OnEvent(event) == maptool::MapToolAnswer::Close) {
        m_log->Info(kClient, "the map tool was closed with Esc");
        return End(AppStatus::Success);
    }
    return answer == WindowAnswer::Close ? End(AppStatus::Success) : AppStatus::Continue;
}

} // namespace mu::app
