// The input bridge of the shell of slice 5 (CA-10): the events of the platform become those of ImGui, and the
// shell says who uses each one. The tests give the shell the events that the platform would send and draw the
// windows of ImGui themselves, through the single header of the module (ADR 0049).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

using nexum::authoring::EventUse;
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

// The panel of the tests: a window of ImGui from (100, 100) to (300, 300) of the target.
constexpr float kPanelCorner = 100.0F;
constexpr float kPanelSide = 200.0F;
const Vec2 kOverPanel{200.0F, 200.0F};
const Vec2 kElsewhereOverPanel{150.0F, 250.0F};
const Vec2 kOverScene{500.0F, 400.0F};
const Vec2 kElsewhereOverScene{550.0F, 300.0F};

// "ação", in UTF-8.
constexpr std::string_view kTypedWord = "a\xC3\xA7\xC3\xA3o";

struct ShellFixture {
    MemoryLogSink sink;
    Logger log{sink};
    ToolShell shell{log};
};

[[nodiscard]] Event PointerAt(Vec2 place) {
    Event event;
    event.kind = EventKind::PointerMoved;
    event.pointer = place;
    return event;
}

[[nodiscard]] Event ButtonEvent(EventKind kind, MouseButton button, Vec2 place) {
    Event event;
    event.kind = kind;
    event.button = button;
    event.pointer = place;
    return event;
}

[[nodiscard]] Event Press(Vec2 place) {
    return ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Left, place);
}

[[nodiscard]] Event Release(Vec2 place) {
    return ButtonEvent(EventKind::MouseButtonReleased, MouseButton::Left, place);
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
    REQUIRE(text.size() <= event.text.bytes.size());
    std::ranges::copy(text, event.text.bytes.begin());
    event.text.size = static_cast<std::uint8_t>(text.size());
    return event;
}

void DrawPanel() {
    ImGui::SetNextWindowPos(ImVec2{kPanelCorner, kPanelCorner}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2{kPanelSide, kPanelSide}, ImGuiCond_Always);
    ImGui::Begin("Panel");
    ImGui::End();
}

// One frame of the shell with the panel and nothing else. ImGui takes the events given before it at its
// start, but it leaves for the next frame a change of the mouse that comes after a change of another kind (a
// move after a button, a button after the wheel) and a second change of the same button or key, as a person
// would make them one after the other. So the tests give such changes frames of their own.
void PanelFrame(ToolShell& shell) {
    shell.BeginFrame(kTarget, kFrameTime);
    DrawPanel();
    shell.EndFrame();
}

// One frame of the shell with the panel and one field of text in it, which takes the keyboard when `focus`.
void FieldFrame(ToolShell& shell, std::array<char, 64>& field, bool focus) {
    shell.BeginFrame(kTarget, kFrameTime);
    ImGui::SetNextWindowPos(ImVec2{kPanelCorner, kPanelCorner}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2{kPanelSide, kPanelSide}, ImGuiCond_Always);
    ImGui::Begin("Panel");
    if (focus) {
        ImGui::SetKeyboardFocusHere();
    }
    ImGui::InputText("##field", field.data(), field.size());
    ImGui::End();
    shell.EndFrame();
}

// ImGui swaps Command and Ctrl on a Mac (io.ConfigMacOSXBehaviors), so a Ctrl of the platform is the Super of
// ImGui there, and the other way around.
[[nodiscard]] bool ControlHeld(const ImGuiIO& io) {
    return io.ConfigMacOSXBehaviors ? io.KeySuper : io.KeyCtrl;
}

[[nodiscard]] bool SystemHeld(const ImGuiIO& io) {
    return io.ConfigMacOSXBehaviors ? io.KeyCtrl : io.KeySuper;
}

} // namespace

TEST_CASE("[0005-CA-10] with the pointer over a panel, the shell keeps the wheel, the buttons and the drag") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    PanelFrame(shell);
    // ImGui learns where the pointer is at the start of the next frame, so the move that brings the pointer
    // over the panel still reaches the program, which uses only the moves of a drag.
    CHECK(shell.OnEvent(PointerAt(kOverPanel)) == EventUse::Program);
    PanelFrame(shell);

    CHECK(shell.OnEvent(WheelAt(kOverPanel, Vec2{0.0F, 1.0F})) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Right, kOverPanel)) ==
          EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(ButtonEvent(EventKind::MouseButtonReleased, MouseButton::Right, kOverPanel)) ==
          EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Press(kOverPanel)) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverPanel)) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(WheelAt(kElsewhereOverPanel, Vec2{0.0F, -1.0F})) == EventUse::Shell);
    PanelFrame(shell);
    // The button that goes up reaches the program too.
    CHECK(shell.OnEvent(Release(kElsewhereOverPanel)) == EventUse::Program);
    PanelFrame(shell);
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Left));
}

