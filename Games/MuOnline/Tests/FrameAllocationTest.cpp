#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Mu/Foundation/FoundationScreen.hpp"
#include "Mu/Foundation/ProcessorTimes.hpp"
#include "Mu/Foundation/ProofScene.hpp"
#include "Mu/Foundation/TickReports.hpp"
#include "Mu/Online/LiveServer.hpp"
#include "Mu/Online/NetworkTransport.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ReplayServer.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Online/Transport.hpp"
#include "Mu/Protocol/ClientCodec.hpp"
#include "Mu/Recording/Recorder.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Rules/WalkNumbers.hpp"
#include "Mu/Session/Session.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/Translate/WalkMessage.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"
#include "Nexum/Net/Connection.hpp"
#include "Nexum/Net/LoopbackServer.hpp"
#include "Nexum/Platform/SdlMemory.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/ExpectedGpuBackend.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

#include "MeasuredFrames.hpp"
#include "SessionMessages.hpp"
#include "WalkingSession.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using measured_frames::CountingLogSink;
using measured_frames::kFrameTimes;
using measured_frames::kMeasuredFrames;
using measured_frames::MakeRecorder;
using measured_frames::ReadBack;
using measured_frames::TestOptions;
using mu::foundation::FoundationScreen;
using mu::online::ServerState;
using mu::recording::EndReason;
using mu::recording::Recorder;
using mu::recording::Recording;
using mu::session::SessionEpoch;
using mu::session::SessionState;
using nexum::time::Seconds;
using session_messages::Bytes;

namespace {

constexpr int kWarmUpFrames = 3;

// C++ lets the compiler remove a request for memory whose memory is never used, and Clang does it in the
// optimized builds. Writing the address to a volatile object uses it, so the requests the test makes on
// purpose really happen.
const void* volatile gKeptAddress = nullptr;

void KeepAddress(const void* address) noexcept {
    gKeptAddress = address;
}

// What the test needs, in the order the engine requires: video first, then the device and its store. The
// tests of the screen (FoundationScreenTest.cpp) have the first copy of this; this is the second.
struct Gpu {
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;
    nexum::render::TextureStore store;
};

Gpu StartGpu() {
    auto video = nexum::platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = nexum::render::GpuDevice::Create(*video, nexum::render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto store = nexum::render::TextureStore::Create(
        *device, static_cast<std::uint32_t>(FoundationScreen::kTextureCount));
    REQUIRE_MESSAGE(store.has_value(), (store ? "" : store.error().message));
    return Gpu{std::move(*video), std::move(*device), std::move(*store)};
}

// The frames of the foundation screen, each one complete: its ticks, its snapshot and its drawing without a
// window.
class FrameLoop {
public:
    FrameLoop(FoundationScreen& screen, nexum::render::OffscreenTarget& target,
              const nexum::render::TextureStore& store) noexcept
        : m_screen(&screen), m_target(&target), m_store(&store) {}

    // Runs `count` frames and returns how many failed: a plain number, so that keeping it asks for no memory.
    [[nodiscard]] std::uint32_t Run(int count) {
        std::uint32_t failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            const Seconds frameTime{kFrameTimes[m_next]};
            m_next = (m_next + 1) % kFrameTimes.size();
            m_now += frameTime;
            const std::uint64_t ticksBefore = m_screen->Ticks().ElapsedTicks();
            const bool framed =
                m_screen->Frame(m_now, frameTime, mu::foundation::kProofSceneSize).has_value() &&
                m_target->Draw(m_screen->Drawing(), *m_store).has_value();
            if (!framed) {
                ++failed;
            }
            if (m_screen->Ticks().ElapsedTicks() > ticksBefore) {
                ++m_framesWithTicks;
            }
        }
        return failed;
    }

    // The time of the last frame.
    [[nodiscard]] Seconds Now() const noexcept { return m_now; }
    // The frames that ran at least one tick, since the first.
    [[nodiscard]] std::uint64_t FramesWithTicks() const noexcept { return m_framesWithTicks; }

private:
    FoundationScreen* m_screen;
    nexum::render::OffscreenTarget* m_target;
    const nexum::render::TextureStore* m_store;
    Seconds m_now{0.0};
    std::size_t m_next = 0;
    std::uint64_t m_framesWithTicks = 0;
};

// The warm-up before the measured frames: kWarmUpFrames frames, after the GPU has run everything, so that
// they bring the lists of SDL to their final size (GpuDevice::WaitForIdle). Returns how many frames failed; a
// failed wait counts as one more.
[[nodiscard]] std::uint32_t WarmUp(nexum::render::GpuDevice& device, FrameLoop& loop) {
    const std::uint32_t waited = device.WaitForIdle() ? 0U : 1U;
    return waited + loop.Run(kWarmUpFrames);
}

// A transport of test with the messages in memory (CA-11 of slice 1). Its first frames bring the way to the
// world, one connection per frame, and may ask for memory. After that, every frame brings the same messages
// of the world, from memory made before, as a real connection hands over its queue. Sending only counts, so a
// ping asks for nothing here.
class FrameTransport final : public mu::online::Transport {
public:
    // The messages of the world that each frame brings once the client is in the world.
    static constexpr std::size_t kMessagesPerFrame = 5;

