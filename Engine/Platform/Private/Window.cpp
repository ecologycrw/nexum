#include "Nexum/Platform/Window.hpp"

#include <limits>
#include <string>
#include <string_view>
#include <utility>

#include <SDL3/SDL.h>

namespace nexum::platform {

namespace {

struct DestroyWindow {
    void operator()(SDL_Window* window) const noexcept { SDL_DestroyWindow(window); }
};

[[nodiscard]] core::Result<void> CheckSize(std::uint32_t width, std::uint32_t height) {
    if (width == 0 || height == 0 || width > Window::kMaxSide || height > Window::kMaxSide) {
        return core::MakeError("a window must be between 1 and " + std::to_string(Window::kMaxSide) +
                               " points on each side, not " + std::to_string(width) + "x" +
                               std::to_string(height));
    }
    return {};
}

[[nodiscard]] std::uint32_t ToUnsigned(int value) noexcept {
    return value > 0 ? static_cast<std::uint32_t>(value) : 0;
}

static_assert(Window::kMaxSide <= static_cast<std::uint32_t>(std::numeric_limits<int>::max()));

} // namespace

struct Window::State {
    std::unique_ptr<SDL_Window, DestroyWindow> window;
    // The last title given, with its null byte.
    std::string title;
};

// The video system is not used directly: asking for it proves that it is running.
core::Result<Window> Window::Open(const VideoSystem& /*video*/, const WindowOptions& options) {
    if (auto valid = CheckSize(options.width, options.height); !valid) {
        return tl::unexpected(valid.error());
    }
    SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
    if (options.hidden) {
        flags |= SDL_WINDOW_HIDDEN;
    }
    auto state = std::make_unique<State>();
    state->window.reset(SDL_CreateWindow(options.title.c_str(), static_cast<int>(options.width),
                                         static_cast<int>(options.height), flags));
    if (!state->window) {
        return core::MakeError(std::string("could not open the window: ") + SDL_GetError());
    }
    return Window(std::move(state));
}

Window::Window(std::unique_ptr<State> state) noexcept : m_state(std::move(state)) {}

Window::Window(Window&& other) noexcept = default;

Window& Window::operator=(Window&& other) noexcept = default;

Window::~Window() = default;

PixelSize Window::SizeInPixels() const {
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSizeInPixels(m_state->window.get(), &width, &height)) {
        return PixelSize{};
    }
    return PixelSize{.width = ToUnsigned(width), .height = ToUnsigned(height)};
}

WindowId Window::Id() const noexcept {
    return WindowId{.value = SDL_GetWindowID(m_state->window.get())};
}

bool Window::IsVisible() const noexcept {
    constexpr SDL_WindowFlags kUnseen = SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN | SDL_WINDOW_OCCLUDED;
    return (SDL_GetWindowFlags(m_state->window.get()) & kUnseen) == 0;
}

// SDL clears its hidden mark before it returns, so IsVisible answers at once.
core::Result<void> Window::Show() {
    if (!SDL_ShowWindow(m_state->window.get())) {
        return core::MakeError(std::string("could not show the window: ") + SDL_GetError());
    }
    return {};
}

std::string_view Window::Title() const noexcept {
    const char* const title = SDL_GetWindowTitle(m_state->window.get());
    return title == nullptr ? std::string_view{} : std::string_view(title);
}

core::Result<void> Window::SetTitle(std::string_view title) {
    if (title.find('\0') != std::string_view::npos) {
        return core::MakeError("a window title cannot have a null byte");
    }
    if (title == Title()) {
        return {};
    }
    // SDL reads the title up to its null byte, which the view may not have: the copy gives it one, and keeps
    // the room of the longest title so far.
    m_state->title.assign(title);
    if (!SDL_SetWindowTitle(m_state->window.get(), m_state->title.c_str())) {
        return core::MakeError(std::string("could not change the title of the window: ") + SDL_GetError());
    }
    return {};
}

core::Result<void> Window::Resize(std::uint32_t width, std::uint32_t height) {
    if (auto valid = CheckSize(width, height); !valid) {
        return valid;
    }
    if (!SDL_SetWindowSize(m_state->window.get(), static_cast<int>(width), static_cast<int>(height))) {
        return core::MakeError(std::string("could not resize the window: ") + SDL_GetError());
    }
    return {};
}

// The same event the system sends when the close button is pressed. SDL fills in the time of the event.
core::Result<void> Window::RequestClose() const {
    SDL_Event event{};
    event.window.type = SDL_EVENT_WINDOW_CLOSE_REQUESTED;
    event.window.windowID = SDL_GetWindowID(m_state->window.get());
    if (!SDL_PushEvent(&event)) {
        return core::MakeError(std::string("could not ask to close the window: ") + SDL_GetError());
    }
    return {};
}

core::Result<void> Window::StartTextInput() {
    if (!SDL_StartTextInput(m_state->window.get())) {
        return core::MakeError(std::string("could not start the text input of the window: ") +
                               SDL_GetError());
    }
    return {};
}

// SDL leaves out a text still on its way after this: the translation of the events asks it whether the window
// takes text when the text arrives (Private/Application.cpp).
core::Result<void> Window::StopTextInput() {
    if (!SDL_StopTextInput(m_state->window.get())) {
        return core::MakeError(std::string("could not stop the text input of the window: ") + SDL_GetError());
    }
    return {};
}

bool Window::IsTakingText() const noexcept {
    return SDL_TextInputActive(m_state->window.get());
}

NativeWindow Window::Native() const noexcept {
    return NativeWindow{.handle = m_state->window.get()};
}

} // namespace nexum::platform