TEST_CASE("[0005-CA-10] away from the panels and the fields, the keys and the mouse reach the program") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kOverScene)) == EventUse::Program);
    PanelFrame(shell);

    CHECK(shell.OnEvent(WheelAt(kOverScene, Vec2{0.0F, 1.0F})) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Press(kOverScene)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverScene)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Release(kElsewhereOverScene)) == EventUse::Program);
    PanelFrame(shell);
    CHECK_FALSE(shell.WantsText());
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::Right)) == EventUse::Program);
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::Right)) == EventUse::Program);
    CHECK(shell.OnEvent(TextEvent(kTypedWord)) == EventUse::Program);

    // The events that are not input belong to the program.
    Event resized;
    resized.kind = EventKind::WindowResized;
    resized.size = PixelSize{.width = 800, .height = 600};
    CHECK(shell.OnEvent(resized) == EventUse::Program);
    Event quit;
    quit.kind = EventKind::QuitRequested;
    CHECK(shell.OnEvent(quit) == EventUse::Program);
}

TEST_CASE(
    "[0005-CA-10] a drag that starts over the scene stays with the program over a panel, and ends on both") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kOverScene)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Press(kOverScene)) == EventUse::Program);
    PanelFrame(shell);

    // ImGui keeps the drag where it started: over the panel, the pointer still turns the camera.
    CHECK(shell.OnEvent(PointerAt(kOverPanel)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverPanel)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(WheelAt(kElsewhereOverPanel, Vec2{0.0F, 1.0F})) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Release(kElsewhereOverPanel)) == EventUse::Program);
    PanelFrame(shell);

    // ImGui saw the button go up, so nothing stays held. It ends the drag in the frame that takes the button
    // going up, and at the start of the next one the panel takes the pointer again.
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Left));
    CHECK(shell.OnEvent(PointerAt(kOverPanel)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverPanel)) == EventUse::Shell);
}

TEST_CASE(
    "[0005-CA-10] a drag that starts over a panel stays with the shell over the scene, and ends on both") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kOverPanel)) == EventUse::Program);
    PanelFrame(shell);
    CHECK(shell.OnEvent(Press(kOverPanel)) == EventUse::Shell);
    PanelFrame(shell);

    // Over the scene, the drag that started over the panel does not turn the camera.
    CHECK(shell.OnEvent(PointerAt(kOverScene)) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverScene)) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(WheelAt(kElsewhereOverScene, Vec2{0.0F, 1.0F})) == EventUse::Shell);
    PanelFrame(shell);
    // The button that goes up reaches the program too, which ends a drag of its own, if it has one.
    CHECK(shell.OnEvent(Release(kElsewhereOverScene)) == EventUse::Program);
    PanelFrame(shell);

    // ImGui ends the drag in the frame that takes the button going up, and at the start of the next one the
    // scene has the pointer again.
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Left));
    CHECK(shell.OnEvent(PointerAt(kOverScene)) == EventUse::Shell);
    PanelFrame(shell);
    CHECK(shell.OnEvent(PointerAt(kElsewhereOverScene)) == EventUse::Program);
}

TEST_CASE("[0005-CA-10] with a field of text active, the keys and the text go to the shell and write in it") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    std::array<char, 64> field{};
    FieldFrame(shell, field, false);
    CHECK_FALSE(shell.WantsText());
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::A)) == EventUse::Program);
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::A)) == EventUse::Program);

    // ImGui moves the keyboard to the field in the frame after the one that asks for it, and says so at the
    // start of the frame after that.
    FieldFrame(shell, field, true);
    FieldFrame(shell, field, false);
    CHECK_FALSE(shell.WantsText());
    FieldFrame(shell, field, false);
    REQUIRE(shell.WantsText());
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::A)) == EventUse::Shell);
    CHECK(shell.OnEvent(TextEvent(kTypedWord)) == EventUse::Shell);
    // The key that goes up reaches the program too, which ends a held key of its own, if it has one.
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::A)) == EventUse::Program);
    FieldFrame(shell, field, false);
    CHECK(std::string_view{field.data()} == kTypedWord);

    // Esc leaves the field in the frame that takes it, and ImGui says so at the start of the next one: then
    // the keys go back to the program.
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::Escape)) == EventUse::Shell);
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::Escape)) == EventUse::Program);
    FieldFrame(shell, field, false);
    CHECK(shell.WantsText());
    FieldFrame(shell, field, false);
    CHECK_FALSE(shell.WantsText());
    CHECK(shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::A)) == EventUse::Program);
}