    FrameTransport()
        : m_stages{
              {session_messages::Hello(), session_messages::ServerList(), session_messages::ConnectionInfo()},
              {session_messages::GameServerEntered(), session_messages::LoginResponse(1),
               session_messages::CharacterList({"test0Dk"}), session_messages::CharacterInformation(),
               session_messages::HeroEntered()}},
          m_world{session_messages::NpcCameIntoView(), session_messages::HeroWalked(),
                  session_messages::HeroPlaced(), session_messages::CurrentStats(),
                  session_messages::NpcLeftTheView()} {}

    void Open(const mu::session::Endpoint& endpoint) override { m_epoch = endpoint.epoch; }

    nexum::core::Result<void> Send(std::span<const std::byte> /*message*/) override {
        ++m_sent;
        return {};
    }

    void Close() override {}

    std::size_t Deliver(mu::session::Session& session, Seconds now) override {
        // Every event of this call belongs to the connection open when it starts, even if the session opens
        // another one while it handles them.
        const SessionEpoch epoch = m_epoch;
        if (m_nextStage < m_stages.size()) {
            const std::vector<Bytes>& stage = m_stages[m_nextStage++];
            session.Handle(epoch, {.kind = nexum::net::EventKind::Connected, .message = {}, .reason = {}},
                           now);
            HandMessages(session, epoch, stage, now);
            return stage.size() + 1;
        }
        HandMessages(session, epoch, m_world, now);
        m_delivered += m_world.size();
        return m_world.size();
    }

    // How many messages of the world were handed over, and how many messages were sent.
    [[nodiscard]] std::uint64_t Delivered() const noexcept { return m_delivered; }
    [[nodiscard]] std::uint64_t Sent() const noexcept { return m_sent; }

    // The frames that bring the way to the world.
    [[nodiscard]] int StageCount() const noexcept { return static_cast<int>(m_stages.size()); }

private:
    static void HandMessages(mu::session::Session& session, SessionEpoch epoch,
                             const std::vector<Bytes>& messages, Seconds now) {
        for (const Bytes& message : messages) {
            session.Handle(epoch, {.kind = nexum::net::EventKind::Message, .message = message, .reason = {}},
                           now);
        }
    }

    std::vector<std::vector<Bytes>> m_stages;
    std::vector<Bytes> m_world;
    std::size_t m_nextStage = 0;
    SessionEpoch m_epoch;
    std::uint64_t m_delivered = 0;
    std::uint64_t m_sent = 0;
};

// A session recorded before the frames are measured, from the transport above: a frame every 40 ms with its
// tick, so that each frame of the recording brings the messages of the world and ends with the tick that
// takes them, and a checkpoint every 5 s in the world.
[[nodiscard]] Recording RecordFrames(nexum::debug::Logger& log, int frames) {
    FrameTransport transport;
    Recorder recorder = MakeRecorder(log);
    mu::online::LiveServer server(TestOptions(), transport, log, &recorder);
    mu::online::OnlineClient client(server, log, std::nullopt);
    client.Start(Seconds{0.0});
    Seconds now{0.0};
    for (int frame = 0; frame < frames; ++frame) {
        now += Seconds{0.04};
        client.TakeEvents(now);
        client.AdvanceClock(now);
        client.Tick(now);
    }
    REQUIRE(server.State() == SessionState::InWorld);
    recorder.Finish(client.View(), now, EndReason::Closed);
    REQUIRE_FALSE(recorder.Full());
    return ReadBack(recorder.Bytes());
}

} // namespace

