#include <doctest/doctest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

using nexum::core::Result;
using nexum::core::Vec2;
using nexum::debug::Logger;
using nexum::platform::Application;
using nexum::platform::AppStatus;
using nexum::platform::Event;
using nexum::platform::EventKind;
using nexum::platform::Key;
using nexum::platform::MouseButton;
using nexum::platform::RunApplication;
using nexum::platform::SendSyntheticInput;
using nexum::platform::WindowId;
using nexum::test_support::MemoryLogSink;

namespace {

// The longest wait for the input that the program sent itself, in frames.
constexpr int kMaxWaitingFrames = 500;

[[nodiscard]] bool IsInput(EventKind kind) noexcept {
    switch (kind) {
    case EventKind::KeyPressed:
    case EventKind::KeyReleased:
    case EventKind::MouseButtonPressed:
    case EventKind::MouseButtonReleased:
    case EventKind::PointerMoved:
    case EventKind::WheelTurned:
    case EventKind::TextTyped:
        return true;
    case EventKind::QuitRequested:
    case EventKind::WindowResized:
    case EventKind::WindowMinimized:
    case EventKind::WindowRestored:
    case EventKind::WindowCloseRequested:
        return false;
    }
    return false;
}

// What a program sent itself and what came back.
struct Exchange {
    std::vector<Event> sent;
    std::vector<Event> received;
};

// Whether a refused input ends the program with a failure, or is left out.
enum class Refusals : std::uint8_t { Fail, LeaveOut };

// Tries to send each of its inputs on the first frame, without any window, so no input of the system reaches
// it. It ends with success when the input it sent is back, and with a failure when the input never arrives
// or, with Refusals::Fail, when an input is refused.
class SyntheticInputApp final : public Application {
public:
    SyntheticInputApp(std::vector<Event> tried, Refusals refusals, Exchange& exchange)
        : m_tried(std::move(tried)), m_refusals(refusals), m_exchange(exchange) {}

    AppStatus Iterate() override {
        ++m_frames;
        if (m_frames == 1) {
            for (const Event& event : m_tried) {
                if (const Result<void> done = SendSyntheticInput(event); done) {
                    m_exchange.sent.push_back(event);
                } else if (m_refusals == Refusals::Fail) {
                    MESSAGE(done.error().message);
                    return AppStatus::Failure;
                }
            }
        }
        if (m_exchange.received.size() >= m_exchange.sent.size()) {
            return AppStatus::Success;
        }
        return m_frames > kMaxWaitingFrames ? AppStatus::Failure : AppStatus::Continue;
    }

    AppStatus OnEvent(const Event& event) override {
        if (IsInput(event.kind)) {
            m_exchange.received.push_back(event);
        }
        return AppStatus::Continue;
    }

private:
    std::vector<Event> m_tried;
    Refusals m_refusals;
    Exchange& m_exchange;
    int m_frames = 0;
};

// Runs a program that sends `tried` to itself, and gives what it sent and what it received.
Exchange SendAndReceive(const std::vector<Event>& tried, Refusals refusals = Refusals::Fail) {
    MemoryLogSink sink;
    Logger log{sink};
    Exchange exchange;
    std::string name = "nexum_platform_tests";
    std::vector<char*> arguments{name.data(), nullptr};
    const int exitCode = RunApplication(
        1, arguments.data(),
        [&](std::span<const std::string_view> /*arguments*/) -> Result<std::unique_ptr<Application>> {
            return std::make_unique<SyntheticInputApp>(tried, refusals, exchange);
        },
        log);
    for (const auto& entry : sink.Entries()) {
        MESSAGE(entry.message);
    }
    CHECK(exitCode == 0);
    return exchange;
}

Event KeyEvent(EventKind kind, Key key, bool repeated = false, WindowId window = WindowId{}) {
    Event event;
    event.kind = kind;
    event.window = window;
    event.key = key;
    event.repeated = repeated;
    return event;
}

Event ButtonEvent(EventKind kind, MouseButton button, Vec2 pointer) {
    Event event;
    event.kind = kind;
    event.button = button;
    event.pointer = pointer;
    return event;
}

Event MoveEvent(Vec2 pointer, Vec2 motion, WindowId window = WindowId{}) {
    Event event;
    event.kind = EventKind::PointerMoved;
    event.window = window;
    event.pointer = pointer;
    event.motion = motion;
    return event;
}

Event WheelEvent(Vec2 pointer, Vec2 wheel) {
    Event event;
    event.kind = EventKind::WheelTurned;
    event.pointer = pointer;
    event.wheel = wheel;
    return event;
}

// Checks every field, so a field that the translation loses or swaps shows up by its name.
void CheckSameEvents(const std::vector<Event>& actual, const std::vector<Event>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        CAPTURE(index);
        const Event& got = actual[index];
        const Event& wanted = expected[index];
        CHECK(got.kind == wanted.kind);
        CHECK(got.window == wanted.window);
        CHECK(got.key == wanted.key);
        CHECK(got.repeated == wanted.repeated);
        CHECK(got.button == wanted.button);
        CHECK(got.pointer.x == wanted.pointer.x);
        CHECK(got.pointer.y == wanted.pointer.y);
        CHECK(got.motion.x == wanted.motion.x);
        CHECK(got.motion.y == wanted.motion.y);
        CHECK(got.wheel.x == wanted.wheel.x);
        CHECK(got.wheel.y == wanted.wheel.y);
    }
}

void CheckRefused(const Event& event, std::string_view reason) {
    const Result<void> sent = SendSyntheticInput(event);
    REQUIRE_FALSE(sent.has_value());
    CHECK(sent.error().message == reason);
}

} // namespace

