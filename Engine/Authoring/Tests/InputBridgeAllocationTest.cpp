// The input bridge of the shell of slice 5 runs at every frame and asks for no memory after the first ones
// (INV-13): ImGui keeps its queue of events and its lists at the largest size it needed, and the bridge
// itself asks for none. The panel is drawn by the test, through the single header of the module (ADR 0049).
#include <doctest/doctest.h>

#include <algorithm>
#include <cstdint>
#include <string_view>

#include "AllocationCounter.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using frame_allocations::DescribeCountedRequests;
using nexum::authoring::ToolShell;
using nexum::core::Vec2;
using nexum::debug::Logger;
using nexum::platform::Event;
using nexum::platform::EventKind;
using nexum::platform::Key;
using nexum::platform::MouseButton;
using nexum::platform::PixelSize;
using nexum::test_support::MemoryLogSink;
using nexum::time::Seconds;

namespace {

constexpr PixelSize kTarget{.width = 640, .height = 480};
constexpr Seconds kFrameTime{1.0 / 60.0};
constexpr int kMeasuredRounds = 25;

// "ação", in UTF-8.
constexpr std::string_view kTypedWord = "a\xC3\xA7\xC3\xA3o";

[[nodiscard]] Event PointerAt(Vec2 place) {
    Event event;
    event.kind = EventKind::PointerMoved;
    event.pointer = place;
    return event;
}

[[nodiscard]] Event ButtonEvent(EventKind kind, Vec2 place) {
    Event event;
    event.kind = kind;
    event.button = MouseButton::Left;
    event.pointer = place;
    return event;
}

[[nodiscard]] Event WheelAt(Vec2 place, Vec2 turn) {
    Event event;
    event.kind = EventKind::WheelTurned;
    event.pointer = place;
    event.wheel = turn;
    return event;
}

[[nodiscard]] Event KeyEvent(EventKind kind, Key key) {
    Event event;
    event.kind = kind;
    event.key = key;
    return event;
}

[[nodiscard]] Event TextEvent(std::string_view text) {
    Event event;
    event.kind = EventKind::TextTyped;
    std::ranges::copy(text, event.text.bytes.begin());
    event.text.size = static_cast<std::uint8_t>(text.size());
    return event;
}

// One frame of the shell with one panel, a window of ImGui from (100, 100) to (300, 300) of the target.
void PanelFrame(ToolShell& shell) {
    shell.BeginFrame(kTarget, kFrameTime);
    ImGui::SetNextWindowPos(ImVec2{100.0F, 100.0F}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2{200.0F, 200.0F}, ImGuiCond_Always);
    ImGui::Begin("Panel");
    ImGui::End();
    shell.EndFrame();
}

// A round of frames with every kind of input the bridge gives ImGui, one kind per frame, as ImGui takes at
// most one change of each button or key per frame: the pointer over the panel and over the scene, a drag on
// each, the wheel, a key with Ctrl and the typed text.
void InputRound(ToolShell& shell) {
    const Vec2 overPanel{200.0F, 200.0F};
    const Vec2 overScene{500.0F, 400.0F};
    const auto give = [&shell](const Event& event) { (void)shell.OnEvent(event); };
    for (const Vec2 start : {overPanel, overScene}) {
        give(PointerAt(start));
        PanelFrame(shell);
        give(ButtonEvent(EventKind::MouseButtonPressed, start));
        PanelFrame(shell);
        give(PointerAt(start + Vec2{10.0F, 10.0F}));
        PanelFrame(shell);
        give(ButtonEvent(EventKind::MouseButtonReleased, start + Vec2{10.0F, 10.0F}));
        PanelFrame(shell);
        give(WheelAt(start, Vec2{0.5F, 1.0F}));
        PanelFrame(shell);
    }
    give(KeyEvent(EventKind::KeyPressed, Key::LeftControl));
    give(KeyEvent(EventKind::KeyPressed, Key::A));
    PanelFrame(shell);
    give(KeyEvent(EventKind::KeyReleased, Key::A));
    give(KeyEvent(EventKind::KeyReleased, Key::LeftControl));
    PanelFrame(shell);
    give(TextEvent(kTypedWord));
    PanelFrame(shell);
}

} // namespace

TEST_CASE("[0005-CA-14] the input bridge asks for no memory after the first round of frames") {
    MemoryLogSink sink;
    Logger log(sink);
    ToolShell shell(log);

    // The first round builds the atlas of the letters, the panel and the lists of ImGui. The counter must see
    // it, or a round with no request below would prove nothing.
    AllocationTally first;
    {
        const AllocationCounter counter;
        InputRound(shell);
        first = counter.Tally();
    }
    CHECK(first.requests > 0);

    InputRound(shell);
    AllocationTally measured;
    {
        const AllocationCounter counter;
        for (int round = 0; round < kMeasuredRounds; ++round) {
            InputRound(shell);
        }
        measured = counter.Tally();
    }
    INFO(DescribeCountedRequests());
    CHECK(measured.requests == 0);
    CHECK(measured.bytes == 0);
}
