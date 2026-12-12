#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nexum::platform {

// A key of the keyboard by its place, whatever the layout of the system prints on it: the keys are apart from
// the text that they type (IV.1 of the reference spec), which comes in TypedText.
// Each key is named after the key of the US layout at its place, and its value is its usage in the keyboard
// page (0x07) of the USB HID Usage Tables, the same on every system, and below 256 for every key of the page.
// The keys outside this list do not reach the program until a slice needs them.
enum class Key : std::uint8_t {
    Unknown = 0,
    A = 0x04,
    B = 0x05,
    C = 0x06,
    D = 0x07,
    E = 0x08,
    F = 0x09,
    G = 0x0A,
    H = 0x0B,
    I = 0x0C,
    J = 0x0D,
    K = 0x0E,
    L = 0x0F,
    M = 0x10,
    N = 0x11,
    O = 0x12,
    P = 0x13,
    Q = 0x14,
    R = 0x15,
    S = 0x16,
    T = 0x17,
    U = 0x18,
    V = 0x19,
    W = 0x1A,
    X = 0x1B,
    Y = 0x1C,
    Z = 0x1D,
    Digit1 = 0x1E,
    Digit2 = 0x1F,
    Digit3 = 0x20,
    Digit4 = 0x21,
    Digit5 = 0x22,
    Digit6 = 0x23,
    Digit7 = 0x24,
    Digit8 = 0x25,
    Digit9 = 0x26,
    Digit0 = 0x27,
    Return = 0x28,
    Escape = 0x29,
    Backspace = 0x2A,
    Tab = 0x2B,
    Space = 0x2C,
    Minus = 0x2D,
    Equals = 0x2E,
    LeftBracket = 0x2F,
    RightBracket = 0x30,
    Backslash = 0x31,
    // The key next to Return on ISO keyboards.
    NonUsHash = 0x32,
    Semicolon = 0x33,
    Apostrophe = 0x34,
    Grave = 0x35,
    Comma = 0x36,
    Period = 0x37,
    Slash = 0x38,
    CapsLock = 0x39,
    F1 = 0x3A,
    F2 = 0x3B,
    F3 = 0x3C,
    F4 = 0x3D,
    F5 = 0x3E,
    F6 = 0x3F,
    F7 = 0x40,
    F8 = 0x41,
    F9 = 0x42,
    F10 = 0x43,
    F11 = 0x44,
    F12 = 0x45,
    PrintScreen = 0x46,
    ScrollLock = 0x47,
    Pause = 0x48,
    Insert = 0x49,
    Home = 0x4A,
    PageUp = 0x4B,
    Delete = 0x4C,
    End = 0x4D,
    PageDown = 0x4E,
    Right = 0x4F,
    Left = 0x50,
    Down = 0x51,
    Up = 0x52,
    NumLock = 0x53,
    KeypadDivide = 0x54,
    KeypadMultiply = 0x55,
    KeypadMinus = 0x56,
    KeypadPlus = 0x57,
    KeypadEnter = 0x58,
    Keypad1 = 0x59,
    Keypad2 = 0x5A,
    Keypad3 = 0x5B,
    Keypad4 = 0x5C,
    Keypad5 = 0x5D,
    Keypad6 = 0x5E,
    Keypad7 = 0x5F,
    Keypad8 = 0x60,
    Keypad9 = 0x61,
    Keypad0 = 0x62,
    KeypadPeriod = 0x63,
    // The key next to the left Shift on ISO keyboards.
    NonUsBackslash = 0x64,
    // The key next to the right Shift on Brazilian (ABNT2) and Japanese keyboards.
    International1 = 0x87,
    LeftControl = 0xE0,
    LeftShift = 0xE1,
    LeftAlt = 0xE2,
    // The Windows key, or Command on a Mac.
    LeftSystem = 0xE3,
    RightControl = 0xE4,
    RightShift = 0xE5,
    RightAlt = 0xE6,
    RightSystem = 0xE7,
};

enum class MouseButton : std::uint8_t {
    Left,
    Middle,
    Right,
    // The side buttons, which go back and forward in a browser.
    Back,
    Forward,
};

// The text of one TextTyped event (Nexum/Platform/Application.hpp): at most kCapacity bytes of UTF-8, kept in
// the event itself, so an event never asks for memory. The platform fills it with whole characters only: a
// longer text comes in several events, cut between two characters.
struct TypedText {
    static constexpr std::size_t kCapacity = 32;

    std::array<char, kCapacity> bytes{};
    // How many of the bytes are the text.
    std::uint8_t size = 0;

    // The text, never more than its kCapacity bytes.
    [[nodiscard]] std::string_view View() const noexcept {
        return {bytes.data(), std::min<std::size_t>(size, kCapacity)};
    }
};

} // namespace nexum::platform