TEST_CASE("[0004-CA-15] the keys reach the program by their place, with the repeat and the window") {
    const WindowId window{.value = 7};
    const std::vector<Event> sent{
        KeyEvent(EventKind::KeyPressed, Key::Right),
        KeyEvent(EventKind::KeyPressed, Key::Right, true),
        KeyEvent(EventKind::KeyReleased, Key::Right),
        KeyEvent(EventKind::KeyPressed, Key::Escape, false, window),
        KeyEvent(EventKind::KeyReleased, Key::Escape, false, window),
        KeyEvent(EventKind::KeyPressed, Key::Period),
        KeyEvent(EventKind::KeyPressed, Key::KeypadPlus, true),
        KeyEvent(EventKind::KeyReleased, Key::International1),
        KeyEvent(EventKind::KeyPressed, Key::LeftShift),
    };
    CheckSameEvents(SendAndReceive(sent).received, sent);
}

TEST_CASE("[0004-CA-15] every key of the list reaches the program, and only those") {
    // The values are the usages of the keyboard page of the USB HID Usage Tables.
    CHECK(static_cast<int>(Key::A) == 0x04);
    CHECK(static_cast<int>(Key::Z) == 0x1D);
    CHECK(static_cast<int>(Key::Digit1) == 0x1E);
    CHECK(static_cast<int>(Key::Digit0) == 0x27);
    CHECK(static_cast<int>(Key::Return) == 0x28);
    CHECK(static_cast<int>(Key::Space) == 0x2C);
    CHECK(static_cast<int>(Key::F1) == 0x3A);
    CHECK(static_cast<int>(Key::F12) == 0x45);
    CHECK(static_cast<int>(Key::Right) == 0x4F);
    CHECK(static_cast<int>(Key::Up) == 0x52);
    CHECK(static_cast<int>(Key::Keypad0) == 0x62);
    CHECK(static_cast<int>(Key::International1) == 0x87);
    CHECK(static_cast<int>(Key::LeftControl) == 0xE0);
    CHECK(static_cast<int>(Key::RightSystem) == 0xE7);

    // Every value of a Key: the known keys are sent, and the others are refused.
    std::vector<Event> everyValue;
    for (std::uint32_t value = 0; value <= std::numeric_limits<std::uint8_t>::max(); ++value) {
        everyValue.push_back(KeyEvent(EventKind::KeyPressed, static_cast<Key>(value)));
    }
    const Exchange exchange = SendAndReceive(everyValue, Refusals::LeaveOut);
    // All of the list of Input.hpp: 26 letters, 10 digits, 17 keys around them, 12 F keys, 13 keys of editing
    // and moving, 17 of the keypad, 3 of the ISO, ABNT2 and JIS keyboards, and 8 modifiers.
    CHECK(exchange.sent.size() == 106);
    CheckSameEvents(exchange.received, exchange.sent);
}

TEST_CASE("[0004-CA-15] the buttons, the pointer and the wheel reach the program") {
    // Without a window, a pixel is a point: the numbers come back as they went.
    const std::vector<Event> sent{
        MoveEvent(Vec2{10.5F, 20.25F}, Vec2{3.0F, -4.0F}, WindowId{.value = 3}),
        ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Left, Vec2{10.5F, 20.25F}),
        MoveEvent(Vec2{30.0F, 40.0F}, Vec2{19.5F, 19.75F}),
        ButtonEvent(EventKind::MouseButtonReleased, MouseButton::Left, Vec2{30.0F, 40.0F}),
        ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Right, Vec2{-5.0F, 700.0F}),
        ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Middle, Vec2{1.0F, 2.0F}),
        ButtonEvent(EventKind::MouseButtonReleased, MouseButton::Back, Vec2{3.0F, 4.0F}),
        ButtonEvent(EventKind::MouseButtonPressed, MouseButton::Forward, Vec2{5.0F, 6.0F}),
        WheelEvent(Vec2{30.0F, 40.0F}, Vec2{0.0F, -2.0F}),
        WheelEvent(Vec2{31.0F, 41.0F}, Vec2{1.5F, 0.5F}),
    };
    CheckSameEvents(SendAndReceive(sent).received, sent);
}

TEST_CASE("[0004-CA-15] a synthetic input that is not a known key, button or input is refused") {
    const std::string_view notInput =
        "only a key, a button, a move of the pointer or a turn of the wheel can be a synthetic input";
    Event quit;
    quit.kind = EventKind::QuitRequested;
    CheckRefused(quit, notInput);
    Event resized;
    resized.kind = EventKind::WindowResized;
    CheckRefused(resized, notInput);

    CheckRefused(KeyEvent(EventKind::KeyPressed, Key::Unknown),
                 "a synthetic key must be one of the keys of Input.hpp, not 0");
    // 0x65 is the Application key of the USB tables, which the list does not have.
    CheckRefused(KeyEvent(EventKind::KeyReleased, static_cast<Key>(0x65)),
                 "a synthetic key must be one of the keys of Input.hpp, not 101");
    CheckRefused(ButtonEvent(EventKind::MouseButtonPressed, static_cast<MouseButton>(5), Vec2{0.0F, 0.0F}),
                 "a synthetic button must be one of the buttons of Input.hpp, not 5");

    const std::string_view notFinite =
        "a synthetic input needs finite numbers for the pointer, the motion and the wheel";
    const float infinite = std::numeric_limits<float>::infinity();
    CheckRefused(MoveEvent(Vec2{std::nanf(""), 0.0F}, Vec2{0.0F, 0.0F}), notFinite);
    CheckRefused(MoveEvent(Vec2{0.0F, 0.0F}, Vec2{0.0F, -infinite}), notFinite);
    CheckRefused(WheelEvent(Vec2{0.0F, 0.0F}, Vec2{infinite, 0.0F}), notFinite);
}
