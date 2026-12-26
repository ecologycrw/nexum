// The end of a replay that still had events waiting for a tick (CA-04 of slice 9, P-0063), in the two windows
// of MuClient that can have a session: the foundation screen (App/Private/FoundationApp.hpp) and the map tool
// (App/Private/MapApp.hpp). The end applies those events (App/Private/ClientSession.hpp), and only then the
// replay may find that they are not the ones of the recording. The frames have the times of the test, so the
// window closes exactly between the events and their tick.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "ClientSession.hpp"
#include "FoundationApp.hpp"
#include "MapApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "RecordingTools.hpp"

#include "MapShell.hpp"
#include "RecordingSeeds.hpp"

namespace {

namespace platform = nexum::platform;
using map_shell::Require;
using mu::app::FoundationApp;
using mu::app::MapApp;
using mu::app::RecordingTools;
using nexum::debug::LogLevel;
using nexum::time::Seconds;
using platform::AppStatus;

// The second tick of this seed has 2 events, and its recording says 3.
constexpr std::string_view kWithDifference = "tick-difference.bin";
// The same messages, with the right counts.
constexpr std::string_view kWithoutDifference = "two-ticks.bin";
// The same again, with a walk of the player in the second tick and another in a tick of its own.
constexpr std::string_view kWithWalks = "two-ticks-with-walks.bin";
constexpr std::string_view kDifference =
    "the tick 2 at 340000 us took 3 events in the recording, but 2 in the replay";
constexpr std::string_view kStopped =
    "the replay stopped before the end of the recording, so it checked only a part of it";
constexpr std::string_view kWholeReplay =
    "the replay reached the end of the recording, where the client ended it: every tick and checkpoint "
    "matched";

// The time of every frame, after the end of these recordings: each frame takes the next group of records.
constexpr Seconds kAfterTheRecording{10.0};

enum class Shown : std::uint8_t { FoundationScreen, MapTool };

// MuClient with the replay of a seed, in one of its two windows.
struct ReplayOfTest {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    mu::app::ClientOptions options;
    // The replay, which outlives the session.
    std::optional<RecordingTools> recording;
    // The client of the session, which the program owns.
    const mu::online::OnlineClient* client = nullptr;
    std::unique_ptr<platform::Application> app;
    std::function<AppStatus(Seconds now, Seconds frameTime)> frame;

    void Open(Shown window, std::string_view seed) {
        options.replayPath = recording_seeds::PathOf(seed);
        recording.emplace(Require(RecordingTools::Prepare(options, log)));
        auto parts = mu::app::MakeOnlineParts(options, std::nullopt, nullptr, &*recording, log);
        client = parts.client.get();
        mu::app::ClientSession session(std::move(parts), &*recording, log);
        if (window == Shown::FoundationScreen) {
            Keep(Require(FoundationApp::Create(options, std::move(session), log)));
            return;
        }
        // A cache without files: the panels say so, and the session is the same.
        options.userFolder = nexum::test_support::FreshFolder("session_end", "map_tool").string();
        Keep(Require(
            MapApp::Create(options, std::make_unique<nexum::assets::Vfs>(), std::move(session), log)));
    }

    template <typename Program>
    void Keep(std::unique_ptr<Program> made) {
        frame = [program = made.get()](Seconds now, Seconds frameTime) {
            return program->Frame(now, frameTime);
        };
        app = std::move(made);
    }

    // A frame takes the events of the replay, and then runs its ticks: one, or none in a frame that took no
    // time, whose events wait for the next tick.
    [[nodiscard]] AppStatus FrameWithATick() {
        return frame(kAfterTheRecording, Seconds{nexum::time::kTickDuration});
    }
    [[nodiscard]] AppStatus FrameWithoutATick() { return frame(kAfterTheRecording, Seconds{0.0}); }

    // Closes the program, as the system asks for it.
    [[nodiscard]] AppStatus Close() {
        platform::Event quit;
        quit.kind = platform::EventKind::QuitRequested;
        return app->OnEvent(quit);
    }

    // The first tick of the recording matched, and the 2 events of the second one wait for a tick. Until
    // here, nothing is wrong.
    void CheckTheSecondTickWaits() const {
        CHECK(client->View().HeroState().loaded);
        CHECK(client->PendingEvents() == 2);
        CHECK(Errors() == 0);
    }

    [[nodiscard]] std::ptrdiff_t Lines(std::string_view category, std::string_view message) const {
        return std::ranges::count_if(sink.Entries(), [category, message](const auto& entry) {
            return entry.category == category && entry.message == message;
        });
    }
    [[nodiscard]] std::ptrdiff_t LinesWith(std::string_view text) const {
        return std::ranges::count_if(sink.Entries(), [text](const auto& entry) {
            return entry.message.find(text) != std::string::npos;
        });
    }
    [[nodiscard]] std::ptrdiff_t Errors() const {
        return std::ranges::count_if(sink.Entries(),
                                     [](const auto& entry) { return entry.level == LogLevel::Error; });
    }

