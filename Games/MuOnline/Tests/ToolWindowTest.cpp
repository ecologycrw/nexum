// The window of the authoring tools (App/Private/ToolWindow.hpp), which every tool of MuClient uses: what it
// decides by itself, with a real window and a shell that has one panel of the test, without any tool of MU.
// It serves CA-11 and CA-12 of slice 8, whose tools open in this window. That the model viewer shows in it
// what it showed before is what the tests of MuClient check (App/CMakeLists.txt). A user folder that the
// system does not give and a minimized window have no automatic test, as before: the tests cannot cause them.
#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/App/ClientOptions.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ProcessorLine.hpp"
#include "ToolWindow.hpp"

namespace {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
namespace platform = nexum::platform;
using mu::app::ClientOptions;
using mu::app::ToolWindow;
using mu::app::ToolWindowOptions;
using mu::app::WindowAnswer;
using nexum::debug::LogLevel;
using nexum::render::FrameOutcome;
using platform::Event;
using platform::EventKind;

constexpr nexum::debug::LogCategory kToolCategory{"tool of the test"};
constexpr ToolWindowOptions kChoices{
    .width = 320, .height = 240, .meshCapacity = 1, .textureCapacity = 32, .category = kToolCategory};
constexpr nexum::time::Seconds kShellFrame{1.0 / 60.0};
// The frames in which the shell settles, and in which ImGui gives the keyboard to a field and says so.
constexpr int kSettledFrames = 3;

// A field of text, which takes the keyboard after TakeKeyboard.
class FieldPanel final : public authoring::Panel {
public:
    void Draw() override {
        if (m_takeKeyboard) {
            ImGui::SetKeyboardFocusHere();
            m_takeKeyboard = false;
        }
        ImGui::InputText("##field", m_text.data(), m_text.size());
    }

    void TakeKeyboard() noexcept { m_takeKeyboard = true; }

private:
    std::array<char, 16> m_text{};
    bool m_takeKeyboard = false;
};

struct LogOfTest {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};

    [[nodiscard]] std::size_t Lines(LogLevel level, std::string_view category, std::string_view text) const {
        std::size_t count = 0;
        for (const auto& entry : sink.Entries()) {
            if (entry.level == level && entry.category == category && entry.message == text) {
                ++count;
            }
        }
        return count;
    }
};

[[nodiscard]] ToolWindow OpenWindow(const ClientOptions& options, LogOfTest& log) {
    auto window = ToolWindow::Open(options, kChoices, log.log);
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    return std::move(*window);
}

[[nodiscard]] authoring::ToolShell MakeShell(LogOfTest& log) {
    auto shell = authoring::ToolShell::Create(
        log.log, authoring::ToolArrangement{.fileName = "tested-layout.ini", .shares = {}});
    REQUIRE_MESSAGE(shell.has_value(), (shell ? "" : shell.error().message));
    return std::move(*shell);
}

// The shell of a tool that keeps its arrangement in tested-layout.ini, with the panel of the field.
struct ToolOfTest {
    authoring::ToolShell shell;
    // The shell owns it.
    FieldPanel* field = nullptr;
    nexum::render::OverlayList overlay;

    explicit ToolOfTest(LogOfTest& log) : shell(MakeShell(log)) {
        auto panel = std::make_unique<FieldPanel>();
        field = panel.get();
        const core::Result<void> added =
            shell.AddPanel(authoring::PanelEntry{.name = "Field", .title = "Campo"}, std::move(panel));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }

    // Frames of the tools, each one followed by the window, as a program runs them.
    void Frames(ToolWindow& window, int count) {
        for (int frame = 0; frame < count; ++frame) {
            shell.BeginFrame(window.Size(), kShellFrame);
            shell.DrawTools();
            const core::Result<void> drawn = shell.EndFrame(window.Textures(), overlay);
            REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
            window.FollowTools(drawn, shell);
        }
    }
};

[[nodiscard]] Event EventOf(EventKind kind, platform::WindowId window) {
    Event event;
    event.kind = kind;
    event.window = window;
    return event;
}

[[nodiscard]] std::vector<std::string> NamesIn(const std::filesystem::path& folder) {
    std::vector<std::string> names;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        names.push_back(entry.path().filename().string());
    }
    return names;
}

} // namespace

TEST_CASE("the window of the tools opens hidden, and its first frame shows it") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    CHECK_FALSE(window.PlatformWindow().IsVisible());
    CHECK(window.PlatformWindow().Title() == "MuClient");
    CHECK(window.Size() == window.PlatformWindow().SizeInPixels());

    const nexum::render::SceneList scene;
    const nexum::render::OverlayList overlay;
    std::vector<FrameOutcome> outcomes;
    const auto draw = [&]() -> core::Result<FrameOutcome> {
        auto shown = window.Draw(scene, overlay);
        if (shown) {
            outcomes.push_back(*shown);
        }
        return shown;
    };
    const core::Result<bool> first = window.ShowFrame(draw);
    REQUIRE_MESSAGE(first.has_value(), (first ? "" : first.error().message));
    CHECK(*first);
    CHECK(window.PlatformWindow().IsVisible());
    // A backend that draws nothing into a hidden window draws the first frame again, into the shown one.
    REQUIRE_FALSE(outcomes.empty());
    CHECK(outcomes.size() == (outcomes.front() == FrameOutcome::Shown ? 1U : 2U));

    outcomes.clear();
    const core::Result<bool> second = window.ShowFrame(draw);
    REQUIRE_MESSAGE(second.has_value(), (second ? "" : second.error().message));
    CHECK(*second);
    CHECK(outcomes.size() == 1);
}

