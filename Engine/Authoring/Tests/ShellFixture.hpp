#pragma once

// What the tests of the shell share: the target and the time of each frame, what a window saw of itself, a
// neutral panel that keeps it, and a shell with its log in memory, whose frames draw the tools and nothing
// else. It came from the third copy in the tests (docs/CONVENTIONS.md, "Regra de três"). The tests use ImGui
// only through the single header of the module (ADR 0049).

#include <doctest/doctest.h>

#include <cmath>
#include <memory>
#include <string_view>
#include <utility>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace nexum::authoring_tests {

inline constexpr platform::PixelSize kTarget{.width = 640, .height = 480};
inline constexpr float kTargetWidth = 640.0F;
inline constexpr float kTargetHeight = 480.0F;
inline constexpr time::Seconds kFrameTime{1.0 / 60.0};

// What a window of the tests saw of itself the last time its content was drawn.
struct WindowSight {
    int draws = 0;
    // The frame of the shell in which it was drawn last, counted from 1.
    int lastFrame = 0;
    ImVec2 corner{0.0F, 0.0F};
    ImVec2 size{0.0F, 0.0F};
    bool docked = false;
};

// Keeps in `sight` what ImGui says of the window whose content is being drawn, in the frame `frame`.
inline void SeeWindow(WindowSight& sight, int frame) {
    ++sight.draws;
    sight.lastFrame = frame;
    sight.corner = ImGui::GetWindowPos();
    sight.size = ImGui::GetWindowSize();
    sight.docked = ImGui::IsWindowDocked();
}

// A neutral panel: it writes a line and keeps what it saw of its window.
class SightPanel final : public authoring::Panel {
public:
    SightPanel(WindowSight& sight, const int& frame) : m_sight(&sight), m_frame(&frame) {}

    void Draw() override {
        ImGui::TextUnformatted("A panel of the tests");
        SeeWindow(*m_sight, *m_frame);
    }

private:
    WindowSight* m_sight;
    const int* m_frame;
};

// A shell with the arrangement that its tool chooses, which the shell takes.
[[nodiscard]] inline authoring::ToolShell MadeShell(debug::Logger& log,
                                                    const authoring::ToolArrangement& arrangement) {
    core::Result<authoring::ToolShell> made = authoring::ToolShell::Create(log, arrangement);
    REQUIRE_MESSAGE(made.has_value(), (made ? "" : made.error().message));
    return std::move(*made);
}

// A shell with its log in memory, and the number of its frames. Its tool chooses nothing of the arrangement,
// or what the test gives.
struct ShellFixture {
    ShellFixture() = default;
    explicit ShellFixture(const authoring::ToolArrangement& arrangement)
        : shell(MadeShell(log, arrangement)) {}

    test_support::MemoryLogSink sink;
    debug::Logger log{sink};
    authoring::ToolShell shell{log};
    // The number of the frame of the shell, counted from 1.
    int frame = 0;

    [[nodiscard]] core::Result<void> TryAdd(const authoring::PanelEntry& entry, WindowSight& sight) {
        return shell.AddPanel(entry, std::make_unique<SightPanel>(sight, frame));
    }

    void Add(std::string_view name, authoring::PanelSide side, WindowSight& sight) {
        const core::Result<void> added =
            TryAdd(authoring::PanelEntry{.name = name, .title = name, .side = side}, sight);
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }

    // One frame of the shell with its tools and nothing else.
    void Frame() {
        ++frame;
        shell.BeginFrame(kTarget, kFrameTime);
        shell.DrawTools();
        shell.EndFrame();
    }

    void Frames(int count) {
        for (int each = 0; each < count; ++each) {
            Frame();
        }
    }

    // Whether the window was drawn in the last frame.
    [[nodiscard]] bool DrewLast(const WindowSight& sight) const {
        return sight.draws > 0 && sight.lastFrame == frame;
    }

    // The last entry of the log, after the mark of the shell.
    [[nodiscard]] const test_support::MemoryLogSink::Entry& LastEntry() const {
        REQUIRE(sink.Entries().size() > 1);
        return sink.Entries().back();
    }
};

// Within a pixel, as ImGui rounds the sizes of the places where windows dock.
[[nodiscard]] inline bool Near(float actual, float expected) {
    return std::abs(actual - expected) <= 1.0F;
}

} // namespace nexum::authoring_tests
