// The draw bridge of the shell of slice 5 runs at every frame and asks for no memory after the first ones
// (INV-13): ImGui keeps its lists at the largest size it needed, the overlay holds a full frame from its
// creation, and a frame like the one before sends no texture to the store. The panel is drawn by the test,
// through the single header of the module (ADR 0049), on the real graphics card.
#include <doctest/doctest.h>

#include <utility>

#include "AllocationCounter.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/ExpectedGpuBackend.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;
using frame_allocations::DescribeCountedRequests;
using nexum::authoring::ToolShell;
using nexum::core::Result;
using nexum::debug::Logger;
using nexum::platform::PixelSize;
using nexum::platform::VideoSystem;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::OverlayList;
using nexum::render::TextureStore;
using nexum::test_support::CheckExpectedGpuBackend;
using nexum::test_support::MemoryLogSink;
using nexum::time::Seconds;

namespace {

constexpr PixelSize kTarget{.width = 640, .height = 480};
constexpr Seconds kFrameTime{1.0 / 60.0};
constexpr int kWarmUpFrames = 3;
constexpr int kMeasuredFrames = 100;

template <typename Value>
[[nodiscard]] Value Require(Result<Value> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

// One frame of the shell with a panel, a window of ImGui from (100, 100) to (300, 300) of the target, with a
// title, a line of text and a button, drawn into the overlay.
void PanelFrame(ToolShell& shell, TextureStore& textures, OverlayList& overlay) {
    shell.BeginFrame(kTarget, kFrameTime);
    ImGui::SetNextWindowPos(ImVec2{100.0F, 100.0F}, ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2{200.0F, 200.0F}, ImGuiCond_Always);
    ImGui::Begin("Panel");
    ImGui::TextUnformatted("The shell draws this panel.");
    (void)ImGui::Button("A button");
    ImGui::End();
    const auto drawn = shell.EndFrame(textures, overlay);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
}

} // namespace

TEST_CASE("[0005-CA-14] the draw bridge asks for no memory after the first frames") {
    const VideoSystem video = Require(VideoSystem::Start());
    GpuDevice device = Require(GpuDevice::Create(video, GpuDeviceOptions{}));
    TextureStore textures = Require(TextureStore::Create(device, 4));
    OverlayList overlay;
    MemoryLogSink sink;
    Logger log(sink);
    ToolShell shell(log);

    // The first frames build the atlas of the letters and send it to the store, and make the lists of ImGui.
    // The counter must see it, or frames with no request below would prove nothing.
    AllocationTally first;
    {
        const AllocationCounter counter;
        for (int frame = 0; frame < kWarmUpFrames; ++frame) {
            PanelFrame(shell, textures, overlay);
        }
        first = counter.Tally();
    }
    CHECK(first.requests > 0);
    REQUIRE(textures.Count() == 1);
    REQUIRE_FALSE(overlay.Commands().empty());

    AllocationTally measured;
    {
        const AllocationCounter counter;
        for (int frame = 0; frame < kMeasuredFrames; ++frame) {
            PanelFrame(shell, textures, overlay);
        }
        measured = counter.Tally();
    }
    INFO(DescribeCountedRequests());
    CHECK(measured.requests == 0);
    CHECK(measured.bytes == 0);
    CHECK(textures.Count() == 1);
}

// The second run of this program on Windows hides Vulkan and names direct3d12 in
// NEXUM_EXPECTED_GPU_BACKEND (tests/support/Direct3D12Run.cmake); the first run names no backend, and any
// backend passes.
TEST_CASE(
    "[0007-CA-02] the device opens on the GPU backend that the run names in NEXUM_EXPECTED_GPU_BACKEND") {
    const VideoSystem video = Require(VideoSystem::Start());
    const GpuDevice device = Require(GpuDevice::Create(video, GpuDeviceOptions{}));
    const Result<void> checked = CheckExpectedGpuBackend(device.Description().backend);
    CHECK_MESSAGE(checked.has_value(), (checked ? "" : checked.error().message));
}
