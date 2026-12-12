#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <string_view>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"

namespace nexum::platform {

// What the program answers after each frame and each event: keep going, or end the process.
enum class AppStatus : std::uint8_t { Continue, Success, Failure };

enum class EventKind : std::uint8_t {
    // The system asks the program to end: Ctrl+C in the terminal, logging out, or RequestQuit.
    QuitRequested,
    // The drawing area of a window changed its size in pixels, which `Event::size` holds.
    WindowResized,
    WindowMinimized,
    // The window is back to its normal size, after being minimized or maximized.
    WindowRestored,
    // The user asked to close a window, for example with its close button, or the program called
    // Window::RequestClose.
    WindowCloseRequested,
    // A key went down, in `key`. While it is held, the system sends it again with `repeated`.
    KeyPressed,
    // A key went up, in `key`.
    KeyReleased,
    // A button of the mouse went down, in `button`, with the pointer at `pointer`.
    MouseButtonPressed,
    // A button of the mouse went up, in `button`, with the pointer at `pointer`.
    MouseButtonReleased,
    // The pointer moved to `pointer`, by `motion`.
    PointerMoved,
    // The wheel of the mouse turned by `wheel`, with the pointer at `pointer`.
    WheelTurned,
    // Text was typed in `window`, in UTF-8, in `text`. It comes only while the window takes text
    // (Window::StartTextInput), apart from the keys that typed it. A text longer than TypedText::kCapacity
    // comes in several events, in order, each with whole characters.
    TextTyped,
};

// Something the system tells the program between two frames. Each kind uses only the fields its comment
// names; the others keep their first values.
struct Event {
    EventKind kind = EventKind::QuitRequested;
    // The window of a window event, the window with the keyboard for a key, and the window under the pointer
    // for the mouse; empty for QuitRequested, and empty when no window of the program has the keyboard or the
    // pointer. It may be a window the program already destroyed.
    WindowId window;
    // The new size of the drawing area, in pixels, for WindowResized.
    PixelSize size;
    // The key, by its place on the keyboard.
    Key key = Key::Unknown;
    // Whether the system sent the key again because it is held.
    bool repeated = false;
    MouseButton button = MouseButton::Left;
    // Where the pointer is, in pixels of the drawing area of `window`, from its top-left corner: x to the
    // right and y down. While a button is held, the pointer may be outside the window, and the numbers
    // outside the drawing area.
    core::Vec2 pointer{0.0F, 0.0F};
    // How far the pointer moved since the event before, in pixels, with the same axes.
    core::Vec2 motion{0.0F, 0.0F};
    // How far the wheel turned, as the system gives it: y away from the user and x to the right, about 1 for
    // each step of a wheel with steps. A system set to natural scrolling gives it the other way.
    core::Vec2 wheel{0.0F, 0.0F};
    // The typed text of TextTyped.
    TypedText text;
};

// The program as the platform runs it: one call per frame and one per event, always on the thread that called
// RunApplication. The program is destroyed when it ends, before the platform stops.
class Application {
public:
    Application() = default;
    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;
    Application(Application&&) = delete;
    Application& operator=(Application&&) = delete;
    virtual ~Application() = default;

    // One frame. The platform calls it again and again while it returns Continue.
    [[nodiscard]] virtual AppStatus Iterate() = 0;

    // One event. The events that arrived since the previous frame come before the next frame.
    [[nodiscard]] virtual AppStatus OnEvent(const Event& event) = 0;
};

// Creates the program, inside the platform, from the arguments of the command line. The first argument is the
// name of the program.
using ApplicationFactory =
    std::function<core::Result<std::unique_ptr<Application>>(std::span<const std::string_view> arguments)>;

// Runs a program through the main callbacks of SDL (plan of slice 0, item 5) and returns the exit code of the
// process: 0 when the program ends with Success, 1 when it ends with Failure. When the program cannot be
// created, the error goes to `log` and the exit code is 1. Only one program runs at a time: a call while
// another program runs writes an error and returns 1 at once. On Windows, the arguments come in the code page
// of the system, as main receives them (docs/TECH_DEBT.md, TD-0013).
[[nodiscard]] int RunApplication(int argc, char* argv[], const ApplicationFactory& factory,
                                 debug::Logger& log);

// Asks the running program to end: it receives QuitRequested between two frames and decides what to do.
[[nodiscard]] core::Result<void> RequestQuit();

// Sends a key, a button, a move of the pointer or a turn of the wheel to the running program as if the system
// had sent it: it arrives between two frames, through the same translation as the input of the system. It is
// how the tests check the input without a person at the keyboard (IV.1 of the reference spec). The other
// kinds of event, Key::Unknown, a key or a button that the lists do not have (Nexum/Platform/Input.hpp), and
// a pointer, a motion or a wheel that is not a finite number are refused. Typed text goes by
// SendSyntheticText.
[[nodiscard]] core::Result<void> SendSyntheticInput(const Event& event);

// Sends text to the running program as if the system had typed it in `window`: it arrives between two frames,
// through the same path as the text of the system, in TextTyped events of whole characters, and only if the
// window still takes text then. Only on the thread of the program, while it runs. A text that is empty, has a
// null byte (the system never sends one) or is not UTF-8 is refused, and so is a window that does not take
// text now.
[[nodiscard]] core::Result<void> SendSyntheticText(WindowId window, std::string_view text);

} // namespace nexum::platform
