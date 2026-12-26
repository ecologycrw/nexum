#pragma once

#include <cstdint>
#include <memory>
#include <optional>

#include "ClientSession.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Foundation/FoundationScreen.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/SdlLogRoute.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::app {

// What the client needs to show the foundation screen, in the order it starts: the GPU before the window, so
// the window does not wait on the screen for the driver (P-0010). It stops in the reverse order: the screen
// and the window target before the textures and the window, the device before the video system, and the route
// of the SDL messages last.
struct FoundationParts {
    std::unique_ptr<nexum::platform::SdlLogRoute> sdlLog;
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;
    nexum::platform::Window window;
    nexum::render::TextureStore textures;
    nexum::render::WindowTarget target;
    foundation::FoundationScreen screen;
};

// The client as the platform runs it: the foundation screen in a window (specs/0000-fundacao/spec.md), and
// the session inside its frames when the command line goes to the world.
class FoundationApp final : public nexum::platform::Application {
public:
    // Starts the GPU, opens the window hidden, connects it to the GPU and sends the textures, and writes to
    // the log the video driver, the GPU backend and the graphics card. The first frame shows the window. The
    // session, when there is one, starts with the client. `log` must outlive the client.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<FoundationApp>>
    Create(const ClientOptions& options, ClientSession session, nexum::debug::Logger& log);

    FoundationApp(FoundationParts parts, ClientSession session, nexum::debug::Logger& log,
                  std::optional<std::uint32_t> frameLimit);
    FoundationApp(const FoundationApp&) = delete;
    FoundationApp& operator=(const FoundationApp&) = delete;
    FoundationApp(FoundationApp&&) = delete;
    FoundationApp& operator=(FoundationApp&&) = delete;
    // After the last frame, however the client ended, the log gets the summary of the times of all the frames
    // (FoundationScreen::WriteRunSummary).
    ~FoundationApp() override;

    // A frame at the time of the clock of the program.
    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

    // The whole frame of Iterate, with its time given: at `now`, `frameTime` after the one before, as in the
    // map tool (MapApp.hpp). The test of the end of a session runs the frames with it, and closes the window
    // between the events of the server and the tick that takes them.
    [[nodiscard]] nexum::platform::AppStatus Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime);

private:
    // Ends the client with this status, and the session with it, whose summary goes to the log
    // (ClientSession::End).
    [[nodiscard]] nexum::platform::AppStatus End(nexum::platform::AppStatus status);
    // Waits until the next tick is due, after a frame the window did not show; `frameStart` is the monotonic
    // time at the start of the frame.
    void WaitForNextTick(nexum::time::Seconds frameStart);

    nexum::debug::Logger* m_log;
    // Before the parts, so the screen, which points to the client of the session, goes first.
    ClientSession m_session;
    FoundationParts m_parts;
    // The size in pixels of the drawing area of the window, from the WindowResized events.
    nexum::platform::PixelSize m_windowSize;
    std::optional<std::uint32_t> m_frameLimit;
    std::uint32_t m_frames = 0;
    // Whether the first frame showed the window, which opened hidden.
    bool m_windowShown = false;
    // Started last, so the first frame does not count the time the client took to start.
    nexum::time::MonotonicClock m_clock;
};

} // namespace mu::app
