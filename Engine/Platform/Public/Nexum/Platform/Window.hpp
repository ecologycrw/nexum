#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/VideoSystem.hpp"

namespace nexum::platform {

struct WindowOptions {
    std::string title;
    // The size of the drawing area, in points. On a high density screen it holds more pixels.
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // Opens the window without showing it: nothing of it appears on the screen until Show, so the program can
    // get ready before anyone sees the window.
    // Not every GPU backend draws into a hidden window: with Vulkan on Windows, SDL skips the frames until
    // the window is shown.
    bool hidden = false;
};

struct PixelSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const PixelSize&, const PixelSize&) = default;
};

// Which window an event is about. The empty id belongs to no window.
struct WindowId {
    std::uint32_t value = 0;

    friend bool operator==(const WindowId&, const WindowId&) = default;
};

// The window as the operating system layer knows it. Only Engine/Render looks inside it (INV-10).
struct NativeWindow {
    void* handle = nullptr;
};

// A window on the screen. It must be destroyed after everything drawn in it and before its video system.
class Window {
public:
    // The largest side accepted, in points.
    static constexpr std::uint32_t kMaxSide = 16384;

    [[nodiscard]] static core::Result<Window> Open(const VideoSystem& video, const WindowOptions& options);

    Window(Window&& other) noexcept;
    Window& operator=(Window&& other) noexcept;
    Window(const Window&) = delete;
    Window& operator=(const Window&) = delete;
    ~Window();

    // The size of the drawing area in pixels, which is what the GPU draws.
    [[nodiscard]] PixelSize SizeInPixels() const;

    [[nodiscard]] WindowId Id() const noexcept;

    // Whether the window shows its drawing on the screen: false while it is minimized, hidden or covered by
    // other windows, as the system last told SDL. Not every system says when a window is covered.
    [[nodiscard]] bool IsVisible() const noexcept;

    // Shows a window opened hidden. Showing a window that is already shown changes nothing.
    [[nodiscard]] core::Result<void> Show();

    // The title of the window, in UTF-8, until the next SetTitle.
    [[nodiscard]] std::string_view Title() const noexcept;

    // Gives the window a new title, in UTF-8. SDL keeps a copy of it, and so asks for memory: the title the
    // window already has is not given again, and that call never asks for memory. A title with a null byte is
    // refused, because the system would cut it there.
    [[nodiscard]] core::Result<void> SetTitle(std::string_view title);

    // Asks for a new size of the drawing area, in points, with the limits of Open. The window may take a few
    // frames to change; the program learns the new size from the WindowResized event
    // (Nexum/Platform/Application.hpp).
    [[nodiscard]] core::Result<void> Resize(std::uint32_t width, std::uint32_t height);

    // Asks to close the window, as its close button does: the program receives WindowCloseRequested between
    // two frames and decides what to do.
    [[nodiscard]] core::Result<void> RequestClose() const;

    // Starts taking text: the text typed in the window comes in TextTyped events
    // (Nexum/Platform/Application.hpp) until StopTextInput. A window opens without taking text. On some
    // systems this also starts the composition of a language such as Korean, which may keep some keys from
    // arriving, so a program takes text only while a field of text waits for it. Starting a window that
    // already takes text changes nothing.
    [[nodiscard]] core::Result<void> StartTextInput();

    // Stops taking text. A text typed before and still on its way is left out too. Stopping a window that
    // does not take text changes nothing.
    [[nodiscard]] core::Result<void> StopTextInput();

    // Whether the window takes text now.
    [[nodiscard]] bool IsTakingText() const noexcept;

    [[nodiscard]] NativeWindow Native() const noexcept;

private:
    struct State;

    explicit Window(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::platform
