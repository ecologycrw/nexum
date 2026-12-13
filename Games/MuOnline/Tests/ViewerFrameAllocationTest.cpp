// CA-17 of slice 4: once the model is shown and plays, the frames of the model viewer ask for no memory
// (INV-13), counting also what SDL asks for. Like those of the foundation screen (FrameAllocationTest.cpp),
// the frames are drawn without a window. Since slice 5, the window of MuClient gets its title once, before
// the first frame, so the frames do not give SDL a title to copy (CA-13 of slice 5).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "AllocationCounter.hpp"
#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"

namespace {

namespace assets = nexum::assets;
namespace platform = nexum::platform;
using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using mu::viewer::ModelViewer;
using nexum::time::Seconds;
using viewer_setup::Corner;

constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 1000;

// The frame times of the frame tests of the foundation screen, whose file has the first copy: frames with no
// tick, with one tick and with several, and one of 250 ms whose time above 5 ticks is dropped. 1000 frames
// are about 60 seconds, with a report of the ticks in the log every 5 seconds.
constexpr std::array<double, 8> kFrameTimes{0.016, 0.017, 0.033, 0.008, 0.041, 0.1, 0.25, 0.0167};

// A log output that keeps nothing but the number of messages, so that writing to the log asks for no memory.
// The frame tests of the foundation screen have the first copy of this; this is the second.
class CountingLogSink final : public nexum::debug::LogSink {
public:
    void Write(const nexum::debug::LogRecord& /*record*/) noexcept override { ++m_messages; }

    [[nodiscard]] std::uint64_t Messages() const noexcept { return m_messages; }

private:
    std::uint64_t m_messages = 0;
};

using Setup = viewer_setup::Setup<CountingLogSink>;

// The model of the screen tests, with a glowing triangle in front of the square, which takes a pipeline of
// its own: the square with its texture, the triangle with the checkerboard and the glowing one are drawn.
constexpr std::size_t kDrawnMeshes = 3;

[[nodiscard]] assets::Model FrameModel() {
    assets::Model model = viewer_setup::TestModel();
    model.materials.push_back(
        assets::ModelMaterial{.texture = "skin.jpg", .tags = mu::assets::kMaterialMayGlow});
    assets::ModelMesh glow;
    glow.material = static_cast<std::uint16_t>(model.materials.size() - 1);
    glow.vertices = {Corner(0.5F, -0.02F, 1.5F), Corner(1.0F, -0.02F, 1.5F), Corner(0.5F, -0.02F, 2.0F)};
    glow.indices = {0, 1, 2};
    model.meshes.push_back(glow);
    return model;
}

// What a person does with the viewer, one event every kEventPeriod frames, in this order and again: the
// other two clips, for one period each (the second has no keys and shows the reference pose, the third has 1
// key), and back to the first; the camera turned by dragging, nearer, farther and back where it started; the
// end of the clip and the light, each switched and back; a faster clip and back; and the pause, with a tick
// by the point.
constexpr int kEventPeriod = 25;
constexpr std::size_t kEventCount = 18;

[[nodiscard]] std::array<platform::Event, kEventCount> PersonEvents() {
    using platform::EventKind;
    using platform::Key;
    using viewer_setup::KeyEvent;
    return {KeyEvent(Key::Right),
            KeyEvent(Key::Right),
            KeyEvent(Key::Right),
            viewer_setup::MouseEvent(EventKind::MouseButtonPressed),
            viewer_setup::MoveEvent(nexum::core::Vec2{12.0F, -4.0F}),
            viewer_setup::MouseEvent(EventKind::MouseButtonReleased),
            viewer_setup::WheelEvent(1.0F),
            viewer_setup::WheelEvent(-1.0F),
            KeyEvent(Key::Home),
            KeyEvent(Key::E),
            KeyEvent(Key::E),
            KeyEvent(Key::L),
            KeyEvent(Key::L),
            KeyEvent(Key::Equals),
            KeyEvent(Key::KeypadMinus),
            KeyEvent(Key::Space),
            KeyEvent(Key::Period),
            KeyEvent(Key::Space)};
}

// The frames of the viewer, each one complete: the events of the person, the frame of the screen and its
// drawing without a window, which the frame of MuClient presents to its window instead.
class ViewerFrames {
public:
    ViewerFrames(ModelViewer& viewer, nexum::render::OffscreenTarget& target,
                 const nexum::render::MeshStore& meshes, const nexum::render::TextureStore& textures)
        : m_viewer(&viewer), m_target(&target), m_meshes(&meshes), m_textures(&textures),
          m_events(PersonEvents()) {}

