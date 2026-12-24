#include "MapApp.hpp"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <utility>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/CountText.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Time/TickClock.hpp"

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

core::Result<std::unique_ptr<platform::Application>> MapApp::Create(const ClientOptions& options,
                                                                    std::unique_ptr<nexum::assets::Vfs> cache,
                                                                    nexum::debug::Logger& log) {
    auto window = ToolWindow::Open(options,
                                   ToolWindowOptions{.width = kWindowWidth,
                                                     .height = kWindowHeight,
                                                     .meshCapacity = kMeshCapacity,
                                                     .textureCapacity = kTextureCapacity,
                                                     .category = kMap},
                                   log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    auto app = std::make_unique<MapApp>(std::move(*window), std::move(cache), log);
    if (auto started = app->Start(options); !started) {
        return tl::unexpected(started.error());
    }
    return std::unique_ptr<platform::Application>(std::move(app));
}

MapApp::MapApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log)
    : m_log(&log), m_window(std::move(window)), m_vfs(std::move(vfs)), m_world(log) {}

MapApp::~MapApp() {
    if (m_tools) {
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
    m_tools = std::make_unique<maptool::MapTools>(
        *m_workers, m_vfs.get(), maptool::SessionInView{.server = nullptr, .world = &m_world}, m_characters,
        m_window.Textures(), *m_log);
    m_window.ReadArrangement(options, m_tools->Shell());
    m_log->Info(kMap, "the map tool opened without a session");
    return m_window.PlatformWindow().SetTitle("Nexum: map tool");
}

// The order of the frame of docs/ARCHITECTURE.md. Without a session, there is no network, no wall clock and
// no tick to run between the tools and the drawing (the steps 2, 3 and 5).
AppStatus MapApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    const nexum::time::Seconds now = m_clock.Elapsed();
    // 1. Input: the events reached the tools before the frame, through OnEvent, and the panels may ask for
    // another map, which a worker reads.
    m_window.FollowTools(m_tools->Frame(m_window.Size(), frameTime), m_tools->Shell());
    // 4. Loads: the list and the map that the workers read, for the tools of the next frame.
    m_workers->Poll();
    // 6. Drawing: only reads.
    const core::Result<bool> seen = m_window.ShowFrame([this] { return Draw(); });
    if (!seen) {
        m_log->Error(kRender, seen.error().message);
        return AppStatus::Failure;
    }
    if (m_window.CountFrame()) {
        m_window.WriteFrameCount();
        return AppStatus::Success;
    }
    if (!*seen) {
        WaitForTheRestOfATick(now);
    }
    return AppStatus::Continue;
}

core::Result<render::FrameOutcome> MapApp::Draw() {
    auto shown = m_window.Draw(m_scene, m_tools->Overlay());
    const maptool::AskedMap* const map = m_tools->ShownMap();
    if (shown && *shown == render::FrameOutcome::Shown && map != nullptr && map->opening != m_openingInLog) {
        m_openingInLog = map->opening;
        m_log->Info(kMap, "the first frame of the map " +
                              assets::AttributeGridCacheName(map->numbers.folder, map->numbers.grid) +
                              " drew the tools with " +
                              Counted(m_window.LastFrameStats().overlay.draws, "command", "commands"));
    }
    return shown;
}

// A frame that is not shown waits for nothing, and the loop would spin, as in the viewer. Without a session
// there is no tick to be due, so the frames go on at the pace of the ticks.
void MapApp::WaitForTheRestOfATick(nexum::time::Seconds frameStart) {
    const nexum::time::Seconds spent = m_clock.Elapsed() - frameStart;
    platform::WaitFor(
        std::chrono::duration_cast<std::chrono::nanoseconds>(nexum::time::kTickDuration - spent));
}

AppStatus MapApp::OnEvent(const platform::Event& event) {
    const WindowAnswer answer = m_window.OnEvent(event);
    if (answer == WindowAnswer::Input && m_tools->OnEvent(event) == maptool::MapToolAnswer::Close) {
        m_log->Info(kClient, "the map tool was closed with Esc");
        return AppStatus::Success;
    }
    return answer == WindowAnswer::Close ? AppStatus::Success : AppStatus::Continue;
}

} // namespace mu::app