TEST_CASE("[0005-CA-10] the shell gives ImGui the place of the pointer, the buttons and the wheel") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    const ImGuiIO& io = ImGui::GetIO();

    (void)shell.OnEvent(PointerAt(Vec2{123.75F, 45.25F}));
    for (const MouseButton button :
         {MouseButton::Middle, MouseButton::Right, MouseButton::Back, MouseButton::Forward}) {
        (void)shell.OnEvent(ButtonEvent(EventKind::MouseButtonPressed, button, Vec2{123.75F, 45.25F}));
    }
    PanelFrame(shell);
    // ImGui keeps the pointer in whole pixels.
    CHECK(io.MousePos.x == 123.0F);
    CHECK(io.MousePos.y == 45.0F);
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Left));
    CHECK(ImGui::IsMouseDown(ImGuiMouseButton_Middle));
    CHECK(ImGui::IsMouseDown(ImGuiMouseButton_Right));
    // ImGui names only its first three buttons; the side buttons are the fourth and the fifth.
    CHECK(io.MouseDown[3]);
    CHECK(io.MouseDown[4]);

    // Both count y away from the user as up, but ImGui counts x to the left. ImGui holds the turn of the
    // wheel only during the frame.
    (void)shell.OnEvent(WheelAt(Vec2{123.75F, 45.25F}, Vec2{0.5F, 2.0F}));
    shell.BeginFrame(kTarget, kFrameTime);
    CHECK(io.MouseWheel == 2.0F);
    CHECK(io.MouseWheelH == -0.5F);
    DrawPanel();
    shell.EndFrame();

    for (const MouseButton button :
         {MouseButton::Middle, MouseButton::Right, MouseButton::Back, MouseButton::Forward}) {
        (void)shell.OnEvent(ButtonEvent(EventKind::MouseButtonReleased, button, Vec2{123.75F, 45.25F}));
    }
    PanelFrame(shell);
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Middle));
    CHECK_FALSE(ImGui::IsMouseDown(ImGuiMouseButton_Right));
    CHECK_FALSE(io.MouseDown[3]);
    CHECK_FALSE(io.MouseDown[4]);
}

TEST_CASE("[0005-CA-10] the shell gives ImGui each key at its place on the keyboard") {
    struct Pair {
        Key key;
        ImGuiKey guiKey;
    };
    // A sample of each group of keys, with the ones whose names differ.
    constexpr std::array kPairs{
        Pair{Key::A, ImGuiKey_A},
        Pair{Key::Z, ImGuiKey_Z},
        Pair{Key::Digit0, ImGuiKey_0},
        Pair{Key::Digit1, ImGuiKey_1},
        Pair{Key::Return, ImGuiKey_Enter},
        Pair{Key::Equals, ImGuiKey_Equal},
        Pair{Key::Grave, ImGuiKey_GraveAccent},
        Pair{Key::NonUsHash, ImGuiKey_Backslash},
        Pair{Key::NonUsBackslash, ImGuiKey_Oem102},
        Pair{Key::F12, ImGuiKey_F12},
        Pair{Key::Left, ImGuiKey_LeftArrow},
        Pair{Key::Up, ImGuiKey_UpArrow},
        Pair{Key::KeypadMinus, ImGuiKey_KeypadSubtract},
        Pair{Key::KeypadPeriod, ImGuiKey_KeypadDecimal},
        Pair{Key::KeypadEnter, ImGuiKey_KeypadEnter},
        Pair{Key::Keypad0, ImGuiKey_Keypad0},
    };
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    for (const Pair& pair : kPairs) {
        CAPTURE(static_cast<int>(pair.key));
        (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, pair.key));
        PanelFrame(shell);
        CHECK(ImGui::IsKeyDown(pair.guiKey));
        (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, pair.key));
        PanelFrame(shell);
        CHECK_FALSE(ImGui::IsKeyDown(pair.guiKey));
    }

    // A key that ImGui does not have changes no key of ImGui.
    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::International1));
    PanelFrame(shell);
    for (int key = ImGuiKey_NamedKey_BEGIN; key < ImGuiKey_NamedKey_END; ++key) {
        CAPTURE(key);
        CHECK_FALSE(ImGui::IsKeyDown(static_cast<ImGuiKey>(key)));
    }
}

TEST_CASE("[0005-CA-10] the shell gives ImGui the modifiers while either key of each is held") {
    ShellFixture fixture;
    ToolShell& shell = fixture.shell;
    const ImGuiIO& io = ImGui::GetIO();

    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::LeftControl));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::RightShift));
    PanelFrame(shell);
    CHECK(ControlHeld(io));
    CHECK(io.KeyShift);
    CHECK_FALSE(io.KeyAlt);
    CHECK_FALSE(SystemHeld(io));

    // The other Ctrl keeps Ctrl held when the first goes up.
    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::RightControl));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::LeftControl));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::RightShift));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::LeftAlt));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyPressed, Key::RightSystem));
    PanelFrame(shell);
    CHECK(ControlHeld(io));
    CHECK_FALSE(io.KeyShift);
    CHECK(io.KeyAlt);
    CHECK(SystemHeld(io));

    (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::RightControl));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::LeftAlt));
    (void)shell.OnEvent(KeyEvent(EventKind::KeyReleased, Key::RightSystem));
    PanelFrame(shell);
    CHECK_FALSE(ControlHeld(io));
    CHECK_FALSE(io.KeyShift);
    CHECK_FALSE(io.KeyAlt);
    CHECK_FALSE(SystemHeld(io));
}