    // Runs `count` frames and returns how many failed: a plain number, so that keeping it asks for no memory.
    [[nodiscard]] std::uint32_t Run(int count) {
        std::uint32_t failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            if (m_frames % kEventPeriod == 0) {
                const platform::Event& event = m_events[m_nextEvent];
                m_nextEvent = (m_nextEvent + 1) % m_events.size();
                if (m_viewer->OnEvent(event) != mu::viewer::ViewerAnswer::Continue) {
                    ++failed;
                }
            }
            const Seconds frameTime{kFrameTimes[m_nextTime]};
            m_nextTime = (m_nextTime + 1) % kFrameTimes.size();
            m_now += frameTime;
            const float frameBefore = m_viewer->Cursor().frame;
            const bool framed = m_viewer->Frame(m_now, frameTime, viewer_setup::kTarget).has_value() &&
                                m_target->DrawScene(m_viewer->Scene(), *m_meshes, *m_textures).has_value();
            if (!framed || m_viewer->Scene().Draws().size() != kDrawnMeshes) {
                ++failed;
            }
            if (m_viewer->Cursor().frame != frameBefore) {
                ++m_framesThatMoved;
            }
            m_clipsShown[m_viewer->Clip() % m_clipsShown.size()] = true;
            m_mostPipelines = std::max(m_mostPipelines, m_target->LastFrameStats().pipelineChanges);
            ++m_frames;
        }
        return failed;
    }

    // The frames whose drawing showed the clip at another frame than the frame before.
    [[nodiscard]] std::uint64_t FramesThatMoved() const noexcept { return m_framesThatMoved; }
    // Whether each clip of the model was shown.
    [[nodiscard]] bool ShowedEveryClip() const noexcept {
        return m_clipsShown[0] && m_clipsShown[1] && m_clipsShown[2];
    }
    // The most pipelines a frame bound.
    [[nodiscard]] std::uint32_t MostPipelines() const noexcept { return m_mostPipelines; }

private:
    ModelViewer* m_viewer;
    nexum::render::OffscreenTarget* m_target;
    const nexum::render::MeshStore* m_meshes;
    const nexum::render::TextureStore* m_textures;
    std::array<platform::Event, kEventCount> m_events;
    std::size_t m_nextEvent = 0;
    Seconds m_now{0.0};
    std::size_t m_nextTime = 0;
    std::uint64_t m_frames = 0;
    std::uint64_t m_framesThatMoved = 0;
    std::array<bool, 3> m_clipsShown{};
    std::uint32_t m_mostPipelines = 0;
};

} // namespace

// The counter sees the requests made through new and through the memory functions of SDL on the thread of the
// frame (the control is the last test case of FrameAllocationTest.cpp, in the same program). The workers have
// read the model before the measured frames, and what they ask for is not counted.
TEST_CASE(
    "[0004-CA-17] after 3 frames of warm-up, 1000 frames of the viewer playing a model ask for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    auto setup = viewer_setup::MakeSetup<CountingLogSink>(viewer_setup::BytesOf(FrameModel()));
    viewer_setup::WaitForTheModel(*setup);
    auto target = nexum::render::OffscreenTarget::Create(setup->device, viewer_setup::kTarget);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    ViewerFrames loop(*setup->viewer, *target, setup->meshes, setup->textures);
    // The last frame of the warm-up comes after the GPU has run everything, so that every fence of SDL is
    // free at once and its list reaches its final size (GpuDevice::WaitForIdle).
    REQUIRE(loop.Run(kWarmUpFrames - 1) == 0);
    REQUIRE(setup->device.WaitForIdle().has_value());
    REQUIRE(loop.Run(1) == 0);

    const std::uint64_t ticksBefore = setup->viewer->Ticks().ElapsedTicks();
    const std::uint64_t messagesBefore = setup->sink.Messages();
    const std::uint64_t movedBefore = loop.FramesThatMoved();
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
    // The measured frames went through every part of the frame: more than a thousand ticks, the reports of
    // the ticks in the log, the clip moving in many frames, each clip of the model, and the two pipelines of
    // its meshes, opaque and glowing, in a frame.
    CHECK(setup->viewer->Ticks().ElapsedTicks() - ticksBefore > 1000);
    CHECK(setup->sink.Messages() - messagesBefore >= 10);
    CHECK(loop.FramesThatMoved() - movedBefore > kMeasuredFrames / 4);
    CHECK(loop.ShowedEveryClip());
    CHECK(loop.MostPipelines() == 2);
}
