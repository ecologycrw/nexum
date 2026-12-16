#include "InputTranslation.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>

namespace nexum::platform {

namespace {

struct KnownKey {
    Key key = Key::Unknown;
    SDL_Scancode scancode = SDL_SCANCODE_UNKNOWN;
};

// Every key of Nexum/Platform/Input.hpp, with the scancode of SDL at its place.
constexpr std::array kKnownKeys{
    KnownKey{Key::A, SDL_SCANCODE_A},
    KnownKey{Key::B, SDL_SCANCODE_B},
    KnownKey{Key::C, SDL_SCANCODE_C},
    KnownKey{Key::D, SDL_SCANCODE_D},
    KnownKey{Key::E, SDL_SCANCODE_E},
    KnownKey{Key::F, SDL_SCANCODE_F},
    KnownKey{Key::G, SDL_SCANCODE_G},
    KnownKey{Key::H, SDL_SCANCODE_H},
    KnownKey{Key::I, SDL_SCANCODE_I},
    KnownKey{Key::J, SDL_SCANCODE_J},
    KnownKey{Key::K, SDL_SCANCODE_K},
    KnownKey{Key::L, SDL_SCANCODE_L},
    KnownKey{Key::M, SDL_SCANCODE_M},
    KnownKey{Key::N, SDL_SCANCODE_N},
    KnownKey{Key::O, SDL_SCANCODE_O},
    KnownKey{Key::P, SDL_SCANCODE_P},
    KnownKey{Key::Q, SDL_SCANCODE_Q},
    KnownKey{Key::R, SDL_SCANCODE_R},
    KnownKey{Key::S, SDL_SCANCODE_S},
    KnownKey{Key::T, SDL_SCANCODE_T},
    KnownKey{Key::U, SDL_SCANCODE_U},
    KnownKey{Key::V, SDL_SCANCODE_V},
    KnownKey{Key::W, SDL_SCANCODE_W},
    KnownKey{Key::X, SDL_SCANCODE_X},
    KnownKey{Key::Y, SDL_SCANCODE_Y},
    KnownKey{Key::Z, SDL_SCANCODE_Z},
    KnownKey{Key::Digit1, SDL_SCANCODE_1},
    KnownKey{Key::Digit2, SDL_SCANCODE_2},
    KnownKey{Key::Digit3, SDL_SCANCODE_3},
    KnownKey{Key::Digit4, SDL_SCANCODE_4},
    KnownKey{Key::Digit5, SDL_SCANCODE_5},
    KnownKey{Key::Digit6, SDL_SCANCODE_6},
    KnownKey{Key::Digit7, SDL_SCANCODE_7},
    KnownKey{Key::Digit8, SDL_SCANCODE_8},
    KnownKey{Key::Digit9, SDL_SCANCODE_9},
    KnownKey{Key::Digit0, SDL_SCANCODE_0},
    KnownKey{Key::Return, SDL_SCANCODE_RETURN},
    KnownKey{Key::Escape, SDL_SCANCODE_ESCAPE},
    KnownKey{Key::Backspace, SDL_SCANCODE_BACKSPACE},
    KnownKey{Key::Tab, SDL_SCANCODE_TAB},
    KnownKey{Key::Space, SDL_SCANCODE_SPACE},
    KnownKey{Key::Minus, SDL_SCANCODE_MINUS},
    KnownKey{Key::Equals, SDL_SCANCODE_EQUALS},
    KnownKey{Key::LeftBracket, SDL_SCANCODE_LEFTBRACKET},
    KnownKey{Key::RightBracket, SDL_SCANCODE_RIGHTBRACKET},
    KnownKey{Key::Backslash, SDL_SCANCODE_BACKSLASH},
    KnownKey{Key::NonUsHash, SDL_SCANCODE_NONUSHASH},
    KnownKey{Key::Semicolon, SDL_SCANCODE_SEMICOLON},
    KnownKey{Key::Apostrophe, SDL_SCANCODE_APOSTROPHE},
    KnownKey{Key::Grave, SDL_SCANCODE_GRAVE},
    KnownKey{Key::Comma, SDL_SCANCODE_COMMA},
    KnownKey{Key::Period, SDL_SCANCODE_PERIOD},
    KnownKey{Key::Slash, SDL_SCANCODE_SLASH},
    KnownKey{Key::CapsLock, SDL_SCANCODE_CAPSLOCK},
    KnownKey{Key::F1, SDL_SCANCODE_F1},
    KnownKey{Key::F2, SDL_SCANCODE_F2},
    KnownKey{Key::F3, SDL_SCANCODE_F3},
    KnownKey{Key::F4, SDL_SCANCODE_F4},
    KnownKey{Key::F5, SDL_SCANCODE_F5},
    KnownKey{Key::F6, SDL_SCANCODE_F6},
    KnownKey{Key::F7, SDL_SCANCODE_F7},
    KnownKey{Key::F8, SDL_SCANCODE_F8},
    KnownKey{Key::F9, SDL_SCANCODE_F9},
    KnownKey{Key::F10, SDL_SCANCODE_F10},
    KnownKey{Key::F11, SDL_SCANCODE_F11},
    KnownKey{Key::F12, SDL_SCANCODE_F12},
    KnownKey{Key::PrintScreen, SDL_SCANCODE_PRINTSCREEN},
    KnownKey{Key::ScrollLock, SDL_SCANCODE_SCROLLLOCK},
    KnownKey{Key::Pause, SDL_SCANCODE_PAUSE},
    KnownKey{Key::Insert, SDL_SCANCODE_INSERT},
    KnownKey{Key::Home, SDL_SCANCODE_HOME},
    KnownKey{Key::PageUp, SDL_SCANCODE_PAGEUP},
    KnownKey{Key::Delete, SDL_SCANCODE_DELETE},
    KnownKey{Key::End, SDL_SCANCODE_END},
    KnownKey{Key::PageDown, SDL_SCANCODE_PAGEDOWN},
    KnownKey{Key::Right, SDL_SCANCODE_RIGHT},
    KnownKey{Key::Left, SDL_SCANCODE_LEFT},
    KnownKey{Key::Down, SDL_SCANCODE_DOWN},
    KnownKey{Key::Up, SDL_SCANCODE_UP},
    KnownKey{Key::NumLock, SDL_SCANCODE_NUMLOCKCLEAR},
    KnownKey{Key::KeypadDivide, SDL_SCANCODE_KP_DIVIDE},
    KnownKey{Key::KeypadMultiply, SDL_SCANCODE_KP_MULTIPLY},
    KnownKey{Key::KeypadMinus, SDL_SCANCODE_KP_MINUS},
    KnownKey{Key::KeypadPlus, SDL_SCANCODE_KP_PLUS},
    KnownKey{Key::KeypadEnter, SDL_SCANCODE_KP_ENTER},
    KnownKey{Key::Keypad1, SDL_SCANCODE_KP_1},
    KnownKey{Key::Keypad2, SDL_SCANCODE_KP_2},
    KnownKey{Key::Keypad3, SDL_SCANCODE_KP_3},
    KnownKey{Key::Keypad4, SDL_SCANCODE_KP_4},
    KnownKey{Key::Keypad5, SDL_SCANCODE_KP_5},
    KnownKey{Key::Keypad6, SDL_SCANCODE_KP_6},
    KnownKey{Key::Keypad7, SDL_SCANCODE_KP_7},
    KnownKey{Key::Keypad8, SDL_SCANCODE_KP_8},
    KnownKey{Key::Keypad9, SDL_SCANCODE_KP_9},
    KnownKey{Key::Keypad0, SDL_SCANCODE_KP_0},
    KnownKey{Key::KeypadPeriod, SDL_SCANCODE_KP_PERIOD},
    KnownKey{Key::NonUsBackslash, SDL_SCANCODE_NONUSBACKSLASH},
    KnownKey{Key::International1, SDL_SCANCODE_INTERNATIONAL1},
    KnownKey{Key::LeftControl, SDL_SCANCODE_LCTRL},
    KnownKey{Key::LeftShift, SDL_SCANCODE_LSHIFT},
    KnownKey{Key::LeftAlt, SDL_SCANCODE_LALT},
    KnownKey{Key::LeftSystem, SDL_SCANCODE_LGUI},
    KnownKey{Key::RightControl, SDL_SCANCODE_RCTRL},
    KnownKey{Key::RightShift, SDL_SCANCODE_RSHIFT},
    KnownKey{Key::RightAlt, SDL_SCANCODE_RALT},
    KnownKey{Key::RightSystem, SDL_SCANCODE_RGUI},
};

// SDL numbers its scancodes by the same USB usages as Key: each pair must have one value, which the header of
// SDL checks here, at every build.
static_assert(
    std::ranges::all_of(kKnownKeys,
                        [](const KnownKey& known) {
                            return static_cast<int>(known.key) == static_cast<int>(known.scancode);
                        }),
    "a key of Nexum/Platform/Input.hpp does not have the value of the scancode of SDL at its place");

// Whether each scancode is a key of the list.
constexpr std::array<bool, SDL_SCANCODE_COUNT> kIsKnownKey = [] {
    std::array<bool, SDL_SCANCODE_COUNT> known{};
    for (const KnownKey& pair : kKnownKeys) {
        known.at(static_cast<std::size_t>(pair.scancode)) = true;
    }
    return known;
}();

[[nodiscard]] bool IsKnown(int value) noexcept {
    return value >= 0 && value < SDL_SCANCODE_COUNT && kIsKnownKey[static_cast<std::size_t>(value)];
}

[[nodiscard]] std::optional<MouseButton> ButtonOf(Uint8 button) noexcept {
    switch (button) {
    case SDL_BUTTON_LEFT:
        return MouseButton::Left;
    case SDL_BUTTON_MIDDLE:
        return MouseButton::Middle;
    case SDL_BUTTON_RIGHT:
        return MouseButton::Right;
    case SDL_BUTTON_X1:
        return MouseButton::Back;
    case SDL_BUTTON_X2:
        return MouseButton::Forward;
    default:
        return std::nullopt;
    }
}

[[nodiscard]] std::optional<Uint8> SdlButton(MouseButton button) noexcept {
    switch (button) {
    case MouseButton::Left:
        return Uint8{SDL_BUTTON_LEFT};
    case MouseButton::Middle:
        return Uint8{SDL_BUTTON_MIDDLE};
    case MouseButton::Right:
        return Uint8{SDL_BUTTON_RIGHT};
    case MouseButton::Back:
        return Uint8{SDL_BUTTON_X1};
    case MouseButton::Forward:
        return Uint8{SDL_BUTTON_X2};
    }
    return std::nullopt;
}

// SDL gives the place of the pointer in points of the window; the drawing area has this many pixels in each
// point: 1 on a screen of normal density, and when the window is not open.
[[nodiscard]] float PixelsPerPoint(SDL_WindowID id) noexcept {
    SDL_Window* const window = SDL_GetWindowFromID(id);
    if (window == nullptr) {
        return 1.0F;
    }
    const float density = SDL_GetWindowPixelDensity(window);
    return density > 0.0F ? density : 1.0F;
}

[[nodiscard]] Event InputEvent(EventKind kind, SDL_WindowID window) noexcept {
    Event event;
    event.kind = kind;
    event.window = WindowId{.value = window};
    return event;
}

[[nodiscard]] core::Vec2 InPixels(float x, float y, float pixelsPerPoint) noexcept {
    return core::Vec2{x * pixelsPerPoint, y * pixelsPerPoint};
}

[[nodiscard]] std::optional<Event> TranslateKey(const SDL_KeyboardEvent& key) noexcept {
    if (!IsKnown(key.scancode)) {
        return std::nullopt;
    }
    Event event = InputEvent(key.type == SDL_EVENT_KEY_DOWN ? EventKind::KeyPressed : EventKind::KeyReleased,
                             key.windowID);
    event.key = static_cast<Key>(key.scancode);
    event.repeated = key.repeat;
    return event;
}

[[nodiscard]] std::optional<Event> TranslateButton(const SDL_MouseButtonEvent& button) noexcept {
    const std::optional<MouseButton> known = ButtonOf(button.button);
    if (!known) {
        return std::nullopt;
    }
    Event event = InputEvent(button.type == SDL_EVENT_MOUSE_BUTTON_DOWN ? EventKind::MouseButtonPressed
                                                                        : EventKind::MouseButtonReleased,
                             button.windowID);
    event.button = *known;
    event.pointer = InPixels(button.x, button.y, PixelsPerPoint(button.windowID));
    return event;
}

[[nodiscard]] Event TranslateMotion(const SDL_MouseMotionEvent& motion) noexcept {
    const float pixelsPerPoint = PixelsPerPoint(motion.windowID);
    Event event = InputEvent(EventKind::PointerMoved, motion.windowID);
    event.pointer = InPixels(motion.x, motion.y, pixelsPerPoint);
    event.motion = InPixels(motion.xrel, motion.yrel, pixelsPerPoint);
    return event;
}

[[nodiscard]] Event TranslateWheel(const SDL_MouseWheelEvent& wheel) noexcept {
    Event event = InputEvent(EventKind::WheelTurned, wheel.windowID);
    event.pointer = InPixels(wheel.mouse_x, wheel.mouse_y, PixelsPerPoint(wheel.windowID));
    event.wheel = core::Vec2{wheel.x, wheel.y};
    return event;
}

[[nodiscard]] bool IsFinite(const core::Vec2& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

[[nodiscard]] core::Result<void> CheckNumbers(const Event& event) {
    if (!IsFinite(event.pointer) || !IsFinite(event.motion) || !IsFinite(event.wheel)) {
        return core::MakeError(
            "a synthetic input needs finite numbers for the pointer, the motion and the wheel");
    }
    return {};
}

[[nodiscard]] core::Result<SDL_Event> SdlKey(const Event& event) {
    if (!IsKnown(static_cast<int>(event.key))) {
        return core::MakeError("a synthetic key must be one of the keys of Input.hpp, not " +
                               std::to_string(static_cast<unsigned>(event.key)));
    }
    SDL_Event sdl{};
    sdl.key.type = event.kind == EventKind::KeyPressed ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    sdl.key.windowID = event.window.value;
    sdl.key.scancode = static_cast<SDL_Scancode>(event.key);
    sdl.key.down = event.kind == EventKind::KeyPressed;
    sdl.key.repeat = event.repeated;
    return sdl;
}

[[nodiscard]] core::Result<SDL_Event> SdlButtonEvent(const Event& event) {
    const std::optional<Uint8> button = SdlButton(event.button);
    if (!button) {
        return core::MakeError("a synthetic button must be one of the buttons of Input.hpp, not " +
                               std::to_string(static_cast<unsigned>(event.button)));
    }
    const float pixelsPerPoint = PixelsPerPoint(event.window.value);
    SDL_Event sdl{};
    sdl.button.type =
        event.kind == EventKind::MouseButtonPressed ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    sdl.button.windowID = event.window.value;
    sdl.button.button = *button;
    sdl.button.down = event.kind == EventKind::MouseButtonPressed;
    sdl.button.clicks = 1;
    sdl.button.x = event.pointer.x / pixelsPerPoint;
    sdl.button.y = event.pointer.y / pixelsPerPoint;
    return sdl;
}

[[nodiscard]] SDL_Event SdlMotion(const Event& event) noexcept {
    const float pixelsPerPoint = PixelsPerPoint(event.window.value);
    SDL_Event sdl{};
    sdl.motion.type = SDL_EVENT_MOUSE_MOTION;
    sdl.motion.windowID = event.window.value;
    sdl.motion.x = event.pointer.x / pixelsPerPoint;
    sdl.motion.y = event.pointer.y / pixelsPerPoint;
    sdl.motion.xrel = event.motion.x / pixelsPerPoint;
    sdl.motion.yrel = event.motion.y / pixelsPerPoint;
    return sdl;
}

[[nodiscard]] SDL_Event SdlWheel(const Event& event) noexcept {
    const float pixelsPerPoint = PixelsPerPoint(event.window.value);
    SDL_Event sdl{};
    sdl.wheel.type = SDL_EVENT_MOUSE_WHEEL;
    sdl.wheel.windowID = event.window.value;
    sdl.wheel.x = event.wheel.x;
    sdl.wheel.y = event.wheel.y;
    sdl.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    sdl.wheel.mouse_x = event.pointer.x / pixelsPerPoint;
    sdl.wheel.mouse_y = event.pointer.y / pixelsPerPoint;
    return sdl;
}

} // namespace

std::optional<Event> TranslateInput(const SDL_Event& event) noexcept {
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
    case SDL_EVENT_KEY_UP:
        return TranslateKey(event.key);
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
        return TranslateButton(event.button);
    case SDL_EVENT_MOUSE_MOTION:
        return TranslateMotion(event.motion);
    case SDL_EVENT_MOUSE_WHEEL:
        return TranslateWheel(event.wheel);
    default:
        return std::nullopt;
    }
}

core::Result<SDL_Event> ToSdlInput(const Event& event) {
    if (auto numbers = CheckNumbers(event); !numbers) {
        return tl::unexpected(numbers.error());
    }
    switch (event.kind) {
    case EventKind::KeyPressed:
    case EventKind::KeyReleased:
        return SdlKey(event);
    case EventKind::MouseButtonPressed:
    case EventKind::MouseButtonReleased:
        return SdlButtonEvent(event);
    case EventKind::PointerMoved:
        return SdlMotion(event);
    case EventKind::WheelTurned:
        return SdlWheel(event);
    case EventKind::QuitRequested:
    case EventKind::WindowResized:
    case EventKind::WindowMinimized:
    case EventKind::WindowRestored:
    case EventKind::WindowCloseRequested:
    // The typed text goes by SendSyntheticText, with a copy of the text that the event of SDL points to.
    case EventKind::TextTyped:
        break;
    }
    return core::MakeError(
        "only a key, a button, a move of the pointer or a turn of the wheel can be a synthetic "
        "input");
}

} // namespace nexum::platform
