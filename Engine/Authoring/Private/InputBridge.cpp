#include "InputBridge.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <string_view>

namespace nexum::authoring {

namespace {

using platform::EventKind;
using platform::Key;
using platform::MouseButton;

struct KeyPair {
    Key key = Key::Unknown;
    ImGuiKey guiKey = ImGuiKey_None;
};

// Every key of Nexum/Platform/Input.hpp that ImGui has, with the key of ImGui at the same place of the US
// layout: the platform names the keys by their place, whatever the layout prints on them. NonUsHash, the key
// next to Return on ISO keyboards, is at the place of Backslash on US keyboards. International1, next to the
// right Shift of Brazilian and Japanese keyboards, has no key in ImGui: it reaches ImGui only as the text it
// types.
constexpr std::array kKeyPairs{
    KeyPair{Key::A, ImGuiKey_A},
    KeyPair{Key::B, ImGuiKey_B},
    KeyPair{Key::C, ImGuiKey_C},
    KeyPair{Key::D, ImGuiKey_D},
    KeyPair{Key::E, ImGuiKey_E},
    KeyPair{Key::F, ImGuiKey_F},
    KeyPair{Key::G, ImGuiKey_G},
    KeyPair{Key::H, ImGuiKey_H},
    KeyPair{Key::I, ImGuiKey_I},
    KeyPair{Key::J, ImGuiKey_J},
    KeyPair{Key::K, ImGuiKey_K},
    KeyPair{Key::L, ImGuiKey_L},
    KeyPair{Key::M, ImGuiKey_M},
    KeyPair{Key::N, ImGuiKey_N},
    KeyPair{Key::O, ImGuiKey_O},
    KeyPair{Key::P, ImGuiKey_P},
    KeyPair{Key::Q, ImGuiKey_Q},
    KeyPair{Key::R, ImGuiKey_R},
    KeyPair{Key::S, ImGuiKey_S},
    KeyPair{Key::T, ImGuiKey_T},
    KeyPair{Key::U, ImGuiKey_U},
    KeyPair{Key::V, ImGuiKey_V},
    KeyPair{Key::W, ImGuiKey_W},
    KeyPair{Key::X, ImGuiKey_X},
    KeyPair{Key::Y, ImGuiKey_Y},
    KeyPair{Key::Z, ImGuiKey_Z},
    KeyPair{Key::Digit1, ImGuiKey_1},
    KeyPair{Key::Digit2, ImGuiKey_2},
    KeyPair{Key::Digit3, ImGuiKey_3},
    KeyPair{Key::Digit4, ImGuiKey_4},
    KeyPair{Key::Digit5, ImGuiKey_5},
    KeyPair{Key::Digit6, ImGuiKey_6},
    KeyPair{Key::Digit7, ImGuiKey_7},
    KeyPair{Key::Digit8, ImGuiKey_8},
    KeyPair{Key::Digit9, ImGuiKey_9},
    KeyPair{Key::Digit0, ImGuiKey_0},
    KeyPair{Key::Return, ImGuiKey_Enter},
    KeyPair{Key::Escape, ImGuiKey_Escape},
    KeyPair{Key::Backspace, ImGuiKey_Backspace},
    KeyPair{Key::Tab, ImGuiKey_Tab},
    KeyPair{Key::Space, ImGuiKey_Space},
    KeyPair{Key::Minus, ImGuiKey_Minus},
    KeyPair{Key::Equals, ImGuiKey_Equal},
    KeyPair{Key::LeftBracket, ImGuiKey_LeftBracket},
    KeyPair{Key::RightBracket, ImGuiKey_RightBracket},
    KeyPair{Key::Backslash, ImGuiKey_Backslash},
    KeyPair{Key::NonUsHash, ImGuiKey_Backslash},
    KeyPair{Key::Semicolon, ImGuiKey_Semicolon},
    KeyPair{Key::Apostrophe, ImGuiKey_Apostrophe},
    KeyPair{Key::Grave, ImGuiKey_GraveAccent},
    KeyPair{Key::Comma, ImGuiKey_Comma},
    KeyPair{Key::Period, ImGuiKey_Period},
    KeyPair{Key::Slash, ImGuiKey_Slash},
    KeyPair{Key::CapsLock, ImGuiKey_CapsLock},
    KeyPair{Key::F1, ImGuiKey_F1},
    KeyPair{Key::F2, ImGuiKey_F2},
    KeyPair{Key::F3, ImGuiKey_F3},
    KeyPair{Key::F4, ImGuiKey_F4},
    KeyPair{Key::F5, ImGuiKey_F5},
    KeyPair{Key::F6, ImGuiKey_F6},
    KeyPair{Key::F7, ImGuiKey_F7},
    KeyPair{Key::F8, ImGuiKey_F8},
    KeyPair{Key::F9, ImGuiKey_F9},
    KeyPair{Key::F10, ImGuiKey_F10},
    KeyPair{Key::F11, ImGuiKey_F11},
    KeyPair{Key::F12, ImGuiKey_F12},
    KeyPair{Key::PrintScreen, ImGuiKey_PrintScreen},
    KeyPair{Key::ScrollLock, ImGuiKey_ScrollLock},
    KeyPair{Key::Pause, ImGuiKey_Pause},
    KeyPair{Key::Insert, ImGuiKey_Insert},
    KeyPair{Key::Home, ImGuiKey_Home},
    KeyPair{Key::PageUp, ImGuiKey_PageUp},
    KeyPair{Key::Delete, ImGuiKey_Delete},
    KeyPair{Key::End, ImGuiKey_End},
    KeyPair{Key::PageDown, ImGuiKey_PageDown},
    KeyPair{Key::Right, ImGuiKey_RightArrow},
    KeyPair{Key::Left, ImGuiKey_LeftArrow},
    KeyPair{Key::Down, ImGuiKey_DownArrow},
    KeyPair{Key::Up, ImGuiKey_UpArrow},
    KeyPair{Key::NumLock, ImGuiKey_NumLock},
    KeyPair{Key::KeypadDivide, ImGuiKey_KeypadDivide},
    KeyPair{Key::KeypadMultiply, ImGuiKey_KeypadMultiply},
    KeyPair{Key::KeypadMinus, ImGuiKey_KeypadSubtract},
    KeyPair{Key::KeypadPlus, ImGuiKey_KeypadAdd},
    KeyPair{Key::KeypadEnter, ImGuiKey_KeypadEnter},
    KeyPair{Key::Keypad1, ImGuiKey_Keypad1},
    KeyPair{Key::Keypad2, ImGuiKey_Keypad2},
    KeyPair{Key::Keypad3, ImGuiKey_Keypad3},
    KeyPair{Key::Keypad4, ImGuiKey_Keypad4},
    KeyPair{Key::Keypad5, ImGuiKey_Keypad5},
    KeyPair{Key::Keypad6, ImGuiKey_Keypad6},
    KeyPair{Key::Keypad7, ImGuiKey_Keypad7},
    KeyPair{Key::Keypad8, ImGuiKey_Keypad8},
    KeyPair{Key::Keypad9, ImGuiKey_Keypad9},
    KeyPair{Key::Keypad0, ImGuiKey_Keypad0},
    KeyPair{Key::KeypadPeriod, ImGuiKey_KeypadDecimal},
    KeyPair{Key::NonUsBackslash, ImGuiKey_Oem102},
    KeyPair{Key::LeftControl, ImGuiKey_LeftCtrl},
    KeyPair{Key::LeftShift, ImGuiKey_LeftShift},
    KeyPair{Key::LeftAlt, ImGuiKey_LeftAlt},
    KeyPair{Key::LeftSystem, ImGuiKey_LeftSuper},
    KeyPair{Key::RightControl, ImGuiKey_RightCtrl},
    KeyPair{Key::RightShift, ImGuiKey_RightShift},
    KeyPair{Key::RightAlt, ImGuiKey_RightAlt},
    KeyPair{Key::RightSystem, ImGuiKey_RightSuper},
};

// Every value of Key, which is below 256 (Nexum/Platform/Input.hpp).
constexpr std::size_t kKeyValues = 256;

// The key of ImGui of each value of Key; ImGuiKey_None for the keys that ImGui does not have.
constexpr std::array<ImGuiKey, kKeyValues> kGuiKeys = [] {
    std::array<ImGuiKey, kKeyValues> keys{};
    keys.fill(ImGuiKey_None);
    for (const KeyPair& pair : kKeyPairs) {
        keys.at(static_cast<std::size_t>(pair.key)) = pair.guiKey;
    }
    return keys;
}();

// The eight modifier keys follow each other in Key, the left four and then the right four, each side in the
// order Control, Shift, Alt and System.
constexpr unsigned kFirstModifier = static_cast<unsigned>(Key::LeftControl);
constexpr unsigned kLastModifier = static_cast<unsigned>(Key::RightSystem);
static_assert(kLastModifier - kFirstModifier == 7 &&
                  static_cast<unsigned>(Key::RightControl) == kFirstModifier + 4,
              "the modifier keys of Nexum/Platform/Input.hpp are not eight values in a row");
constexpr std::uint8_t kControlBits = 0b0001'0001;
constexpr std::uint8_t kShiftBits = 0b0010'0010;
constexpr std::uint8_t kAltBits = 0b0100'0100;
constexpr std::uint8_t kSystemBits = 0b1000'1000;

// The button of ImGui of each button of the platform. ImGui names only the first three of its five buttons;
// the side buttons are the fourth and the fifth, as SDL counts them.
[[nodiscard]] std::optional<int> GuiButtonOf(MouseButton button) noexcept {
    constexpr int kBackButton = 3;
    constexpr int kForwardButton = 4;
    switch (button) {
    case MouseButton::Left:
        return ImGuiMouseButton_Left;
    case MouseButton::Middle:
        return ImGuiMouseButton_Middle;
    case MouseButton::Right:
        return ImGuiMouseButton_Right;
    case MouseButton::Back:
        return kBackButton;
    case MouseButton::Forward:
        return kForwardButton;
    }
    return std::nullopt;
}

void GivePointer(ImGuiIO& io, const platform::Event& event) noexcept {
    io.AddMousePosEvent(event.pointer.x, event.pointer.y);
}

// The button goes with the place of the pointer, in case no move came before it: a button that goes down
// acts where the pointer is.
void GiveButton(ImGuiIO& io, const platform::Event& event) noexcept {
    const std::optional<int> button = GuiButtonOf(event.button);
    if (!button) {
        return;
    }
    GivePointer(io, event);
    io.AddMouseButtonEvent(*button, event.kind == EventKind::MouseButtonPressed);
}

void GiveWheel(ImGuiIO& io, const platform::Event& event) noexcept {
    GivePointer(io, event);
    // Both count y away from the user as up, but ImGui counts x to the left and the platform to the right.
    io.AddMouseWheelEvent(-event.wheel.x, event.wheel.y);
}

// ImGui wants the modifiers before each key, as they are with it: Ctrl while either Ctrl is held, and so on.
// It ignores a modifier that did not change. On a Mac, ImGui itself swaps Command and Ctrl, so its shortcuts
// with Ctrl use Command there.
void GiveKey(ImGuiIO& io, Key key, bool down, HeldModifiers& modifiers) noexcept {
    modifiers.Note(key, down);
    io.AddKeyEvent(ImGuiMod_Ctrl, modifiers.Control());
    io.AddKeyEvent(ImGuiMod_Shift, modifiers.Shift());
    io.AddKeyEvent(ImGuiMod_Alt, modifiers.Alt());
    io.AddKeyEvent(ImGuiMod_Super, modifiers.System());
    // ImGui ignores ImGuiKey_None, the keys that it does not have.
    io.AddKeyEvent(kGuiKeys.at(static_cast<std::size_t>(key)), down);
}

// ImGui reads the text up to a null byte, which typed text never has (Nexum/Platform/Application.hpp).
void GiveText(ImGuiIO& io, const platform::TypedText& text) noexcept {
    std::array<char, platform::TypedText::kCapacity + 1> withEnd{};
    const std::string_view typed = text.View();
    std::ranges::copy(typed, withEnd.begin());
    io.AddInputCharactersUTF8(withEnd.data());
}

[[nodiscard]] EventUse ShellWhen(bool shellWantsIt) noexcept {
    return shellWantsIt ? EventUse::Shell : EventUse::Program;
}

} // namespace

void HeldModifiers::Note(Key key, bool down) noexcept {
    const auto value = static_cast<unsigned>(key);
    if (value < kFirstModifier || value > kLastModifier) {
        return;
    }
    const auto bit = static_cast<std::uint8_t>(1U << (value - kFirstModifier));
    m_held = down ? static_cast<std::uint8_t>(m_held | bit) : static_cast<std::uint8_t>(m_held & ~bit);
}

bool HeldModifiers::Control() const noexcept {
    return (m_held & kControlBits) != 0;
}

bool HeldModifiers::Shift() const noexcept {
    return (m_held & kShiftBits) != 0;
}

bool HeldModifiers::Alt() const noexcept {
    return (m_held & kAltBits) != 0;
}

bool HeldModifiers::System() const noexcept {
    return (m_held & kSystemBits) != 0;
}

void GiveToGui(ImGuiIO& io, const platform::Event& event, HeldModifiers& modifiers) noexcept {
    switch (event.kind) {
    case EventKind::PointerMoved:
        GivePointer(io, event);
        return;
    case EventKind::MouseButtonPressed:
    case EventKind::MouseButtonReleased:
        GiveButton(io, event);
        return;
    case EventKind::WheelTurned:
        GiveWheel(io, event);
        return;
    case EventKind::KeyPressed:
    case EventKind::KeyReleased:
        GiveKey(io, event.key, event.kind == EventKind::KeyPressed, modifiers);
        return;
    case EventKind::TextTyped:
        GiveText(io, event.text);
        return;
    case EventKind::QuitRequested:
    case EventKind::WindowResized:
    case EventKind::WindowMinimized:
    case EventKind::WindowRestored:
    case EventKind::WindowCloseRequested:
        // Not input: ImGui learns the size of the target at the start of each frame.
        return;
    }
}

EventUse UseOf(const ImGuiIO& io, const platform::Event& event, bool menuOpen) noexcept {
    switch (event.kind) {
    case EventKind::PointerMoved:
    case EventKind::MouseButtonPressed:
    case EventKind::WheelTurned:
        return ShellWhen(io.WantCaptureMouse);
    case EventKind::KeyPressed:
        return ShellWhen(io.WantCaptureKeyboard || menuOpen);
    case EventKind::TextTyped:
        return ShellWhen(io.WantTextInput);
    case EventKind::MouseButtonReleased:
    case EventKind::KeyReleased:
    case EventKind::QuitRequested:
    case EventKind::WindowResized:
    case EventKind::WindowMinimized:
    case EventKind::WindowRestored:
    case EventKind::WindowCloseRequested:
        // What goes up reaches both, so a drag or a held key that started on one side ends on both. The
        // events that are not input are the program's.
        return EventUse::Program;
    }
    return EventUse::Program;
}

} // namespace nexum::authoring