// The second run of this program on Windows hides Vulkan and names direct3d12 in
// NEXUM_EXPECTED_GPU_BACKEND (tests/support/Direct3D12Run.cmake); the first run names no backend, and any
// backend passes.
TEST_CASE(
    "[0007-CA-02] the device opens on the GPU backend that the run names in NEXUM_EXPECTED_GPU_BACKEND") {
    const Gpu gpu = StartGpu();
    const auto checked = nexum::test_support::CheckExpectedGpuBackend(gpu.device.Description().backend);
    CHECK_MESSAGE(checked.has_value(), (checked ? "" : checked.error().message));
}

// The counter sees the requests made through new and through the memory functions of SDL on the thread of the
// frame (the last test case of this file is the control). What the video drivers ask straight from the C
// library is not counted.
TEST_CASE("[0000-CA-09] after 3 frames of warm-up, 1000 frames of the foundation screen ask for no memory") {
    Gpu gpu = StartGpu();
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    FrameLoop loop(*screen, *target, gpu.store);
    REQUIRE(WarmUp(gpu.device, loop) == 0);

    const std::uint64_t ticksBefore = screen->Ticks().ElapsedTicks();
    const std::uint64_t messagesBefore = sink.Messages();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    // On Linux and macOS, a failure also says where the first requests came from.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // The measured frames went through every part of the frame: more than a thousand ticks, and the reports
    // of the tick loop in the log.
    CHECK(screen->Ticks().ElapsedTicks() - ticksBefore > 1000);
    CHECK(sink.Messages() - messagesBefore >= 10);
}

// What the summary of the whole run adds to the frames: the reports that go to its sums, inside the frames of
// every test of this program that writes them, and here alone, with the text of the summary, which comes
// after the last frame.
TEST_CASE(
    "[0009-CA-05] the reports of 1000 frames, their sums and the summary of the run ask for no memory") {
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    mu::foundation::TickReports reports(log, Seconds{0.0});
    nexum::time::TickClock clock;
    Seconds now{0.0};
    std::uint64_t beforeTheSummary = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        for (std::size_t frame = 0; frame < kMeasuredFrames; ++frame) {
            const Seconds frameTime{kFrameTimes[frame % kFrameTimes.size()]};
            now += frameTime;
            reports.WriteWhenDue(now);
            reports.RunTicks(frameTime, clock.AdvanceFrame(frameTime), [] {});
        }
        beforeTheSummary = sink.Messages();
        reports.WriteRunSummary();
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes)\n",
                  origins);
    // About 60 seconds of frames, with a report every 5, and the summary.
    CHECK(beforeTheSummary >= 10);
    CHECK(sink.Messages() == beforeTheSummary + 1);
}

// What the line of the processor adds to the frames of the three windows, with its text, which comes after
// the last frame.
TEST_CASE("the work of the processor on 1000 frames and its line ask for no memory") {
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    mu::foundation::ProcessorTimes times;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        for (std::size_t frame = 0; frame < kMeasuredFrames; ++frame) {
            times.StartFrame();
            times.EndFrame(Seconds{0.0});
        }
        times.WriteRunSummary(log);
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes)\n",
                  origins);
    CHECK(sink.Messages() == 1);
}

