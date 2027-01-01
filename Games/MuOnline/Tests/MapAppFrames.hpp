#pragma once

// MuClient with the map tool, for the tests of the memory of its frames (INV-13;
// MapAppFrameAllocationTest.cpp and MapWalkFrameAllocationTest.cpp, with the map seen from above, and
// GroundFrameAllocationTest.cpp, with the ground in 3D), only in the development build: the program is the
// real one (App/Private/MapApp.hpp), in its window, with its workers and its session, over a
// cache in memory. Two things of a frame are given by the test (MapApp::Frame): its times, so nothing depends
// on how fast the computer is, and its drawing, which goes to a target without a window of the same GPU, as
// in the other tests of the frames (docs/modules/mu-maptool.md, "Testes").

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

#include "ClientSession.hpp"
#include "MapApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/FrameStats.hpp"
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
#include "ViewerSetup.hpp"

namespace map_app_frames {

using nexum::core::Vec2;
using nexum::time::Seconds;

// The tab that is in front in the middle of the tools: the ground in 3D, on which they open, or the map seen
// from above, beside it.
enum class Tab : std::uint8_t { Ground, Map };

// The five panels that are seen, by the end of the names of their windows: the shell names the window of a
// panel with its text and, after ###, its fixed name (ToolShell.hpp).
inline constexpr std::size_t kPanelCount = 5;
[[nodiscard]] constexpr std::array<std::string_view, kPanelCount> PanelWindows(Tab tab) {
    return {"###Inspector", tab == Tab::Ground ? "###Ground" : "###Map", "###Maps", "###Layers", "###Around"};
}

// What the frames showed, in plain numbers, so that counting asks for no memory.
struct Shown {
    // The frames in which ImGui drew the window of each panel, in the order of PanelWindows.
    std::array<int, kPanelCount> panels{};
    // The frames whose drawing reached the target, with the map or its ground and the tools.
    int drawn = 0;
    // The frames that ran at least one tick.
    std::size_t withTicks = 0;
};

class ProgramInMemory {
public:
    // Opens the program with the session of `parts`, or without one, over a cache with `files`, and with this
    // tab in front. The arrangement of its windows goes to a folder of the test, with this name.
    ProgramInMemory(std::string_view name, mu::app::ClientOptions options,
                    std::vector<map_test_cache::CacheFile> files, mu::app::OnlineParts parts,
                    nexum::debug::Logger& log, Tab tab = Tab::Map)
        : m_client(parts.client.get()), m_tab(tab) {
        // CTest may run the two runs of the program of the tests on Windows at the same time.
        const bool named =
            nexum::platform::EnvironmentPath(nexum::test_support::kExpectedGpuBackendVariable).has_value();
        const std::string folder = std::string(name) + (named ? "_named_backend" : "_any_backend");
        options.userFolder = nexum::test_support::FreshFolder("map_app_frames", folder).string();
        auto cache = std::make_unique<nexum::assets::Vfs>();
        const auto mounted = cache->Mount(
            std::make_unique<viewer_setup::MemorySource>(std::move(files), std::chrono::milliseconds{0}), 1);
        REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
        m_app = map_shell::Require(mu::app::MapApp::Create(
            options, std::move(cache), mu::app::ClientSession(std::move(parts), nullptr, log), log));
        // The tool opens on the ground.
        if (m_tab == Tab::Map) {
            m_app->Tools().Shell().BringToFront("Map");
        }
        const auto backend =
            nexum::test_support::CheckExpectedGpuBackend(m_app->Window().Device().Description().backend);
        REQUIRE_MESSAGE(backend.has_value(), (backend ? "" : backend.error().message));
        const nexum::platform::PixelSize size = Size();
        m_target.emplace(map_shell::Require(nexum::render::OffscreenTarget::Create(
            m_app->Window().Device(),
            nexum::render::TargetSize{.width = size.width, .height = size.height})));
        m_draw = [this](const nexum::render::SceneList& scene, const nexum::render::OverlayList& tools) {
            return DrawWithoutTheWindow(scene, tools);
        };
    }
    // The drawing of the frames points to it.
    ProgramInMemory(const ProgramInMemory&) = delete;
    ProgramInMemory& operator=(const ProgramInMemory&) = delete;
    ProgramInMemory(ProgramInMemory&&) = delete;
    ProgramInMemory& operator=(ProgramInMemory&&) = delete;
    ~ProgramInMemory() = default;

