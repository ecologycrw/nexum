// CA-22 of slice 10 (INV-13), for what the GPU is asked: the frames that draw a ground ask for no memory
// while the camera goes along it, its textures move and its parts come into view and leave it. It counts also
// what SDL asks for. The whole frame of a program with a ground is measured by the tests of the game.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "AllocationCounter.hpp"
#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::LookAt;
using nexum::core::Mat4;
using nexum::core::Perspective;
using nexum::core::Rgba8;
using nexum::render::GroundDraw;
using nexum::render::GroundMeshHandle;
using nexum::render::GroundVertex;
using nexum::render::kFrameStatsEnabled;
using nexum::render::MovingTextures;
using nexum::render::SceneList;
using nexum::render_tests::FlatGround;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::GroundSetup;
using nexum::render_tests::kCellSide;
using nexum::render_tests::kGroundBackground;
using nexum::render_tests::MakeGroundSetup;
using nexum::render_tests::StartGpu;
using nexum::render_tests::Taken;
using nexum::render_tests::TestGround;

namespace {

constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 1000;

// The ground has one part for each row of cells.
constexpr std::uint32_t kColumns = 6;
constexpr std::size_t kParts = 12;

// How many parts a frame has in view, from none to all of them, and the first one.
struct PartsInView {
    std::size_t first = 0;
    std::size_t count = 0;
};

// Parts come and go at both ends, and the first of these frames has none.
PartsInView PartsOf(int frame) {
    const auto number = static_cast<std::size_t>(frame);
    const std::size_t first = (number / 7) % kParts;
    return {.first = first, .count = std::min(number % (kParts + 1), kParts - first)};
}

// A ground on the GPU, drawn again and again.
struct DrawnGround {
    GroundSetup& setup;
    std::vector<GroundMeshHandle> parts;
    GroundDraw ground;
    SceneList list{kGroundBackground};
    // In plain numbers, so that counting asks for no memory: the frames in which a part came into view, those
    // in which one left it, and the ones that the GPU was not asked to draw as they were.
    int came = 0;
    int went = 0;
    int wrong = 0;
    PartsInView before;

    explicit DrawnGround(GroundSetup& stores) : setup(stores) {
        TestGround flat = FlatGround(kColumns, static_cast<std::uint32_t>(kParts),
                                     {Image(2, 2, Rgba8{.r = 90, .g = 9, .b = 9, .a = 255})});
        flat.moving.assign(flat.bases.size(), MovingTextures::Both);
        ground =
            GroundDraw{.textures = Taken(setup.grounds.UploadTextures(
                           Taken(nexum::render::TextureStack::Create(flat.textures)))),
                       .light = Taken(setup.grounds.UploadLight(nexum::render_tests::LightSize(flat),
                                                                nexum::render_tests::LightColors(flat)))};
        const std::vector<GroundVertex> vertices = nexum::render_tests::GroundVertices(flat);
        const std::span<const GroundVertex> all(vertices);
        constexpr std::size_t kVerticesInARow = std::size_t{kColumns} * 4;
        REQUIRE(all.size() == kParts * kVerticesInARow);
        std::vector<std::span<const GroundVertex>> rows;
        for (std::size_t row = 0; row < kParts; ++row) {
            rows.push_back(all.subspan(row * kVerticesInARow, kVerticesInARow));
        }
        parts = Taken(setup.grounds.UploadMeshes(rows));
    }

