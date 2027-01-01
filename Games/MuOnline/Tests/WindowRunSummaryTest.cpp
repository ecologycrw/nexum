// The summary of the times of the frames at the end of the foundation screen and of the model viewer (CA-05
// of slice 9), in the windows of MuClient (App/Private/FoundationApp.hpp and App/Private/ViewerApp.hpp): one
// line in the log, once, however the program ends. The one of the map tool is in MapSessionTest.cpp, with its
// session.
#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "ClientSession.hpp"
#include "FoundationApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Session/Session.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "RecordingTools.hpp"
#include "ViewerApp.hpp"

#include "MapShell.hpp"
#include "ProcessorLine.hpp"
#include "RecordingSeeds.hpp"
#include "ScriptedTransport.hpp"
#include "ViewerSetup.hpp"

namespace {

namespace platform = nexum::platform;
using map_shell::Require;
using mu::app::RecordingTools;
using platform::AppStatus;
using platform::EventKind;

// A program in its window, with the frames that the test ran.
struct ProgramOfTest {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    mu::app::ClientOptions options;
    // The replay, which outlives the session.
    std::optional<RecordingTools> recording;
    std::unique_ptr<platform::Application> app;
    int frames = 0;
    // The time of the frames after the first one, measured around each of them.
    nexum::time::Seconds framesTook{0.0};

    [[nodiscard]] AppStatus Frame() {
        ++frames;
        const nexum::time::MonotonicClock clock;
        const AppStatus status = app->Iterate();
        if (frames > 1) {
            framesTook += clock.Elapsed();
        }
        return status;
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            REQUIRE(Frame() == AppStatus::Continue);
        }
    }

    // Frames until the program ends by itself, and its answer.
    [[nodiscard]] AppStatus FramesUntilTheEnd() {
        const nexum::time::MonotonicClock clock;
        AppStatus status = AppStatus::Continue;
        while (status == AppStatus::Continue && clock.Elapsed() < viewer_setup::kPatience) {
            status = Frame();
        }
        return status;
    }

    [[nodiscard]] AppStatus Give(EventKind kind, platform::WindowId window = {}) {
        platform::Event event;
        event.kind = kind;
        event.window = window;
        event.key = platform::Key::Escape;
        return app->OnEvent(event);
    }

    [[nodiscard]] std::vector<std::string> RunSummaries() const {
        std::vector<std::string> lines;
        for (const auto& entry : sink.Entries()) {
            if (entry.category == "time" && entry.message.starts_with("the whole run: ")) {
                lines.push_back(entry.message);
            }
        }
        return lines;
    }

    // The program answered its end. The platform destroys it then, and only that writes the summary, of all
    // the frames that the test ran.
    void CheckTheSummaryAtTheEnd() {
        CHECK(RunSummaries().empty());
        CHECK(processor_line::LinesIn(sink).empty());
        app.reset();
        const std::vector<std::string> summaries = RunSummaries();
        REQUIRE(summaries.size() == 1);
        const std::string counted =
            frames == 0 ? "no frames" : std::to_string(frames) + " frames, mean frame ";
        CHECK_MESSAGE(summaries.front().starts_with("the whole run: " + counted), summaries.front());
        // The work of the processor on the same frames (slice 10).
        const std::vector<std::string> work = processor_line::LinesIn(sink);
        REQUIRE(work.size() == 1);
        CHECK_MESSAGE(work.front().starts_with(processor_line::StartOf(frames)), work.front());
        if (frames > 1) {
            processor_line::CheckWorkIsWithin(work.front(), frames, framesTook);
        }
    }
};

void OpenTheFoundationScreen(ProgramOfTest& program, mu::app::OnlineParts parts) {
    mu::app::ClientSession session(std::move(parts), program.recording ? &*program.recording : nullptr,
                                   program.log);
    program.app = Require(mu::app::FoundationApp::Create(program.options, std::move(session), program.log));
}

} // namespace