// The network thread of a real connection is not counted: the counter sees only the thread of the frame,
// which is where the messages are read, translated and applied (CA-11).
TEST_CASE(
    "[0001-CA-11] after 3 frames of warm-up, 1000 frames with network messages in each ask for no memory") {
    Gpu gpu = StartGpu();
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    // Before the screen, which points to the client.
    FrameTransport transport;
    mu::online::LiveServer server(TestOptions(), transport, log);
    mu::online::OnlineClient client(server, log, std::nullopt);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    screen->Attach(&client);
    client.Start(Seconds{0.0});

    FrameLoop loop(*screen, *target, gpu.store);
    REQUIRE(loop.Run(transport.StageCount()) == 0);
    REQUIRE(server.State() == SessionState::InWorld);
    REQUIRE(WarmUp(gpu.device, loop) == 0);
    REQUIRE(client.View().HeroState().loaded);

    const std::uint64_t ticksBefore = screen->Ticks().ElapsedTicks();
    const std::uint64_t deliveredBefore = transport.Delivered();
    const std::uint64_t sentBefore = transport.Sent();
    const std::uint64_t ignoredBefore = client.View().IgnoredEvents();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // Every measured frame brought the messages of the world, and they went the whole way: the session, the
    // translation and the view, in the ticks. The 60 seconds of frames also sent the ping, every 20 s.
    CHECK(transport.Delivered() - deliveredBefore ==
          std::uint64_t{kMeasuredFrames} * FrameTransport::kMessagesPerFrame);
    CHECK(server.State() == SessionState::InWorld);
    CHECK(client.View().IgnoredEvents() == ignoredBefore);
    CHECK(client.View().HeroState().stats.attackSpeed == 29);
    CHECK(client.View().HeroState().position == mu::world::Cell{.x = 144, .y = 126});
    CHECK(client.View().Find(mu::world::ObjectId{0x0021}) == nullptr);
    CHECK(transport.Sent() - sentBefore >= 2);
    CHECK(screen->Ticks().ElapsedTicks() - ticksBefore > 1000);
}

// The recorder writes in the room it reserved before the frames, and a frame with a checkpoint also takes the
// digest of the view (CA-10).
TEST_CASE("[0002-CA-10] after 3 frames of warm-up, 1000 frames recording, with network messages in each, "
          "ask for no memory") {
    Gpu gpu = StartGpu();
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    // Before the screen, which points to the client.
    FrameTransport transport;
    Recorder recorder = MakeRecorder(log);
    mu::online::LiveServer server(TestOptions(), transport, log, &recorder);
    mu::online::OnlineClient client(server, log, std::nullopt);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    screen->Attach(&client);
    client.Start(Seconds{0.0});

    FrameLoop loop(*screen, *target, gpu.store);
    REQUIRE(loop.Run(transport.StageCount()) == 0);
    REQUIRE(server.State() == SessionState::InWorld);
    REQUIRE(WarmUp(gpu.device, loop) == 0);

    const std::uint64_t framesWithTicksBefore = loop.FramesWithTicks();
    const std::uint32_t messagesBefore = recorder.Messages();
    const std::uint32_t ticksBefore = recorder.Ticks();
    const std::uint32_t checkpointsBefore = recorder.Checkpoints();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // Every message of the measured frames was recorded. The first tick of each frame with ticks takes the
    // messages that came since the tick before, so each of these frames gave a mark; and the 60 seconds of
    // frames gave a checkpoint every 5 s.
    CHECK(std::uint64_t{recorder.Messages() - messagesBefore} ==
          std::uint64_t{kMeasuredFrames} * FrameTransport::kMessagesPerFrame);
    CHECK(recorder.Ticks() - ticksBefore == loop.FramesWithTicks() - framesWithTicksBefore);
    CHECK(recorder.Checkpoints() - checkpointsBefore >= 11);
    CHECK_FALSE(recorder.Full());

    // What the measured frames recorded is a valid recording, with the same counts.
    recorder.Finish(client.View(), loop.Now(), EndReason::Closed);
    const Recording recorded = ReadBack(recorder.Bytes());
    CHECK(recorded.Messages() == recorder.Messages());
    CHECK(recorded.Ticks() == recorder.Ticks());
    CHECK(recorded.Checkpoints() == recorder.Checkpoints());
}