    // The log of the program that ended: one summary of the session, with what the replay checked, and,
    // only after the window goes, one summary of the frames that the test ran.
    void CheckTheSummaries(std::string_view checked, std::string_view frames) {
        CHECK(LinesWith("the session ends: ") == 1);
        CHECK(LinesWith("the replay checked " + std::string(checked) + ", objects in view: 2") == 1);
        CHECK(LinesWith("the whole run: ") == 0);
        app.reset();
        CHECK(LinesWith("the whole run: ") == 1);
        CHECK(LinesWith("the whole run: " + std::string(frames) + " frames, ") == 1);
    }
};

// The replay finds the difference only when the program ends: the log says it, and the program ends with an
// error.
void CheckTheDifferenceFoundAtTheEnd(Shown window) {
    ReplayOfTest replay;
    AppStatus ended = AppStatus::Continue;
    SUBCASE("closed by the system") {
        replay.Open(window, kWithDifference);
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        REQUIRE(replay.FrameWithoutATick() == AppStatus::Continue);
        replay.CheckTheSecondTickWaits();
        ended = replay.Close();
    }
    SUBCASE("by the last frame of --frames") {
        replay.options.frameLimit = 2;
        replay.Open(window, kWithDifference);
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        ended = replay.FrameWithoutATick();
        CHECK(replay.Lines("client", "drew 2 frames, as --frames asked") == 1);
    }
    CHECK(ended == AppStatus::Failure);
    CHECK(replay.Lines("replay", kDifference) == 1);
    // The replay said why, and nothing else did.
    CHECK(replay.Errors() == 1);
    CHECK(replay.LinesWith(kStopped) == 0);
    replay.CheckTheSummaries("3 messages, 0 commands, 1 tick and 0 checkpoints", "2");
}

// The ends that do not change: the same instant without a difference is a replay stopped before its end, and
// a replay that checked everything ends with success.
void CheckTheEndsWithoutADifference(Shown window) {
    ReplayOfTest replay;
    AppStatus ended = AppStatus::Continue;
    std::string_view frames;
    SUBCASE("closed between the events and their tick") {
        replay.Open(window, kWithoutDifference);
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        REQUIRE(replay.FrameWithoutATick() == AppStatus::Continue);
        replay.CheckTheSecondTickWaits();
        ended = replay.Close();
        frames = "2";
        CHECK(ended == AppStatus::Failure);
        CHECK(replay.Lines("client", kStopped) == 1);
        CHECK(replay.Errors() == 1);
        CHECK(replay.LinesWith(kWholeReplay) == 0);
    }
    SUBCASE("the end of the recording, in the last frame of --frames") {
        replay.options.frameLimit = 3;
        replay.Open(window, kWithoutDifference);
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        ended = replay.FrameWithoutATick();
        frames = "3";
        CHECK(ended == AppStatus::Success);
        CHECK(replay.Lines("replay", kWholeReplay) == 1);
        CHECK(replay.Errors() == 0);
    }
    replay.CheckTheSummaries("3 messages, 0 commands, 2 ticks and 1 checkpoint", frames);
}

// The tick that the end runs has the commands of the recording too: without them, a replay closed between the
// events and their tick would say that it differs from its recording.
void CheckTheEndWithACommandWaiting(Shown window) {
    ReplayOfTest replay;
    replay.Open(window, kWithWalks);
    REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
    REQUIRE(replay.FrameWithoutATick() == AppStatus::Continue);
    std::string_view checked;
    std::string_view frames;
    SUBCASE("in a tick with events") {
        replay.CheckTheSecondTickWaits();
        checked = "3 messages, 1 command, 2 ticks and 1 checkpoint";
        frames = "2";
    }
    SUBCASE("in a tick of its own") {
        REQUIRE(replay.FrameWithATick() == AppStatus::Continue);
        REQUIRE(replay.FrameWithoutATick() == AppStatus::Continue);
        CHECK(replay.client->PendingEvents() == 0);
        checked = "3 messages, 2 commands, 3 ticks and 1 checkpoint";
        frames = "4";
    }
    CHECK(replay.Close() == AppStatus::Failure);
    CHECK(replay.Lines("client", kStopped) == 1);
    CHECK(replay.Errors() == 1);
    replay.CheckTheSummaries(checked, frames);
}

} // namespace

TEST_CASE("[0009-CA-13] a replay closed with a command waiting for its tick ends the foundation screen "
          "without a difference") {
    CheckTheEndWithACommandWaiting(Shown::FoundationScreen);
}

TEST_CASE("[0009-CA-13] a replay closed with a command waiting for its tick ends the map tool without a "
          "difference") {
    CheckTheEndWithACommandWaiting(Shown::MapTool);
}

TEST_CASE(
    "[0009-CA-04] a replay that finds its difference only when the foundation screen ends, ends with an "
    "error") {
    CheckTheDifferenceFoundAtTheEnd(Shown::FoundationScreen);
}

TEST_CASE("[0009-CA-04] a replay that finds its difference only when the map tool ends, ends with an error") {
    CheckTheDifferenceFoundAtTheEnd(Shown::MapTool);
}

TEST_CASE("[0009-CA-04] a replay without a difference ends the foundation screen as before") {
    CheckTheEndsWithoutADifference(Shown::FoundationScreen);
}

TEST_CASE("[0009-CA-04] a replay without a difference ends the map tool as before") {
    CheckTheEndsWithoutADifference(Shown::MapTool);
}