    // Fills the list again and draws it: the camera is farther along the ground and the textures farther than
    // in the frame before. Says whether the frame was good: a plain answer, so that keeping it asks for no
    // memory.
    bool Draw(int frame, PartsInView inView) {
        list.Reset(kGroundBackground);
        const DVec3 target{200.0 + (frame % 200), 300.0, 0.0};
        list.SetViewProjection(
            Mat4{Perspective(0.6, 1.3, 60.0, 2000.0) *
                 LookAt(target + DVec3{100.0, -300.0, 400.0}, target, DVec3{0.0, 0.0, 1.0})});
        ground.movement = {.drift = static_cast<float>(frame % 200) / 200.0F,
                           .waveHeight = 0.1F,
                           .wavePhase = static_cast<float>(frame % 70) / 70.0F,
                           .wavePhasePerColumn = 0.3F};
        list.SetGround(ground);
        bool good = true;
        for (const GroundMeshHandle part : std::span(parts).subspan(inView.first, inView.count)) {
            good = list.AddGroundPart(part).has_value() && good;
        }
        good = setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds).has_value() && good;
        const std::uint32_t drawn = setup.target.LastFrameStats().ground.draws;
        wrong += kFrameStatsEnabled && drawn != inView.count ? 1 : 0;
        came +=
            inView.first < before.first || inView.first + inView.count > before.first + before.count ? 1 : 0;
        went +=
            inView.first > before.first || inView.first + inView.count < before.first + before.count ? 1 : 0;
        before = inView;
        return good;
    }

    // Draws `count` frames with the same parts in view, and returns how many failed.
    int DrawAgain(int count, PartsInView inView) {
        int failed = 0;
        for (int frame = 0; frame < count; ++frame) {
            failed += Draw(frame, inView) ? 0 : 1;
        }
        return failed;
    }
};

// What the frame asks for.
AllocationTally CountTheFrame(DrawnGround& drawn, PartsInView inView) {
    AllocationTally tally;
    bool good = false;
    {
        const AllocationCounter counter;
        good = drawn.Draw(0, inView);
        tally = counter.Tally();
    }
    REQUIRE(good);
    return tally;
}

} // namespace

// The first scene with a ground makes its pipeline, and SDL keeps a list of the buffers of a frame, which
// grows when a frame has more parts of a ground than the ones before it: both ask for memory, before the
// measured frames. They are also the controls: the counter sees what the ground itself asks of SDL.
TEST_CASE(
    "[0010-CA-22] after the first scene with a ground and the warm-up with all of its parts, 1000 frames "
    "that draw it with another camera, with its textures farther and with its parts coming and going ask "
    "for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    DrawnGround drawn(setup);
    // An empty scene first, so that what every scene needs is made before the counter starts.
    REQUIRE(setup.target.DrawScene(SceneList(kGroundBackground), setup.meshes, setup.textures).has_value());

    constexpr PartsInView kOnePart{.first = 0, .count = 1};
    constexpr PartsInView kAllParts{.first = 0, .count = kParts};
    CHECK(CountTheFrame(drawn, kOnePart).requests > 0);
    // The warm-up starts after the GPU has run everything (GpuDevice::WaitForIdle).
    REQUIRE(gpu.device.WaitForIdle().has_value());
    REQUIRE(drawn.DrawAgain(kWarmUpFrames, kOnePart) == 0);
    CHECK(CountTheFrame(drawn, kAllParts).requests > 0);
    REQUIRE(drawn.DrawAgain(kWarmUpFrames, kAllParts) == 0);

    drawn.came = 0;
    drawn.went = 0;
    AllocationTally measured;
    int failed = 0;
    {
        const AllocationCounter counter;
        for (int frame = 0; frame < kMeasuredFrames; ++frame) {
            failed += drawn.Draw(frame, PartsOf(frame)) ? 0 : 1;
        }
        measured = counter.Tally();
    }
    CHECK(failed == 0);
    CHECK_MESSAGE(measured.requests == 0, measured.requests, " requests for memory (", measured.bytes,
                  " bytes)\n", frame_allocations::DescribeCountedRequests());
    CHECK(drawn.wrong == 0);
    CHECK(drawn.came > kMeasuredFrames / 2);
    CHECK(drawn.went > kMeasuredFrames / 20);

    // The ground is in the picture with its parts, and only the background without them.
    REQUIRE(drawn.Draw(0, kAllParts));
    const Image with = Taken(setup.target.ReadImage());
    REQUIRE(drawn.Draw(0, {}));
    const Image without = Taken(setup.target.ReadImage());
    CHECK(with.At(with.Width() / 2, with.Height() / 2) == Rgba8{.r = 90, .g = 9, .b = 9, .a = 255});
    CHECK(without.At(without.Width() / 2, without.Height() / 2) == kGroundBackground);
}
