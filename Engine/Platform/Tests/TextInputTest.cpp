#include <doctest/doctest.h>

#include <functional>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

using nexum::core::Result;
using nexum::debug::Logger;
using nexum::platform::Application;
using nexum::platform::AppStatus;
using nexum::platform::Event;
using nexum::platform::EventKind;
using nexum::platform::Key;
using nexum::platform::RunApplication;
using nexum::platform::SendSyntheticInput;
using nexum::platform::SendSyntheticText;
using nexum::platform::TypedText;
using nexum::platform::VideoSystem;
using nexum::platform::Window;
using nexum::platform::WindowId;
using nexum::platform::WindowOptions;
using nexum::test_support::MemoryLogSink;

namespace {

// The longest wait for the input that the program sent itself, in frames.
constexpr int kMaxWaitingFrames = 500;

// The key that a program sends itself after its texts: the events of the program arrive in the order they
// were sent, so when the key is back, every text sent before it has arrived or never will.
constexpr Key kLastKey = Key::F12;

// Some characters of 2, 3 and 4 bytes in UTF-8, apart, so that no hexadecimal escape takes a letter after it.
const std::string kSmallEAcute = "\xC3\xA9";
const std::string kHangulHan = "\xED\x95\x9C";
const std::string kGrinningFace = "\xF0\x9F\x98\x80";

// What a program received: each typed text, as it came, and the window it came for.
struct Typed {
    std::vector<std::string> pieces;
    std::vector<WindowId> windows;
};

// What the program does to its window on the first frame, before it sends itself the last key.
using Script = std::function<Result<void>(Window& window)>;

// Opens a hidden window and, on the first frame, runs its script on it and sends itself the last key. It ends
// with success when the last key is back, and with a failure when the script fails or the key never arrives.
class TextInputApp final : public Application {
public:
    TextInputApp(VideoSystem video, Window window, Script script, Typed& typed)
        : m_video(std::move(video)), m_window(std::move(window)), m_script(std::move(script)),
          m_typed(typed) {}

    AppStatus Iterate() override {
        ++m_frames;
        if (m_frames == 1) {
            if (const Result<void> done = m_script(m_window); !done) {
                MESSAGE(done.error().message);
                return AppStatus::Failure;
            }
            Event last;
            last.kind = EventKind::KeyPressed;
            last.window = m_window.Id();
            last.key = kLastKey;
            if (const Result<void> sent = SendSyntheticInput(last); !sent) {
                MESSAGE(sent.error().message);
                return AppStatus::Failure;
            }
        }
        return m_frames > kMaxWaitingFrames ? AppStatus::Failure : AppStatus::Continue;
    }

    AppStatus OnEvent(const Event& event) override {
        if (event.kind == EventKind::TextTyped) {
            m_typed.pieces.emplace_back(event.text.View());
            m_typed.windows.push_back(event.window);
        }
        if (event.kind == EventKind::KeyPressed && event.key == kLastKey && event.window == m_window.Id()) {
            return AppStatus::Success;
        }
        return AppStatus::Continue;
    }

private:
    VideoSystem m_video;
    Window m_window;
    Script m_script;
    Typed& m_typed;
    int m_frames = 0;
};

// Runs a program with a hidden window and `script`, and gives what it typed and the id of its window.
std::pair<Typed, WindowId> RunScript(Script script) {
    MemoryLogSink sink;
    Logger log{sink};
    Typed typed;
    WindowId opened;
    std::string name = "nexum_platform_tests";
    std::vector<char*> arguments{name.data(), nullptr};
    const int exitCode = RunApplication(
        1, arguments.data(),
        [&](std::span<const std::string_view> /*arguments*/) -> Result<std::unique_ptr<Application>> {
            auto video = VideoSystem::Start();
            if (!video) {
                return tl::unexpected(video.error());
            }
            auto window = Window::Open(
                *video,
                WindowOptions{.title = "Nexum text test", .width = 320, .height = 240, .hidden = true});
            if (!window) {
                return tl::unexpected(window.error());
            }
            opened = window->Id();
            return std::make_unique<TextInputApp>(std::move(*video), std::move(*window), std::move(script),
                                                  typed);
        },
        log);
    for (const auto& entry : sink.Entries()) {
        MESSAGE(entry.message);
    }
    CHECK(exitCode == 0);
    return {std::move(typed), opened};
}

void CheckRefused(const Result<void>& sent, std::string_view reason) {
    REQUIRE_FALSE(sent.has_value());
    CHECK(sent.error().message == reason);
}

// Sends each text to the window, which takes text.
Script SendEach(std::vector<std::string> texts) {
    return [pieces = std::move(texts)](Window& window) -> Result<void> {
        if (auto started = window.StartTextInput(); !started) {
            return started;
        }
        for (const std::string& text : pieces) {
            if (auto sent = SendSyntheticText(window.Id(), text); !sent) {
                return sent;
            }
        }
        return {};
    };
}

[[nodiscard]] std::string Repeated(std::string_view piece, int times) {
    std::string text;
    for (int count = 0; count < times; ++count) {
        text += piece;
    }
    return text;
}

} // namespace