TEST_CASE("[0009-CA-05] the foundation screen writes the summary of its frames once, however it ends") {
    ProgramOfTest program;
    SUBCASE("by the system") {
        OpenTheFoundationScreen(program, {});
        program.Frames(3);
        CHECK(program.Give(EventKind::QuitRequested) == AppStatus::Success);
    }
    SUBCASE("by the system, before the first frame") {
        OpenTheFoundationScreen(program, {});
        CHECK(program.Give(EventKind::QuitRequested) == AppStatus::Success);
    }
    SUBCASE("by --frames") {
        program.options.frameLimit = 3;
        OpenTheFoundationScreen(program, {});
        CHECK(program.FramesUntilTheEnd() == AppStatus::Success);
        CHECK(program.frames == 3);
    }
    SUBCASE("by the end of a replay") {
        program.options.replayPath = recording_seeds::PathOf("two-ticks.bin");
        program.recording.emplace(Require(RecordingTools::Prepare(program.options, program.log)));
        OpenTheFoundationScreen(program, mu::app::MakeOnlineParts(program.options, std::nullopt, nullptr,
                                                                  &*program.recording, program.log));
        CHECK(program.FramesUntilTheEnd() == AppStatus::Success);
    }
    SUBCASE("by a replay that differs from its recording") {
        program.options.replayPath = recording_seeds::PathOf("tick-difference.bin");
        program.recording.emplace(Require(RecordingTools::Prepare(program.options, program.log)));
        OpenTheFoundationScreen(program, mu::app::MakeOnlineParts(program.options, std::nullopt, nullptr,
                                                                  &*program.recording, program.log));
        CHECK(program.FramesUntilTheEnd() == AppStatus::Failure);
    }
    SUBCASE("by a connection that falls") {
        program.options.connectServer = mu::app::ServerAddress{.host = "127.0.0.1", .port = 44406};
        program.options.account = "tester";
        auto transport = std::make_unique<test_transport::ScriptedTransport>();
        test_transport::ScriptedTransport& given = *transport;
        OpenTheFoundationScreen(
            program,
            mu::app::MakeOnlineParts(program.options,
                                     Require(mu::app::MakeSessionOptions(program.options, "of-the-test")),
                                     std::move(transport), nullptr, program.log));
        given.Connected();
        program.Frames(2);
        given.Closed("the server went away");
        CHECK(program.FramesUntilTheEnd() == AppStatus::Failure);
    }
    program.CheckTheSummaryAtTheEnd();
}

TEST_CASE("[0009-CA-05] the model viewer writes the summary of its frames once, however it ends") {
    ProgramOfTest program;
    program.options.userFolder = nexum::test_support::FreshFolder("run_summary", "viewer").string();
    platform::WindowId window;
    // Without a model, over a cache without files: the frames are the same, with only the background.
    const auto open = [&program, &window] {
        auto app = Require(
            mu::app::ViewerApp::Create(program.options, std::make_unique<nexum::assets::Vfs>(), program.log));
        window = app->Window().PlatformWindow().Id();
        program.app = std::move(app);
    };
    SUBCASE("with Esc") {
        open();
        program.Frames(3);
        CHECK(program.Give(EventKind::KeyPressed, window) == AppStatus::Success);
    }
    SUBCASE("with the button of the window") {
        open();
        program.Frames(3);
        CHECK(program.Give(EventKind::WindowCloseRequested, window) == AppStatus::Success);
    }
    SUBCASE("by the system, before the first frame") {
        open();
        CHECK(program.Give(EventKind::QuitRequested) == AppStatus::Success);
    }
    SUBCASE("by --frames") {
        program.options.frameLimit = 3;
        open();
        CHECK(program.FramesUntilTheEnd() == AppStatus::Success);
        CHECK(program.frames == 3);
    }
    program.CheckTheSummaryAtTheEnd();
}
