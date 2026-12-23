// INV-13: what the window of the authoring tools (App/Private/ToolWindow.hpp) does at every frame around the
// drawing asks for no memory: it follows the tools, shows the frame, counts it and takes the events. The
// drawing itself is measured without a window (ViewerFrameAllocationTest.cpp), so here the frame draws
// nothing, and no frame waits for the screen.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>

#include "AllocationCounter.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "ToolWindow.hpp"

namespace {

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using mu::app::ToolWindow;
using mu::app::WindowAnswer;
using nexum::platform::Event;
using nexum::platform::EventKind;
using nexum::render::FrameOutcome;

constexpr std::uint32_t kWindowFrames = 1000;

// The frames of a program that uses the window, whose drawing points to the program, as that of ViewerApp.
class WindowFrames {
public:
    WindowFrames(ToolWindow& window, const nexum::authoring::ToolShell& shell)
        : m_window(&window), m_shell(&shell) {}

    // Runs `count` frames and returns how many failed.
    [[nodiscard]] std::uint32_t Run(std::uint32_t count) {
        Event resized;
        resized.kind = EventKind::WindowResized;
        resized.window = m_window->PlatformWindow().Id();
        std::uint32_t failed = 0;
        for (std::uint32_t frame = 0; frame < count; ++frame) {
            resized.size = nexum::platform::PixelSize{.width = 320 + (frame % 2), .height = 240};
            const bool taken = m_window->OnEvent(resized) == WindowAnswer::Continue;
            m_window->FollowTools({}, *m_shell);
            const nexum::core::Result<bool> seen = m_window->ShowFrame([this] { return Draw(); });
            if (!taken || !seen.has_value() || !*seen || m_window->CountFrame()) {
                ++failed;
            }
        }
        return failed;
    }

    [[nodiscard]] std::uint32_t Drawn() const noexcept { return m_drawn; }

private:
    [[nodiscard]] nexum::core::Result<FrameOutcome> Draw() {
        ++m_drawn;
        return FrameOutcome::Shown;
    }

    ToolWindow* m_window;
    const nexum::authoring::ToolShell* m_shell;
    std::uint32_t m_drawn = 0;
};

} // namespace

TEST_CASE("after its first frame, the window of the tools asks for no memory in 1000 frames") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    auto window = ToolWindow::Open(mu::app::ClientOptions{},
                                   mu::app::ToolWindowOptions{.width = 320,
                                                              .height = 240,
                                                              .meshCapacity = 1,
                                                              .textureCapacity = 1,
                                                              .category = {"tool of the test"}},
                                   log);
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    const nexum::authoring::ToolShell shell(log);
    WindowFrames loop(*window, shell);
    REQUIRE(loop.Run(1) == 0);

    const std::size_t linesBefore = sink.Entries().size();
    const std::uint32_t drawnBefore = loop.Drawn();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kWindowFrames);
        tally = counter.Tally();
    }

    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kWindowFrames, " frames\n", origins);
    // Every frame was drawn, and none wrote to the log.
    CHECK(loop.Drawn() - drawnBefore == kWindowFrames);
    CHECK(sink.Entries().size() == linesBefore);
}
