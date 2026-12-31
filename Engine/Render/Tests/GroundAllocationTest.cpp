#include <doctest/doctest.h>

#include <array>
#include <cstdint>

#include "AllocationCounter.hpp"
#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::LookAt;
using nexum::core::Mat4;
using nexum::core::Perspective;
using nexum::core::Rgba8;
using nexum::render::GroundDraw;
using nexum::render::GroundMeshHandle;
using nexum::render::MovingTextures;
using nexum::render::SceneList;
using nexum::render_tests::FlatGround;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::GroundScene;
using nexum::render_tests::GroundSetup;
using nexum::render_tests::kGroundBackground;
using nexum::render_tests::MakeGroundList;
using nexum::render_tests::MakeGroundSetup;
using nexum::render_tests::StartGpu;

namespace {

constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 100;

// The camera of a frame, which goes along the ground.
Mat4 CameraOf(int frame) {
    const DVec3 target{200.0 + frame, 200.0, 0.0};
    return Mat4{Perspective(0.6, 1.3, 60.0, 2000.0) *
                LookAt(target + DVec3{100.0, -300.0, 400.0}, target, DVec3{0.0, 0.0, 1.0})};
}

// Fills the list again with the ground, which moves a little more at each frame, and draws it, `count` times.
// Returns how many frames failed: a plain
// number, so that keeping it asks for no memory.
int DrawFrames(GroundSetup& setup, SceneList& list, const GroundDraw& ground,
               const std::array<GroundMeshHandle, 2>& parts, int count) {
    int failed = 0;
    for (int frame = 0; frame < count; ++frame) {
        list.Reset(kGroundBackground);
        list.SetViewProjection(CameraOf(frame));
        GroundDraw moved = ground;
        moved.movement = {.drift = static_cast<float>(frame) / 200.0F,
                          .waveHeight = 0.1F,
                          .wavePhase = static_cast<float>(frame) / 70.0F,
                          .wavePhasePerColumn = 0.3F};
        list.SetGround(moved);
        bool drawn = list.AddGroundPart(parts[0]).has_value() && list.AddGroundPart(parts[1]).has_value();
        drawn =
            drawn && setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds).has_value();
        if (!drawn) {
            ++failed;
        }
    }
    return failed;
}

} // namespace

// INV-13: the first scene with a ground makes its pipeline, and the frames after the warm-up ask for no
// memory, counting also what SDL asks for. The first frame is the control: it shows that the counter sees
// what the target asks of SDL for the ground. It is what the drawing gives to CA-22 of slice 10, which
// measures the whole frame of the map tool.
TEST_CASE(
    "after the first scene with a ground and the warm-up, drawing it again with another camera and with its "
    "textures farther asks for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    GroundScene scene{.ground = FlatGround(6, 6, {Image(2, 2, Rgba8{.r = 90, .g = 9, .b = 9, .a = 255})}),
                      .viewProjection = DMat4{1.0},
                      .squares = {}};
    scene.ground.moving.assign(scene.ground.bases.size(), MovingTextures::Both);
    SceneList list = MakeGroundList(setup, scene);
    const GroundDraw ground = list.Ground();
    REQUIRE(list.GroundParts().size() == 2);
    const std::array parts{list.GroundParts()[0], list.GroundParts()[1]};
    // An empty scene first, so that what every scene needs is made before the counter starts.
    REQUIRE(setup.target.DrawScene(SceneList(kGroundBackground), setup.meshes, setup.textures).has_value());

    AllocationTally first;
    int firstFailed = 0;
    {
        const AllocationCounter counter;
        firstFailed = DrawFrames(setup, list, ground, parts, 1);
        first = counter.Tally();
    }
    REQUIRE(firstFailed == 0);
    CHECK(first.requests > 0);
    // The warm-up starts after the GPU has run everything (GpuDevice::WaitForIdle).
    REQUIRE(gpu.device.WaitForIdle().has_value());
    REQUIRE(DrawFrames(setup, list, ground, parts, kWarmUpFrames) == 0);

    AllocationTally measured;
    int failed = 0;
    {
        const AllocationCounter counter;
        failed = DrawFrames(setup, list, ground, parts, kMeasuredFrames);
        measured = counter.Tally();
    }
    CHECK(failed == 0);
    CHECK_MESSAGE(measured.requests == 0, frame_allocations::DescribeCountedRequests());
}