// The replay reads the records from the recording, read before the frames, and compares each tick and each
// checkpoint in place. A frame hands over at most one group of the recording, which waits for the next tick
// (CA-10).
TEST_CASE("[0002-CA-10] after 3 frames of warm-up, 1000 frames replaying a recording ask for no memory") {
    Gpu gpu = StartGpu();
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    // More frames of the recording than the groups that the measured frames can take, one each at most.
    const Recording recorded = RecordFrames(log, kMeasuredFrames + 200);
    mu::online::ReplayServer server(recorded, log);
    mu::online::OnlineClient client(server, log, std::nullopt);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    screen->Attach(&client);
    client.Start(Seconds{0.0});

    FrameLoop loop(*screen, *target, gpu.store);
    REQUIRE(loop.Run(1) == 0);
    REQUIRE(server.Status().state == ServerState::InWorld);
    REQUIRE(WarmUp(gpu.device, loop) == 0);

    const std::uint64_t framesWithTicksBefore = loop.FramesWithTicks();
    const std::size_t messagesBefore = server.Messages();
    const std::size_t ticksBefore = server.Ticks();
    const std::size_t checkpointsBefore = server.Checkpoints();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = loop.Run(kMeasuredFrames);
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // The replay is still in the middle of the recording, without a difference. The recorded groups were
    // always due, so the first tick of each frame with ticks compared a tick of the recording, whose group
    // brought the messages of a recorded frame. Each of those ticks is 40 ms of the recording, which has a
    // checkpoint every 5 s: more than 600 ticks went through at least 4 of them.
    CHECK(server.Status().state == ServerState::InWorld);
    CHECK(client.Status(loop.Now()) == mu::online::OnlineStatus::Running);
    const std::size_t ticks = server.Ticks() - ticksBefore;
    CHECK(ticks == loop.FramesWithTicks() - framesWithTicksBefore);
    CHECK(ticks > 600);
    CHECK(server.Messages() - messagesBefore + FrameTransport::kMessagesPerFrame >=
          ticks * FrameTransport::kMessagesPerFrame);
    CHECK(server.Checkpoints() - checkpointsBefore >= 4);
}

namespace {

// The frames of the foundation screen with a session in which everybody walks.
struct WalkingFrames {
    FrameLoop* loop;
    mu::online::OnlineClient* client;
    walking_session::WalksSeen seen;

    // Runs `count` frames, each one after `before`, and returns how many failed.
    template <typename Before>
    [[nodiscard]] std::uint32_t Run(int count, const Before& before) {
        std::uint32_t failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            before();
            failed += loop->Run(1);
            seen.Look(*client);
        }
        return failed;
    }

    // Runs until the hero is in the world, and then gives the client their map. Both ask for memory.
    void Enter() {
        while (client->WalkOfHero() == nullptr) {
            REQUIRE(loop->FramesWithTicks() < 100);
            REQUIRE(loop->Run(1) == 0);
        }
        client->SetMapOfHero(walking_session::Map());
        REQUIRE_FALSE(client->NeedsMapOfHero());
    }
};

} // namespace

// The client whole, without the map tool, so also in the build of the player: the orders, the requests in
// pieces, with their commands, packets and records, each answer of the server, and the ways of the others.
TEST_CASE("[0009-CA-17] after 3 frames of warm-up, 1000 frames recording a session in which the hero and "
          "the others walk ask for no memory") {
    Gpu gpu = StartGpu();
    walking_session::WalkLogSink sink;
    nexum::debug::Logger log(sink);
    // Before the screen, which points to the client.
    walking_session::WalkingServer transport;
    Recorder recorder = MakeRecorder(log);
    mu::online::LiveServer server(TestOptions(), transport, log, &recorder);
    mu::online::OnlineClient client(server, log, std::nullopt);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    screen->Attach(&client);
    client.Start(Seconds{0.0});

    FrameLoop loop(*screen, *target, gpu.store);
    WalkingFrames frames{.loop = &loop, .client = &client, .seen = {}};
    frames.Enter();
    REQUIRE(WarmUp(gpu.device, loop) == 0);

    walking_session::Player player;
    const std::uint64_t otherMessagesBefore = transport.OtherMessagesSent();
    const std::uint32_t recordedBefore = recorder.Messages();
    const std::uint64_t deliveredBefore = transport.Delivered();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = frames.Run(kMeasuredFrames, [&] { player.Order(client, transport); });
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // The server answered in each of its ways, and the client gave up on the request without an answer.
    CHECK(server.State() == SessionState::InWorld);
    walking_session::CheckEverybodyWalked(frames.seen);
    CHECK(frames.seen.longestWay > mu::rules::kMostRequestSteps);
    const nexum::gridrpg::RequestCounts& counts = client.WalkOfHero()->Counts();
    CHECK(transport.Requests() > walking_session::kAnswers.size());
    CHECK(counts.asked == transport.Requests());
    CHECK(counts.confirmed >= 8);
    CHECK(counts.shortened >= 1);
    CHECK(client.CorrectionsOfHero() >= 1);
    // Also the walk that nobody asked for.
    CHECK(counts.corrected > client.CorrectionsOfHero());
    CHECK(sink.GaveUp() >= 1);
    CHECK(sink.Errors() == 0);
    // The ping left too, and everything was recorded.
    CHECK(transport.OtherMessagesSent() - otherMessagesBefore >= 2);
    CHECK(recorder.Messages() - recordedBefore == transport.Delivered() - deliveredBefore);
    CHECK(recorder.Commands() == transport.Requests());
    CHECK(client.View().IgnoredEvents() == 0);
    CHECK_FALSE(recorder.Full());
}