TEST_CASE("a frame that cannot be shown gives the reason, and a window off the screen gets no frame") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    int draws = 0;
    const auto refuse = [&draws]() -> core::Result<FrameOutcome> {
        ++draws;
        return core::MakeError("the test refuses it");
    };
    const core::Result<bool> first = window.ShowFrame(refuse);
    REQUIRE_FALSE(first.has_value());
    CHECK(first.error().message == "could not show the first frame: the test refuses it");
    CHECK(draws == 1);

    // The first frame that failed left the window hidden: the next one is not drawn.
    REQUIRE_FALSE(window.PlatformWindow().IsVisible());
    const core::Result<bool> hidden = window.ShowFrame(refuse);
    REQUIRE_MESSAGE(hidden.has_value(), (hidden ? "" : hidden.error().message));
    CHECK_FALSE(*hidden);
    CHECK(draws == 1);

    REQUIRE(window.PlatformWindow().Show().has_value());
    const core::Result<bool> later = window.ShowFrame(refuse);
    REQUIRE_FALSE(later.has_value());
    CHECK(later.error().message == "could not show the frame: the test refuses it");
    CHECK(draws == 2);
}

TEST_CASE("the window of the tools counts the frames until the last one that --frames asked for") {
    LogOfTest log;
    ClientOptions options;
    options.frameLimit = 3;
    ToolWindow window = OpenWindow(options, log);
    CHECK_FALSE(window.CountFrame());
    CHECK_FALSE(window.CountFrame());
    CHECK(window.CountFrame());
    window.WriteFrameCount();
    CHECK(log.Lines(LogLevel::Info, "client", "drew 3 frames, as --frames asked") == 1);
}

TEST_CASE("without --frames, no frame of the window of the tools is the last one") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    for (int frame = 0; frame < 5; ++frame) {
        CHECK_FALSE(window.CountFrame());
    }
}

TEST_CASE("the window of the tools takes its own events, gives the input to the tools and says when to end") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    const platform::WindowId ours = window.PlatformWindow().Id();
    const platform::WindowId other{ours.value + 1};

    const platform::PixelSize opened = window.Size();
    Event resized = EventOf(EventKind::WindowResized, other);
    resized.size = platform::PixelSize{.width = opened.width + 1, .height = opened.height + 2};
    CHECK(window.OnEvent(resized) == WindowAnswer::Continue);
    CHECK(window.Size() == opened);
    resized.window = ours;
    CHECK(window.OnEvent(resized) == WindowAnswer::Continue);
    CHECK(window.Size() == resized.size);

    for (const EventKind input : {EventKind::KeyPressed, EventKind::KeyReleased,
                                  EventKind::MouseButtonPressed, EventKind::MouseButtonReleased,
                                  EventKind::PointerMoved, EventKind::WheelTurned, EventKind::TextTyped}) {
        CAPTURE(static_cast<int>(input));
        CHECK(window.OnEvent(EventOf(input, ours)) == WindowAnswer::Input);
        CHECK(window.OnEvent(EventOf(input, other)) == WindowAnswer::Continue);
    }

    CHECK(window.OnEvent(EventOf(EventKind::WindowMinimized, ours)) == WindowAnswer::Continue);
    CHECK(log.Lines(LogLevel::Info, "platform", "the window was minimized") == 1);
    CHECK(window.OnEvent(EventOf(EventKind::WindowRestored, ours)) == WindowAnswer::Continue);
    CHECK(log.Lines(LogLevel::Info, "platform", "the window was restored") == 1);

    CHECK(window.OnEvent(EventOf(EventKind::WindowCloseRequested, other)) == WindowAnswer::Continue);
    CHECK(log.Lines(LogLevel::Info, "client", "the window was closed") == 0);
    CHECK(window.OnEvent(EventOf(EventKind::WindowCloseRequested, ours)) == WindowAnswer::Close);
    CHECK(log.Lines(LogLevel::Info, "client", "the window was closed") == 1);
    CHECK(window.OnEvent(EventOf(EventKind::QuitRequested, platform::WindowId{})) == WindowAnswer::Close);
    CHECK(log.Lines(LogLevel::Info, "client", "the system asked the client to end") == 1);
}

