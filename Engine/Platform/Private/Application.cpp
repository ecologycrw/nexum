#include "Nexum/Platform/Application.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <SDL3/SDL.h>
// Only the declarations of SDL_RunApp and SDL_EnterAppMainCallbacks: the main function is the program's own.
// SDL_MAIN_NOIMPL comes from Engine/Platform/CMakeLists.txt.
#include <SDL3/SDL_main.h>

#include "InputTranslation.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Utf8.hpp"
#include "TypedTextPieces.hpp"

namespace nexum::platform {

namespace {

constexpr debug::LogCategory kPlatform{"platform"};

// What RunApplication hands to the callbacks of SDL, which take only plain functions. It lives on the stack
// of RunApplication, and only while it runs.
struct Launch {
    const ApplicationFactory* factory = nullptr;
    debug::Logger* log = nullptr;
    std::unique_ptr<Application> application;
    // The synthetic texts on their way, in the order they were sent. The event of SDL holds only a pointer to
    // its text, which lives here until the event arrives. A deque keeps each text in its place when one is
    // added at the end or taken from the start.
    std::deque<std::string> syntheticTexts;
};

// The one mutable global of the platform: SDL_RunApp calls MainFunction with only argc and argv, so the
// launch can reach InitCallback through nothing else. RunApplication sets it, clears it and refuses a second
// run.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
Launch* currentLaunch = nullptr;

[[nodiscard]] SDL_AppResult ToSdl(AppStatus status) noexcept {
    switch (status) {
    case AppStatus::Continue:
        return SDL_APP_CONTINUE;
    case AppStatus::Success:
        return SDL_APP_SUCCESS;
    case AppStatus::Failure:
        return SDL_APP_FAILURE;
    }
    return SDL_APP_FAILURE;
}

[[nodiscard]] std::uint32_t ToUnsigned(Sint32 value) noexcept {
    return value > 0 ? static_cast<std::uint32_t>(value) : 0;
}

[[nodiscard]] Event WindowEvent(EventKind kind, const SDL_WindowEvent& window) noexcept {
    Event event;
    event.kind = kind;
    event.window = WindowId{.value = window.windowID};
    return event;
}

// The events the program learns about: the window, the keys and the mouse (InputTranslation.hpp). The typed
// text comes by DeliverText, and the others are ignored until a slice needs them (the composition of the
// text, the touch...). SDL sends WINDOW_RESIZED in points and WINDOW_PIXEL_SIZE_CHANGED in pixels; the GPU
// draws pixels, and the pixel size also changes when the window moves to a screen of another density.
[[nodiscard]] std::optional<Event> Translate(const SDL_Event& event) noexcept {
    switch (event.type) {
    case SDL_EVENT_QUIT: {
        Event quit;
        quit.kind = EventKind::QuitRequested;
        return quit;
    }
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: {
        Event resized = WindowEvent(EventKind::WindowResized, event.window);
        resized.size =
            PixelSize{.width = ToUnsigned(event.window.data1), .height = ToUnsigned(event.window.data2)};
        return resized;
    }
    case SDL_EVENT_WINDOW_MINIMIZED:
        return WindowEvent(EventKind::WindowMinimized, event.window);
    case SDL_EVENT_WINDOW_RESTORED:
        return WindowEvent(EventKind::WindowRestored, event.window);
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        return WindowEvent(EventKind::WindowCloseRequested, event.window);
    default:
        return TranslateInput(event);
    }
}

// Whether a window of the program takes text now (Window::StartTextInput).
[[nodiscard]] bool TakesText(SDL_WindowID id) noexcept {
    SDL_Window* const window = SDL_GetWindowFromID(id);
    return window != nullptr && SDL_TextInputActive(window);
}

// The typed text, in TextTyped events of whole characters, while its window takes text: SDL may still hold a
// text typed before the window stopped. A text that is not UTF-8 is left out, with a warning (INV-12).
[[nodiscard]] AppStatus DeliverText(const SDL_TextInputEvent& typed) {
    if (typed.text == nullptr || !TakesText(typed.windowID)) {
        return AppStatus::Continue;
    }
    std::string_view rest(typed.text);
    if (const std::optional<std::size_t> fault = core::FindNotUtf8(rest)) {
        currentLaunch->log->Warning(kPlatform, "a typed text that is not UTF-8 at its byte " +
                                                   std::to_string(*fault) + " was left out");
        return AppStatus::Continue;
    }
    Event event;
    event.kind = EventKind::TextTyped;
    event.window = WindowId{.value = typed.windowID};
    while (!rest.empty()) {
        event.text = FirstTypedPiece(rest);
        // A character of UTF-8 has at most 4 bytes, so a piece of a text in UTF-8 is never empty.
        NEXUM_ASSERT(event.text.size > 0);
        rest.remove_prefix(event.text.size);
        if (const AppStatus status = currentLaunch->application->OnEvent(event);
            status != AppStatus::Continue) {
            return status;
        }
    }
    return AppStatus::Continue;
}

// Takes the synthetic text of an event that arrived out of the texts on their way. SDL delivers its events in
// order, so the texts sent before it are gone too, in the rare case that their events never arrived.
void ForgetSyntheticText(const char* arrived) {
    std::deque<std::string>& texts = currentLaunch->syntheticTexts;
    const auto found =
        std::ranges::find_if(texts, [arrived](const std::string& text) { return text.c_str() == arrived; });
    if (found != texts.end()) {
        texts.erase(texts.begin(), std::next(found));
    }
}

[[nodiscard]] core::Result<void> CheckSyntheticText(std::string_view text) {
    if (text.empty()) {
        return core::MakeError("a synthetic text cannot be empty");
    }
    if (text.find('\0') != std::string_view::npos) {
        return core::MakeError("a synthetic text cannot have a null byte");
    }
    if (const std::optional<std::size_t> fault = core::FindNotUtf8(text)) {
        return core::MakeError("a synthetic text is not UTF-8 at its byte " + std::to_string(*fault));
    }
    return {};
}

SDL_AppResult SDLCALL InitCallback(void** appState, int argc, char* argv[]) {
    *appState = nullptr;
    const std::span<char*> given(argv, static_cast<std::size_t>(argc > 0 ? argc : 0));
    const std::vector<std::string_view> arguments(given.begin(), given.end());

    auto created = (*currentLaunch->factory)(arguments);
    if (!created) {
        currentLaunch->log->Error(kPlatform, "the program could not start: " + created.error().message);
        return SDL_APP_FAILURE;
    }
    if (!*created) {
        currentLaunch->log->Error(kPlatform, "the program could not start: the factory gave no program");
        return SDL_APP_FAILURE;
    }
    currentLaunch->application = std::move(*created);
    return SDL_APP_CONTINUE;
}

SDL_AppResult SDLCALL IterateCallback(void* /*appState*/) {
    return ToSdl(currentLaunch->application->Iterate());
}

SDL_AppResult SDLCALL EventCallback(void* /*appState*/, SDL_Event* event) {
    if (event->type == SDL_EVENT_TEXT_INPUT) {
        const AppStatus status = DeliverText(event->text);
        ForgetSyntheticText(event->text.text);
        return ToSdl(status);
    }
    const std::optional<Event> translated = Translate(*event);
    if (!translated) {
        return SDL_APP_CONTINUE;
    }
    return ToSdl(currentLaunch->application->OnEvent(*translated));
}

// SDL calls it once at the end, also when the program could not start. Right after it, SDL stops itself.
void SDLCALL QuitCallback(void* /*appState*/, SDL_AppResult /*result*/) {
    currentLaunch->application.reset();
}

int SDLCALL MainFunction(int argc, char* argv[]) {
    return SDL_EnterAppMainCallbacks(argc, argv, InitCallback, IterateCallback, EventCallback, QuitCallback);
}

} // namespace

int RunApplication(int argc, char* argv[], const ApplicationFactory& factory, debug::Logger& log) {
    if (currentLaunch != nullptr) {
        log.Error(kPlatform, "a program is already running: only one runs at a time");
        return 1;
    }
    Launch launch{.factory = &factory, .log = &log, .application = nullptr, .syntheticTexts = {}};
    currentLaunch = &launch;
    // SDL_RunApp does what the main function of SDL would do before the callbacks on each system.
    const int exitCode = SDL_RunApp(argc, argv, MainFunction, nullptr);
    currentLaunch = nullptr;
    return exitCode;
}

core::Result<void> RequestQuit() {
    SDL_Event event{};
    event.quit.type = SDL_EVENT_QUIT;
    if (!SDL_PushEvent(&event)) {
        return core::MakeError(std::string("could not ask the program to end: ") + SDL_GetError());
    }
    return {};
}

core::Result<void> SendSyntheticInput(const Event& event) {
    auto sdl = ToSdlInput(event);
    if (!sdl) {
        return tl::unexpected(sdl.error());
    }
    if (!SDL_PushEvent(&*sdl)) {
        return core::MakeError(std::string("could not send the synthetic input: ") + SDL_GetError());
    }
    return {};
}

// The event of SDL points to a copy of the text, kept by the running program until the event arrives
// (EventCallback).
core::Result<void> SendSyntheticText(WindowId window, std::string_view text) {
    if (auto valid = CheckSyntheticText(text); !valid) {
        return valid;
    }
    if (currentLaunch == nullptr) {
        return core::MakeError("a synthetic text needs a running program");
    }
    if (!TakesText(window.value)) {
        return core::MakeError("the window " + std::to_string(window.value) + " does not take text now");
    }
    std::deque<std::string>& texts = currentLaunch->syntheticTexts;
    texts.emplace_back(text);
    SDL_Event event{};
    event.text.type = SDL_EVENT_TEXT_INPUT;
    event.text.windowID = window.value;
    event.text.text = texts.back().c_str();
    if (!SDL_PushEvent(&event)) {
        texts.pop_back();
        return core::MakeError(std::string("could not send the synthetic text: ") + SDL_GetError());
    }
    return {};
}

} // namespace nexum::platform