// The hero repeats the commands of the recording, without looking for a path, and the others walk on the map.
TEST_CASE("[0009-CA-17] after 3 frames of warm-up, 1000 frames replaying a session in which the hero and "
          "the others walk ask for no memory") {
    Gpu gpu = StartGpu();
    walking_session::WalkLogSink sink;
    nexum::debug::Logger log(sink);
    const Recording recorded = walking_session::RecordWalks(log, kMeasuredFrames + 100);
    mu::online::ReplayServer server(recorded, log);
    mu::online::OnlineClient client(server, log, std::nullopt);
    auto screen = FoundationScreen::Create(gpu.store, log, Seconds{0.0});
    REQUIRE_MESSAGE(screen.has_value(), (screen ? "" : screen.error().message));
    auto target = nexum::render::OffscreenTarget::Create(gpu.device, mu::foundation::kProofSceneSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    screen->Attach(&client);
    client.Start(Seconds{0.0});

    FrameLoop loop(*screen, *target, gpu.store);
    WalkingFrames frames{.loop = &loop, .client = &client, .seen = {}};
    frames.Enter();
    REQUIRE(WarmUp(gpu.device, loop) == 0);

    const std::size_t commandsBefore = server.Commands();
    std::uint32_t failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        failed = frames.Run(kMeasuredFrames, [] {});
        tally = counter.Tally();
    }

    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes) in ",
                  kMeasuredFrames, " frames\n", origins);
    // Still in the middle of the recording, without a difference.
    CHECK(server.Status().state == ServerState::InWorld);
    CHECK(client.Status(loop.Now()) == mu::online::OnlineStatus::Running);
    walking_session::CheckEverybodyWalked(frames.seen);
    CHECK(server.Commands() - commandsBefore > walking_session::kAnswers.size());
    CHECK(client.WalkOfHero()->Counts().confirmed >= 8);
    CHECK(client.WalkOfHero()->Counts().shortened >= 1);
    CHECK(client.CorrectionsOfHero() >= 1);
}