    [[nodiscard]] mu::maptool::MapTools& Tools() noexcept { return m_app->Tools(); }
    [[nodiscard]] const mu::maptool::MapTools& Tools() const noexcept { return m_app->Tools(); }
    // Only with a session.
    [[nodiscard]] const mu::online::OnlineClient& Client() const noexcept { return *m_client; }
    [[nodiscard]] Tab FrontTab() const noexcept { return m_tab; }
    [[nodiscard]] nexum::render::OffscreenTarget& Target() noexcept { return *m_target; }
    [[nodiscard]] nexum::platform::PixelSize Size() const { return m_app->Window().Size(); }
    // What the last frame drew under the tools; null before the first one that went to the target.
    [[nodiscard]] const nexum::render::SceneList* Scene() const noexcept { return m_scene; }
    // How far the next frame is from the last tick to the next one: the tools place everybody with it.
    [[nodiscard]] float Alpha() const noexcept { return m_ticks.Alpha(); }
    [[nodiscard]] const Shown& Counts() const noexcept { return m_shown; }
    void ForgetCounts() noexcept { m_shown = {}; }

    // The first frames, drawn into the window: the ticks that bring the character, and then frames without
    // time, so no tick, until the workers read the list and the map, the ground is whole on the GPU and the
    // window shows them. The session is then always at the same place, however long the workers and the
    // window took.
    void OpenTheMap() {
        for (int frame = 0; frame < 5; ++frame) {
            FrameInWindow(Seconds{nexum::time::kTickDuration});
        }
        REQUIRE((m_client == nullptr || m_client->View().HeroState().loaded));
        const nexum::time::MonotonicClock clock;
        while (!ShowsTheMap() && clock.Elapsed() < viewer_setup::kPatience) {
            FrameInWindow(Seconds{0.0});
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(ShowsTheMap());
        m_opening = Tools().ShownMap()->opening;
    }

    // Waits until the GPU ran everything.
    [[nodiscard]] bool WaitForIdle() { return m_app->Window().Device().WaitForIdle().has_value(); }

    // The next whole frame, at the times that the tests of the memory of the frames share, and whether it was
    // good: a plain answer, so that keeping it asks for no memory.
    [[nodiscard]] bool Frame() {
        const Seconds frameTime{measured_frames::kFrameTimes[m_nextTime]};
        m_nextTime = (m_nextTime + 1) % measured_frames::kFrameTimes.size();
        m_now += frameTime;
        m_shown.withTicks += m_ticks.AdvanceFrame(frameTime).count > 0 ? 1U : 0U;
        const bool good = m_app->Frame(m_now, frameTime, m_draw) == nexum::platform::AppStatus::Continue;
        CountThePanels();
        return good;
    }

    // The image of the last frame, with the water of the ground as it is this much later. It reads the GPU,
    // so it is for after the measured frames.
    [[nodiscard]] nexum::core::Image PictureWithTheWaterAfter(Seconds later) {
        nexum::render::SceneList scene;
        Tools().FillScene(scene, m_now + later);
        REQUIRE(DrawWithoutTheWindow(scene, Tools().Overlay()).has_value());
        return map_shell::Require(m_target->ReadImage());
    }

    // Gives the window an event of the person at this place, and says whether the program goes on.
    [[nodiscard]] bool Give(nexum::platform::EventKind kind, Vec2 place,
                            nexum::platform::MouseButton button = nexum::platform::MouseButton::Left,
                            float wheel = 0.0F) {
        nexum::platform::Event event;
        event.kind = kind;
        event.window = m_app->Window().PlatformWindow().Id();
        event.pointer = place;
        event.button = button;
        event.wheel = Vec2{0.0F, wheel};
        return m_app->OnEvent(event) == nexum::platform::AppStatus::Continue;
    }

private:
    void FrameInWindow(Seconds frameTime) {
        m_now += frameTime;
        static_cast<void>(m_ticks.AdvanceFrame(frameTime));
        REQUIRE(m_app->Frame(m_now, frameTime) == nexum::platform::AppStatus::Continue);
    }

    // Whether this frame drew the tools and, in the tab of the ground, a ground under them.
    [[nodiscard]] bool IsWhole(const nexum::render::FrameStats& stats) const noexcept {
        return stats.overlay.draws > 0 && (m_tab == Tab::Map || stats.ground.triangles > 0);
    }

    // Whether the window showed the last frame, with the tools and the map, and the list came.
    [[nodiscard]] bool ShowsTheMap() {
        return Tools().List().State() == mu::maptool::MapListState::Listed && Tools().ShownMap() != nullptr &&
               IsWhole(m_app->Window().LastFrameStats());
    }

    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome>
    DrawWithoutTheWindow(const nexum::render::SceneList& scene, const nexum::render::OverlayList& tools) {
        auto& window = m_app->Window();
        auto drawn = m_target->DrawScene(scene, window.Meshes(), window.Textures(), *window.Grounds(), tools);
        if (!drawn) {
            return tl::unexpected(drawn.error());
        }
        const mu::maptool::AskedMap* const map = Tools().ShownMap();
        const bool whole = IsWhole(m_target->LastFrameStats()) && map != nullptr;
        m_shown.drawn += whole && map->opening == m_opening ? 1 : 0;
        m_scene = &scene;
        return nexum::render::FrameOutcome::Shown;
    }

    // From the drawing that ImGui made in the last frame, where each window has its list
    // (ImDrawList::_OwnerName, its name).
    void CountThePanels() {
        const std::array<std::string_view, kPanelCount> windows = PanelWindows(m_tab);
        std::array<bool, kPanelCount> drawn{};
        if (const ImDrawData* const drawData = ImGui::GetDrawData(); drawData != nullptr) {
            for (const ImDrawList* const drawList : drawData->CmdLists) {
                const std::string_view owner = drawList->_OwnerName != nullptr ? drawList->_OwnerName : "";
                for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
                    const bool its = owner.ends_with(windows[panel]) && drawList->VtxBuffer.Size > 0;
                    drawn[panel] = drawn[panel] || its;
                }
            }
        }
        for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
            m_shown.panels[panel] += drawn[panel] ? 1 : 0;
        }
    }