TEST_CASE("[0005-CA-04] the typed text reaches the program in UTF-8 while its window takes text") {
    const std::string text = "busca " + kSmallEAcute + " " + kHangulHan + " " + kGrinningFace;
    const auto [typed, window] = RunScript(SendEach({text, "x"}));

    CHECK(typed.pieces == std::vector<std::string>{text, "x"});
    CHECK(typed.windows == std::vector<WindowId>{window, window});
}

TEST_CASE("[0005-CA-04] a window takes text only between its start and its stop") {
    std::vector<bool> taking;
    const auto [typed, window] = RunScript([&taking](Window& opened) -> Result<void> {
        taking.push_back(opened.IsTakingText());
        CheckRefused(SendSyntheticText(opened.Id(), "before"),
                     "the window " + std::to_string(opened.Id().value) + " does not take text now");
        if (auto started = opened.StartTextInput(); !started) {
            return started;
        }
        // Starting again changes nothing.
        if (auto again = opened.StartTextInput(); !again) {
            return again;
        }
        taking.push_back(opened.IsTakingText());
        // Sent while the window takes text, but it stops before the text arrives: the text is left out.
        if (auto sent = SendSyntheticText(opened.Id(), "on the way"); !sent) {
            return sent;
        }
        if (auto stopped = opened.StopTextInput(); !stopped) {
            return stopped;
        }
        taking.push_back(opened.IsTakingText());
        CheckRefused(SendSyntheticText(opened.Id(), "after"),
                     "the window " + std::to_string(opened.Id().value) + " does not take text now");
        // Stopping again changes nothing.
        return opened.StopTextInput();
    });

    CHECK(taking == std::vector<bool>{false, true, false});
    CHECK(typed.pieces.empty());
}

TEST_CASE("[0005-CA-04] a text longer than an event comes in several events, cut only between characters") {
    static_assert(TypedText::kCapacity == 32);
    // 33 bytes: a cut after 32 bytes would split the last letter in two.
    const std::string accents = "a" + Repeated(kSmallEAcute, 16);
    // 35 bytes: the character of 4 bytes would cross the end of the first event.
    const std::string face = Repeated("x", 30) + kGrinningFace + "y";
    // Exactly 32 bytes: one event.
    const std::string exact = Repeated(kHangulHan, 10) + "ab";
    // 100 bytes of ASCII.
    const std::string longText = Repeated("z", 100);

    const auto [typed, window] = RunScript(SendEach({accents, face, exact, longText}));

    const std::vector<std::string> expected{
        "a" + Repeated(kSmallEAcute, 15),
        kSmallEAcute,
        Repeated("x", 30),
        kGrinningFace + "y",
        exact,
        Repeated("z", 32),
        Repeated("z", 32),
        Repeated("z", 32),
        Repeated("z", 4),
    };
    CHECK(typed.pieces == expected);
    CHECK(typed.windows == std::vector<WindowId>(expected.size(), window));
}

TEST_CASE("[0005-CA-04] a synthetic text that is empty, has a null byte or is not UTF-8 is refused") {
    const WindowId window{.value = 1};
    CheckRefused(SendSyntheticText(window, ""), "a synthetic text cannot be empty");
    CheckRefused(SendSyntheticText(window, std::string_view("a\0b", 3)),
                 "a synthetic text cannot have a null byte");

    // A byte that starts no character.
    CheckRefused(SendSyntheticText(window, "ab\xFF"), "a synthetic text is not UTF-8 at its byte 2");
    CheckRefused(SendSyntheticText(window, "\xF8\x88\x80\x80\x80"),
                 "a synthetic text is not UTF-8 at its byte 0");
    // A byte that only continues a character, after a whole one.
    CheckRefused(SendSyntheticText(window, kSmallEAcute + "\x80"),
                 "a synthetic text is not UTF-8 at its byte 2");
    // A character that the text cuts.
    CheckRefused(SendSyntheticText(window, "ok" + kHangulHan.substr(0, 2)),
                 "a synthetic text is not UTF-8 at its byte 2");
    // A longer form of a shorter character ("/" in 2 bytes), a surrogate of UTF-16 (U+D800), and a number
    // past U+10FFFF, which RFC 3629 keeps out of UTF-8.
    CheckRefused(SendSyntheticText(window, "\xC0\xAF"), "a synthetic text is not UTF-8 at its byte 0");
    CheckRefused(SendSyntheticText(window, "x\xED\xA0\x80"), "a synthetic text is not UTF-8 at its byte 1");
    CheckRefused(SendSyntheticText(window, "\xF4\x90\x80\x80"),
                 "a synthetic text is not UTF-8 at its byte 0");

    // A text in UTF-8 still needs a running program.
    CheckRefused(SendSyntheticText(window, kHangulHan), "a synthetic text needs a running program");

    // The typed text never goes by SendSyntheticInput.
    Event typed;
    typed.kind = EventKind::TextTyped;
    CheckRefused(
        SendSyntheticInput(typed),
        "only a key, a button, a move of the pointer or a turn of the wheel can be a synthetic input");
}
