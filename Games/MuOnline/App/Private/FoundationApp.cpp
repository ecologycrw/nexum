#include "FoundationApp.hpp"

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "ClientStart.hpp"
#include "Nexum/Debug/Profiler.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/TestCard.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using platform::AppStatus;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};
constexpr nexum::debug::LogCategory kPlatform{"platform"};
constexpr nexum::debug::LogCategory kRender{"render"};

constexpr auto kTextureCapacity = static_cast<std::uint32_t>(foundation::FoundationScreen::kTextureCount);

// The window opens with the size of the test card, in points.
[[nodiscard]] platform::WindowOptions CardWindow() {
    return platform::WindowOptions{
        .title = "MuClient", .width = render::kTestCardWidth, .height = render::kTestCardHeight};
}

} // namespace

core::Result<std::unique_ptr<FoundationApp>>
FoundationApp::Create(const ClientOptions& options, ClientSession session, nexum::debug::Logger& log) {
    auto sdlLog = std::make_unique<platform::SdlLogRoute>(log);
    auto video = StartVideo(log);
    if (!video) {
        return tl::unexpected(video.error());
    }
    auto device = CreateDevice(*video, options, log);
    if (!device) {
        return tl::unexpected(device.error());
    }
    auto window = OpenHiddenWindow(*video, CardWindow(), log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    auto textures = render::TextureStore::Create(*device, kTextureCapacity);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto target = render::WindowTarget::Claim(*device, *window);
    if (!target) {
        return tl::unexpected(target.error());
    }
    auto screen = foundation::FoundationScreen::Create(*textures, log, nexum::time::Seconds{0.0});
    if (!screen) {
        return tl::unexpected(screen.error());
    }
    FoundationParts parts{std::move(sdlLog),    std::move(*video),  std::move(*device), std::move(*window),
                          std::move(*textures), std::move(*target), std::move(*screen)};
    return std::make_unique<FoundationApp>(std::move(parts), std::move(session), log, options.frameLimit);
}

FoundationApp::FoundationApp(FoundationParts parts, ClientSession session, nexum::debug::Logger& log,
                             std::optional<std::uint32_t> frameLimit)
    : m_log(&log), m_session(std::move(session)), m_parts(std::move(parts)),
      m_windowSize(m_parts.window.SizeInPixels()), m_frameLimit(frameLimit) {
    m_parts.screen.Attach(m_session.Client());
    m_session.Start(m_clock.Elapsed());
}

FoundationApp::~FoundationApp() {
    m_parts.screen.WriteRunSummary();
}

AppStatus FoundationApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    return Frame(m_clock.Elapsed(), frameTime);
}

AppStatus FoundationApp::Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime) {
    const render::TargetSize target{.width = m_windowSize.width, .height = m_windowSize.height};
    if (auto framed = m_parts.screen.Frame(now, frameTime, target); !framed) {
        m_log->Error(kClient, "the frame failed: " + framed.error().message);
        return End(AppStatus::Failure);
    }
    bool seen = true;
    if (!m_windowShown) {
        // The window opened hidden, and its first frame shows it (ClientStart.hpp).
        m_windowShown = true;
        auto first = ShowWithFirstFrame(m_parts.window, *m_log, [this] {
            return m_parts.target.Present(m_parts.screen.Drawing(), m_parts.textures);
        });
        if (!first) {
            m_log->Error(kRender, "could not show the first frame: " + first.error().message);
            return End(AppStatus::Failure);
        }
    } else {
        // A window that is not on the screen gets no frame: with Vulkan, asking for its image cost more than
        // the whole frame (T15, on the owner's computer: 8% of one core while minimized, against 0.5% without
        // it).
        seen = m_parts.window.IsVisible();
        if (seen) {
            if (auto shown = m_parts.target.Present(m_parts.screen.Drawing(), m_parts.textures); !shown) {
                m_log->Error(kRender, "could not show the frame: " + shown.error().message);
                return End(AppStatus::Failure);
            }
        }
    }
    NEXUM_PROFILE_FRAME();
    ++m_frames;
    if (const AppStatus session = m_session.Check(now); session != AppStatus::Continue) {
        return End(session);
    }
    if (m_frameLimit && m_frames >= *m_frameLimit) {
        m_log->Info(kClient, "drew " + std::to_string(m_frames) + " frames, as --frames asked");
        return End(AppStatus::Success);
    }
    if (!seen) {
        WaitForNextTick(now);
    }
    return AppStatus::Continue;
}

// A shown frame waits for the screen. A frame that is not shown waits for nothing, and the loop would spin,
// as it did before slice 1: it waits instead until the next tick is due, never longer than one tick, so the
// ticks, the ping and the network keep their pace (specs/0001-rede-ate-o-mundo/plan.md, item 14).
void FoundationApp::WaitForNextTick(nexum::time::Seconds frameStart) {
    platform::WaitFor(m_parts.screen.Ticks().UntilNextTick(m_clock.Elapsed() - frameStart));
}

AppStatus FoundationApp::End(AppStatus status) {
    return m_session.End(status, m_clock.Elapsed());
}

AppStatus FoundationApp::OnEvent(const platform::Event& event) {
    const bool ours = event.window == m_parts.window.Id();
    switch (event.kind) {
    case platform::EventKind::QuitRequested:
        m_log->Info(kClient, "the system asked the client to end");
        return End(AppStatus::Success);
    case platform::EventKind::WindowCloseRequested:
        if (ours) {
            m_log->Info(kClient, "the window was closed");
            return End(AppStatus::Success);
        }
        return AppStatus::Continue;
    case platform::EventKind::WindowResized:
        if (ours) {
            m_windowSize = event.size;
        }
        return AppStatus::Continue;
    case platform::EventKind::WindowMinimized:
        m_log->Info(kPlatform, "the window was minimized");
        return AppStatus::Continue;
    case platform::EventKind::WindowRestored:
        m_log->Info(kPlatform, "the window was restored");
        return AppStatus::Continue;
    case platform::EventKind::KeyPressed:
    case platform::EventKind::KeyReleased:
    case platform::EventKind::MouseButtonPressed:
    case platform::EventKind::MouseButtonReleased:
    case platform::EventKind::PointerMoved:
    case platform::EventKind::WheelTurned:
    case platform::EventKind::TextTyped:
        // The foundation screen takes no input.
        return AppStatus::Continue;
    }
    return AppStatus::Continue;
}

} // namespace mu::app
