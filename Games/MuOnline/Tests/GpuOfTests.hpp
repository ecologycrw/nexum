#pragma once

// The video system and the device of the tests that draw without a window. With the driver of a real graphics
// card, opening a device takes longer than most cases take with it, and the memory detector makes it several
// times slower (P-0077). So, in a program with GpuOfTestsTest.cpp, the cases of one file use the same device,
// which is closed before the first case of another file, and after a case that failed. In a program without
// it, as the one of the memory of the frames, each case still opens its own.
//
// Only the device is shared: the stores, the targets and everything else that it makes belong to the case,
// which makes them and destroys them. The tests of the windows of MuClient open their video and their device
// with the code of the program, and no device of another file is open while they run.

#include <doctest/doctest.h>

#include <memory>
#include <utility>

#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"

namespace gpu_of_tests {

// In the order that the engine requires: the video first, and the device closed before it.
struct Gpu {
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;
};

// The device that waits for the next case of the same file, only in a program that keeps it.
struct KeptGpu {
    bool keeps = false;
    std::shared_ptr<Gpu> gpu;
};

[[nodiscard]] inline KeptGpu& Kept() {
    static KeptGpu kept;
    return kept;
}

// The device of the case that runs: the one that the file already has, or a new one.
[[nodiscard]] inline std::shared_ptr<Gpu> OpenGpu() {
    KeptGpu& kept = Kept();
    if (kept.gpu != nullptr) {
        return kept.gpu;
    }
    auto video = nexum::platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = nexum::render::GpuDevice::Create(*video, nexum::render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto gpu = std::make_shared<Gpu>(Gpu{.video = std::move(*video), .device = std::move(*device)});
    if (kept.keeps) {
        kept.gpu = gpu;
    }
    return gpu;
}

} // namespace gpu_of_tests