TEST_CASE("the window keeps the arrangement of its tools only after a frame of them, and reads it back") {
    const std::filesystem::path folder = nexum::test_support::FreshFolder("tool_window", "arrangement");
    ClientOptions options;
    options.userFolder = folder.string();
    const std::string readLine = "the tools open in the arrangement of tested-layout.ini";
    {
        LogOfTest log;
        ToolWindow window = OpenWindow(options, log);
        ToolOfTest tool(log);
        window.ReadArrangement(options, tool.shell);
        CHECK(log.Lines(LogLevel::Info, "authoring", readLine) == 0);
        // Without a frame of the tools, there is nothing worth keeping.
        window.KeepArrangement(tool.shell);
        CHECK(NamesIn(folder).empty());

        tool.Frames(window, 1);
        window.KeepArrangement(tool.shell);
        CHECK(NamesIn(folder) == std::vector<std::string>{"tested-layout.ini"});
    }
    LogOfTest log;
    ToolWindow window = OpenWindow(options, log);
    ToolOfTest tool(log);
    window.ReadArrangement(options, tool.shell);
    CHECK(log.Lines(LogLevel::Info, "authoring", readLine) == 1);
}

TEST_CASE("the log says once that the frames draw no tools, with the reason, and once that they do again") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    const ToolOfTest tool(log);
    const auto refused = [&log] {
        return log.Lines(LogLevel::Warning, kToolCategory.name,
                         "the frame draws the scene without the tools: the test refuses it");
    };
    const auto again = [&log] {
        return log.Lines(LogLevel::Info, kToolCategory.name, "the frame draws the tools again");
    };

    window.FollowTools({}, tool.shell);
    CHECK(again() == 0);
    window.FollowTools(core::MakeError("the test refuses it"), tool.shell);
    window.FollowTools(core::MakeError("the test refuses it"), tool.shell);
    CHECK(refused() == 1);
    CHECK(again() == 0);
    window.FollowTools({}, tool.shell);
    window.FollowTools({}, tool.shell);
    CHECK(again() == 1);
    window.FollowTools(core::MakeError("the test refuses it"), tool.shell);
    CHECK(refused() == 2);
}

TEST_CASE("the window takes text only while a field of its tools is active, and asks for each change once") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    ToolOfTest tool(log);
    tool.Frames(window, kSettledFrames);
    CHECK_FALSE(window.PlatformWindow().IsTakingText());

    tool.field->TakeKeyboard();
    tool.Frames(window, kSettledFrames);
    REQUIRE(tool.shell.WantsText());
    CHECK(window.PlatformWindow().IsTakingText());

    // The change was asked for: the next frames with the same field ask for nothing.
    REQUIRE(window.PlatformWindow().StopTextInput().has_value());
    tool.Frames(window, 1);
    REQUIRE(tool.shell.WantsText());
    CHECK_FALSE(window.PlatformWindow().IsTakingText());
    REQUIRE(window.PlatformWindow().StartTextInput().has_value());

    // Esc leaves the field, and the window stops taking text.
    Event escape = EventOf(EventKind::KeyPressed, window.PlatformWindow().Id());
    escape.key = platform::Key::Escape;
    CHECK(tool.shell.OnEvent(escape) == authoring::EventUse::Shell);
    tool.Frames(window, kSettledFrames);
    REQUIRE_FALSE(tool.shell.WantsText());
    CHECK_FALSE(window.PlatformWindow().IsTakingText());
}

TEST_CASE("[0010-CA-24] the work of the processor on the frames of the window has no wait for the screen") {
    LogOfTest log;
    ToolWindow window = OpenWindow(ClientOptions{}, log);
    const nexum::render::SceneList scene;
    const nexum::render::OverlayList overlay;
    const auto show = [&] {
        window.StartFrame();
        const core::Result<bool> shown = window.ShowFrame([&] { return window.Draw(scene, overlay); });
        REQUIRE_MESSAGE(shown.has_value(), (shown ? "" : shown.error().message));
        CHECK(*shown);
    };
    // The first one shows the window, and does not count.
    show();
    constexpr int kFrames = 30;
    nexum::time::Seconds waited{0.0};
    const nexum::time::MonotonicClock clock;
    for (int frame = 0; frame < kFrames; ++frame) {
        show();
        waited += window.LastScreenWait();
    }
    const nexum::time::Seconds worked = clock.Elapsed() - waited;
    CHECK(waited > nexum::time::Seconds{0.0});
    // Only the next start of a frame counts its time again.
    std::this_thread::sleep_for(std::chrono::milliseconds{5});
    window.WriteProcessorTimes();
    const std::vector<std::string> lines = processor_line::LinesIn(log.sink);
    REQUIRE(lines.size() == 1);
    CHECK_MESSAGE(lines.front().starts_with(processor_line::StartOf(kFrames + 1)), lines.front());
    // On a screen that makes the frames wait, the wait is much more than the work, and would be seen here.
    CHECK_MESSAGE(processor_line::MeanIn(lines.front()) <=
                      (worked / double{kFrames}) + processor_line::kRounding,
                  lines.front(), ", with ", worked.count() * 1000.0, " ms of work and ",
                  waited.count() * 1000.0, " ms of wait");
}
