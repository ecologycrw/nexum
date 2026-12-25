#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "GpuFixture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/ExpectedGpuBackend.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::render::ClipRect;
using nexum::render::MeshStore;
using nexum::render::OffscreenTarget;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::SceneList;
using nexum::render::TargetSize;
using nexum::render::TextureHandle;
using nexum::render::TextureSampling;
using nexum::render::TextureStore;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::StartGpu;
using nexum::test_support::CheckExpectedGpuBackend;

namespace {

// What fills a whole list: every vertex, every index and every command, each command with its share of the
// indices, the first half of them with one texture and the second half with another.
struct FullFrame {
    std::vector<OverlayVertex> vertices;
    std::vector<OverlayIndex> indices;
    std::vector<OverlayCommand> commands;
};

FullFrame MakeFullFrame(TextureHandle firstHalf, TextureHandle secondHalf) {
    FullFrame frame;
    for (std::size_t number = 0; number < OverlayList::kMaxVertices; ++number) {
        const auto value = static_cast<float>(number % 64);
        frame.vertices.push_back(OverlayVertex{.position = Vec2{value, value},
                                               .uv = Vec2{0.5F, 0.5F},
                                               .color = Rgba8{.r = 255, .g = 255, .b = 255, .a = 255}});
    }
    for (std::size_t place = 0; place < OverlayList::kMaxIndices; ++place) {
        frame.indices.push_back(static_cast<OverlayIndex>(place % 65'536));
    }
    constexpr std::size_t kShare = OverlayList::kMaxIndices / OverlayList::kMaxCommands;
    for (std::size_t number = 0; number < OverlayList::kMaxCommands; ++number) {
        // Half of the commands reach the vertices above 65,535 through the offset.
        frame.commands.push_back(
            OverlayCommand{.texture = number < OverlayList::kMaxCommands / 2 ? firstHalf : secondHalf,
                           .clip = ClipRect{.x = 0, .y = 0, .width = 64, .height = 64},
                           .firstIndex = static_cast<std::uint32_t>(number * kShare),
                           .indexCount = static_cast<std::uint32_t>(kShare),
                           .vertexOffset = number % 2 == 0 ? 0U : 65'536U});
    }
    return frame;
}

// Fills the list with the whole frame. Returns whether every part was taken.
bool Fill(OverlayList& list, const FullFrame& frame) {
    bool taken = list.AddVertices(frame.vertices).has_value() && list.AddIndices(frame.indices).has_value();
    for (const OverlayCommand& command : frame.commands) {
        taken = taken && list.AddCommand(command).has_value();
    }
    return taken;
}

// C++ lets the compiler remove a request for memory whose memory is never used, and Clang does it in the
// optimized builds. Writing the address to a volatile object uses it, so the requests the test makes on
// purpose really happen.
const void* volatile gKeptAddress = nullptr;

void KeepAddress(const void* address) noexcept {
    gKeptAddress = address;
}

} // namespace

// INV-13: the list asks for its memory when it is created, and filling it again for each frame never does.
// Creating a list is the control: it shows that the counter sees the memory of the list.
TEST_CASE(
    "[0005-CA-05] filling a full overlay list again for a new frame asks for no memory, and creating one "
    "does") {
    const FullFrame frame =
        MakeFullFrame(TextureHandle{.index = 1, .generation = 1}, TextureHandle{.index = 2, .generation = 1});
    OverlayList list;
    REQUIRE(Fill(list, frame));
    REQUIRE(list.Vertices().size() == OverlayList::kMaxVertices);
    REQUIRE(list.Indices().size() == OverlayList::kMaxIndices);
    REQUIRE(list.Commands().size() == OverlayList::kMaxCommands);

    AllocationTally again;
    bool filled = false;
    {
        const AllocationCounter counter;
        for (int round = 0; round < 3; ++round) {
            list.Reset();
            filled = Fill(list, frame);
        }
        again = counter.Tally();
    }
    CHECK(filled);
    CHECK(list.Commands().size() == OverlayList::kMaxCommands);
    CHECK_MESSAGE(again.requests == 0, frame_allocations::DescribeCountedRequests());

    AllocationTally created;
    {
        const AllocationCounter counter;
        const OverlayList another;
        // An empty list still points at the start of each of its three blocks.
        KeepAddress(another.Vertices().data());
        KeepAddress(another.Indices().data());
        KeepAddress(another.Commands().data());
        created = counter.Tally();
    }
    // The vertices, the indices and the commands of the list, each at its capacity.
    CHECK(created.requests >= 3);
    CHECK(created.bytes >= OverlayList::kMaxVertices * sizeof(OverlayVertex) +
                               OverlayList::kMaxIndices * sizeof(OverlayIndex) +
                               OverlayList::kMaxCommands * sizeof(OverlayCommand));
}

namespace {

constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 100;

// What drawing a scene with an overlay needs: the stores and a target without a window.
struct DrawSetup {
    MeshStore meshes;
    TextureStore textures;
    OffscreenTarget target;
};

DrawSetup MakeDrawSetup(nexum::render::GpuDevice& device) {
    auto meshes = MeshStore::Create(device, 1);
    REQUIRE_MESSAGE(meshes.has_value(), (meshes ? "" : meshes.error().message));
    auto textures = TextureStore::Create(device, 2);
    REQUIRE_MESSAGE(textures.has_value(), (textures ? "" : textures.error().message));
    auto target = OffscreenTarget::Create(device, TargetSize{.width = 64, .height = 64});
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    return DrawSetup{std::move(*meshes), std::move(*textures), std::move(*target)};
}

// Fills the list with the whole frame again and draws it over the scene, `count` times. Returns how many
// frames failed: a plain number, so that keeping it asks for no memory.
int DrawFrames(DrawSetup& setup, const SceneList& scene, OverlayList& list, const FullFrame& frame,
               int count) {
    int failed = 0;
    for (int number = 0; number < count; ++number) {
        list.Reset();
        const bool drawn = Fill(list, frame) &&
                           setup.target.DrawScene(scene, setup.meshes, setup.textures, list).has_value();
        failed += drawn ? 0 : 1;
    }
    return failed;
}

} // namespace

// INV-13: the first frame with an overlay makes its pipeline and its buffers of the GPU, with room for a full
// list, and the frames after the warm-up ask for no memory, counting also what SDL asks for. The first frame
// is the control: it shows that the counter sees what the target asks of SDL for the overlay.
TEST_CASE("[0005-CA-05] after the first frame with a full overlay and the warm-up, drawing it again over the "
          "scene asks for no memory") {
    REQUIRE(frame_allocations::CountsSdlRequests());
    GpuFixture gpu = StartGpu();
    DrawSetup setup = MakeDrawSetup(gpu.device);
    // A smooth texture and a sharp one, so that every frame draws with both samplers of the overlay.
    const Image white(1, 1, Rgba8{.r = 255, .g = 255, .b = 255, .a = 255});
    const auto smooth = setup.textures.Upload(white, TextureSampling::Smooth);
    REQUIRE_MESSAGE(smooth.has_value(), (smooth ? "" : smooth.error().message));
    const auto sharp = setup.textures.Upload(white, TextureSampling::Sharp);
    REQUIRE_MESSAGE(sharp.has_value(), (sharp ? "" : sharp.error().message));
    const FullFrame frame = MakeFullFrame(*smooth, *sharp);
    OverlayList list;
    const SceneList scene(Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
    // The scene alone first, so that what the scenes need is made before the counter starts.
    REQUIRE(setup.target.DrawScene(scene, setup.meshes, setup.textures).has_value());

    AllocationTally first;
    int firstFailed = 0;
    {
        const AllocationCounter counter;
        firstFailed = DrawFrames(setup, scene, list, frame, 1);
        first = counter.Tally();
    }
    REQUIRE(firstFailed == 0);
    CHECK(first.requests > 0);
    // The warm-up starts after the GPU has run everything, so that its frames bring the lists of SDL to
    // their final size (GpuDevice::WaitForIdle).
    REQUIRE(gpu.device.WaitForIdle().has_value());
    REQUIRE(DrawFrames(setup, scene, list, frame, kWarmUpFrames) == 0);

    AllocationTally measured;
    int failed = 0;
    {
        const AllocationCounter counter;
        failed = DrawFrames(setup, scene, list, frame, kMeasuredFrames);
        measured = counter.Tally();
    }
    CHECK(failed == 0);
    CHECK(list.Commands().size() == OverlayList::kMaxCommands);
    CHECK_MESSAGE(measured.requests == 0, frame_allocations::DescribeCountedRequests());
}

// The second run of this program on Windows hides Vulkan and names direct3d12 in
// NEXUM_EXPECTED_GPU_BACKEND (tests/support/Direct3D12Run.cmake); the first run names no backend, and any
// backend passes.
TEST_CASE(
    "[0007-CA-02] the device opens on the GPU backend that the run names in NEXUM_EXPECTED_GPU_BACKEND") {
    const GpuFixture gpu = StartGpu();
    const auto checked = CheckExpectedGpuBackend(gpu.device.Description().backend);
    CHECK_MESSAGE(checked.has_value(), (checked ? "" : checked.error().message));
}
