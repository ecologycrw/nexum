#pragma once

// A viewer of the tests with the shell of the authoring tools, for the tests of the panels and the inspectors
// of the viewer (ModelListTest.cpp, CA-11 of slice 5, and ViewerPanelsTest.cpp and ViewerInspectorsTest.cpp,
// CA-12), only in the development build: the viewer with a cache in memory (ViewerSetup.hpp), its list of
// models, and a shell whose frames run a frame of the viewer and then the tools. Each test adds its kinds,
// inspectors and panels to the shell. The tests read what the
// panels show through the log of ImGui to the clipboard, which the test keeps instead of the clipboard of the
// system, as the tests of the Inspector do (Engine/Authoring/Tests/InspectorTest.cpp), and click the panels
// with the events that the platform would send, given to the shell. It came from the third copy of the text
// shown (docs/CONVENTIONS.md, "Regra de três"). The tests use ImGui only through the single header of the
// shell (ADR 0049).

#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Viewer/ModelList.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"
#include "ViewerTestCache.hpp"

namespace viewer_shell {

using Setup = viewer_setup::Setup<nexum::test_support::MemoryLogSink>;

inline constexpr nexum::time::Seconds kShellFrame{1.0 / 60.0};
// The background of the shell takes the place under the menu from the second frame on.
inline constexpr int kSettledFrames = 3;

[[nodiscard]] inline bool Shows(std::string_view shown, std::string_view text) {
    return shown.find(text) != std::string_view::npos;
}

[[nodiscard]] inline nexum::platform::Event PointerAt(nexum::core::Vec2 place) {
    nexum::platform::Event event;
    event.kind = nexum::platform::EventKind::PointerMoved;
    event.pointer = place;
    return event;
}

[[nodiscard]] inline nexum::platform::Event
ButtonAt(nexum::platform::EventKind kind, nexum::core::Vec2 place,
         nexum::platform::MouseButton button = nexum::platform::MouseButton::Left) {
    nexum::platform::Event event;
    event.kind = kind;
    event.button = button;
    event.pointer = place;
    return event;
}

// The text that ImGui shows in one frame of the tools of `shell`, through its log to the clipboard. The test
// keeps the text in the place of the clipboard of the system, and gives the clipboard back at the end of the
// frame.
[[nodiscard]] inline std::string TextShownBy(nexum::authoring::ToolShell& shell,
                                             nexum::platform::PixelSize target) {
    std::string shown;
    shell.BeginFrame(target, kShellFrame);
    ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
    const auto systemClipboard = platform.Platform_SetClipboardTextFn;
    void* const systemClipboardData = platform.Platform_ClipboardUserData;
    platform.Platform_ClipboardUserData = &shown;
    platform.Platform_SetClipboardTextFn = [](ImGuiContext* /*context*/, const char* text) {
        *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = text;
    };
    ImGui::LogToClipboard();
    shell.DrawTools();
    ImGui::LogFinish();
    platform.Platform_SetClipboardTextFn = systemClipboard;
    platform.Platform_ClipboardUserData = systemClipboardData;
    shell.EndFrame();
    return shown;
}

// A viewer without a model, with a cache in memory that has `files`, the list of its models, and a shell
// whose target has `target` pixels.
struct ViewerShell {
    std::unique_ptr<Setup> setup;
    std::unique_ptr<mu::viewer::ModelList> list;
    nexum::authoring::ToolShell shell;
    nexum::platform::PixelSize target;

    ViewerShell(std::vector<viewer_test_cache::CacheFile> files, nexum::platform::PixelSize shellTarget)
        : setup(viewer_setup::MakeSetupOf<nexum::test_support::MemoryLogSink>(
              std::move(files), std::chrono::milliseconds{0}, {})),
          list(std::make_unique<mu::viewer::ModelList>(*setup->workers, &setup->vfs, setup->log)),
          shell(setup->log), target(shellTarget) {}

    ViewerShell(const ViewerShell&) = delete;
    ViewerShell& operator=(const ViewerShell&) = delete;
    ViewerShell(ViewerShell&&) = delete;
    ViewerShell& operator=(ViewerShell&&) = delete;
    // The shell and its panels go before the list and the viewer that the panels point to.
    ~ViewerShell() = default;

    // A frame of the viewer without ticks, which completes the jobs that ended, and then a frame of the shell
    // with its tools.
    void Frame() {
        viewer_setup::RunFrame(*setup, viewer_setup::kNoTime);
        shell.BeginFrame(target, kShellFrame);
        shell.DrawTools();
        shell.EndFrame();
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            Frame();
        }
    }

    // Frames until the list is there, and the shell settled.
    void WaitForTheList() {
        const nexum::time::MonotonicClock clock;
        while (list->State() == mu::viewer::ModelListState::Reading &&
               clock.Elapsed() < viewer_setup::kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(list->State() != mu::viewer::ModelListState::Reading);
        Frames(kSettledFrames);
    }

    // Frames until no model loads or waits.
    void WaitForTheLoading() {
        const nexum::time::MonotonicClock clock;
        while (setup->viewer->Loading() && clock.Elapsed() < viewer_setup::kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_FALSE(setup->viewer->Loading());
    }

    // The text that ImGui shows in one frame of the viewer and of the tools.
    [[nodiscard]] std::string ShownText() {
        viewer_setup::RunFrame(*setup, viewer_setup::kNoTime);
        return TextShownBy(shell, target);
    }

    // A click of the left button at `place`, in pixels of the target, as the platform would send it, given to
    // the shell, and who used the button that went down. ImGui takes a move of the pointer and each change of
    // a button at the start of a frame of its own, and a button takes its click when the button goes up.
    [[nodiscard]] nexum::authoring::EventUse Click(nexum::core::Vec2 place) {
        static_cast<void>(shell.OnEvent(PointerAt(place)));
        Frame();
        const nexum::authoring::EventUse pressed =
            shell.OnEvent(ButtonAt(nexum::platform::EventKind::MouseButtonPressed, place));
        Frame();
        static_cast<void>(shell.OnEvent(ButtonAt(nexum::platform::EventKind::MouseButtonReleased, place)));
        Frame();
        return pressed;
    }

    [[nodiscard]] std::size_t LinesOfLog(std::string_view text) const {
        std::size_t count = 0;
        for (const auto& entry : setup->sink.Entries()) {
            if (entry.message == text) {
                ++count;
            }
        }
        return count;
    }
};

} // namespace viewer_shell