    // The program owns it; null without a session.
    const mu::online::OnlineClient* m_client;
    Tab m_tab;
    std::unique_ptr<mu::app::MapApp> m_app;
    // It goes before the program, which has its GPU.
    std::optional<nexum::render::OffscreenTarget> m_target;
    mu::app::MapApp::FrameDrawing m_draw;
    // The time of the frames, and the ticks that the program runs with it.
    Seconds m_now{0.0};
    std::size_t m_nextTime = 0;
    nexum::time::TickClock m_ticks;
    std::uint64_t m_opening = 0;
    // The program owns it, and fills it at every frame.
    const nexum::render::SceneList* m_scene = nullptr;
    Shown m_shown;
};

// Each of the last `frames` frames, those since ForgetCounts, drew the five panels, which are still open, and
// reached the target with the map, or its ground.
inline void CheckEveryFrameDrewTheTool(ProgramInMemory& program, int frames) {
    const Shown shown = program.Counts();
    for (std::size_t panel = 0; panel < kPanelCount; ++panel) {
        const std::string_view window = PanelWindows(program.FrontTab())[panel];
        CAPTURE(window);
        CHECK(shown.panels[panel] == frames);
        CHECK(program.Tools().Shell().IsPanelOpen(window.substr(3)));
    }
    CHECK(shown.drawn == frames);
}

} // namespace map_app_frames