// The last piece of a request, which the sessions above keep in memory: the real connection, whose queue
// takes the packet on the thread of the frame. Its own thread, which writes to the socket, is not counted.
TEST_CASE("[0009-CA-17] 1000 requests to walk that leave through a real connection ask for no memory of the "
          "thread of the frame") {
    // Only a connection that never comes waits this long.
    constexpr double kWait = 60.0;
    CountingLogSink sink;
    nexum::debug::Logger log(sink);
    const auto gameServer = nexum::net::LoopbackServer::Start();
    REQUIRE(gameServer.has_value());
    mu::online::NetworkTransport transport;
    // It never starts, and only takes the event of the connection that opened.
    mu::session::Session session(TestOptions(), transport, log);
    // Without encryption, so the bytes arrive as they left.
    transport.Open({.host = "127.0.0.1",
                    .port = (*gameServer)->Port(),
                    .encryption = mu::protocol::Encryption::None,
                    .epoch = SessionEpoch{1}});
    REQUIRE((*gameServer)->Accept(kWait).has_value());
    const nexum::time::MonotonicClock clock;
    std::size_t events = transport.Deliver(session, Seconds{0.0});
    while (events == 0 && clock.Elapsed() < Seconds{kWait}) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
        events = transport.Deliver(session, Seconds{0.0});
    }
    REQUIRE(events == 1);

    // V2 of the knowledge center, a request of a real session (OnlineClientTest.cpp).
    using nexum::gridrpg::GridCell;
    constexpr std::array<GridCell, 4> kWay{
        {{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}}};
    const Bytes request = session_messages::Make({0xC1, 0x08, 0xD4, 0x91, 0x7B, 0x53, 0x65, 0x50});
    int failed = 0;
    AllocationTally tally;
    {
        const AllocationCounter counter;
        for (int frame = 0; frame < kMeasuredFrames; ++frame) {
            transport.Deliver(session, Seconds{0.0});
            mu::translate::WalkMessage message{};
            const auto command = mu::world::WalkCommand::Through(kWay);
            const bool sent =
                command && transport.Send(*mu::translate::WriteWalk(*command, message)).has_value();
            failed += sent ? 0 : 1;
        }
        tally = counter.Tally();
    }
    const std::string origins = frame_allocations::DescribeCountedRequests();
    CHECK(failed == 0);
    CHECK_MESSAGE(tally.requests == 0, tally.requests, " requests for memory (", tally.bytes, " bytes)\n",
                  origins);

    // All of them reached the server.
    const auto arrived = (*gameServer)->Read(request.size() * std::size_t{kMeasuredFrames}, kWait);
    REQUIRE_MESSAGE(arrived.has_value(), (arrived ? "" : arrived.error().message));
    int different = 0;
    for (std::size_t at = 0; at < arrived->size(); at += request.size()) {
        const auto one = std::span(*arrived).subspan(at, request.size());
        different += std::ranges::equal(one, request) ? 0 : 1;
    }
    CHECK(different == 0);
}

TEST_CASE("[0000-CA-09] the counter sees each request for memory of its thread while it exists") {
    struct alignas(64) WideBlock {
        std::array<std::byte, 64> bytes{};
    };

    AllocationTally tally;
    {
        const AllocationCounter counter;
        const auto number = std::make_unique<std::uint64_t>(7);
        KeepAddress(number.get());
        const auto numbers = std::make_unique<std::uint32_t[]>(100);
        KeepAddress(numbers.get());
        const auto wide = std::make_unique<WideBlock>();
        KeepAddress(wide.get());
        tally = counter.Tally();
    }
    CHECK(tally.requests == 3);
    CHECK(tally.bytes == sizeof(std::uint64_t) + (100 * sizeof(std::uint32_t)) + sizeof(WideBlock));

    // On Linux and macOS, each of the 3 requests has its size and its call stack.
    const std::string origins = frame_allocations::DescribeCountedRequests();
    if constexpr (frame_allocations::kRecordsCallStacks) {
        CHECK(origins.starts_with("request 1 (8 bytes):\n  "));
        CHECK(origins.find("request 2 (400 bytes):\n  ") != std::string::npos);
        CHECK(origins.find("request 3 (64 bytes):\n  ") != std::string::npos);
        CHECK(origins.find("request 4") == std::string::npos);
    } else {
        CHECK(origins.empty());
    }

    // Without a counter nothing is counted, and a new counter starts from zero.
    const auto uncounted = std::make_unique<std::uint64_t>(8);
    KeepAddress(uncounted.get());
    AllocationTally fresh;
    {
        const AllocationCounter counter;
        fresh = counter.Tally();
    }
    CHECK(fresh.requests == 0);
    CHECK(fresh.bytes == 0);
}

// The control of the frame tests for SDL: in this program too, what SDL asks for on the thread of the frame
// is counted (CA-04 of specs/0004-visualizador/spec.md).
TEST_CASE("[0004-CA-04] the counter of the frame tests sees the memory that SDL asks for") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    AllocationTally tally;
    {
        const AllocationCounter counter;
        nexum::platform::ExerciseSdlMemory(256);
        tally = counter.Tally();
    }
    CHECK(tally.requests == 3);
    CHECK(tally.bytes == 4 * 256);
}
