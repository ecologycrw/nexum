// Measures the new proof scenes of slice 10 on each system, before the owner approves their images (T26 of
// specs/0010-chao-em-3d/tasks.md): how many pixels of a capture differ from the proposed image, which the
// computer of the owner drew. It approves and refuses nothing: the tolerance of each scene comes from these
// numbers, and the tests of the visual proof take the place of this program when the images are approved.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <span>
#include <string>

#include "Mu/MapTool/GroundCapture.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/FailureReports.hpp"
#include "Nexum/Platform/Png.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"

namespace {

namespace core = nexum::core;
using core::Image;
using core::Rgba8;

// How many of the pixels beyond 1 level are written, each with its place.
constexpr int kMostWritten = 60;

class NoSink final : public nexum::debug::LogSink {
public:
    void Write(const nexum::debug::LogRecord& /*record*/) noexcept override {}
};

[[nodiscard]] int DifferenceOf(Rgba8 first, Rgba8 second) {
    return std::max({std::abs(int{first.r} - int{second.r}), std::abs(int{first.g} - int{second.g}),
                     std::abs(int{first.b} - int{second.b}), std::abs(int{first.a} - int{second.a})});
}

void Say(const std::string& text) {
    std::puts(("proof measure " + text).c_str());
}

void Measure(const std::string& name, const Image& capture, const Image& proposed) {
    if (capture.Width() != proposed.Width() || capture.Height() != proposed.Height()) {
        Say(name + ": the sizes differ");
        return;
    }
    int different = 0;
    int beyond = 0;
    int largest = 0;
    std::string places;
    for (std::uint32_t y = 0; y < capture.Height(); ++y) {
        for (std::uint32_t x = 0; x < capture.Width(); ++x) {
            const int difference = DifferenceOf(capture.At(x, y), proposed.At(x, y));
            different += difference > 0 ? 1 : 0;
            largest = std::max(largest, difference);
            if (difference > 1 && ++beyond <= kMostWritten) {
                places += " (" + std::to_string(x) + "," + std::to_string(y) + ":" +
                          std::to_string(difference) + ")";
            }
        }
    }
    Say(name + ": " + std::to_string(beyond) + " pixels beyond 1 level, " + std::to_string(different) +
        " different at all, the largest difference " + std::to_string(largest));
    if (beyond > 0) {
        Say(name + ", the pixels beyond:" + places);
    }
}

// Writes the capture to its folder, and measures it when it has an image in the other one.
void SaveAndMeasure(const std::string& name, const core::Result<Image>& capture,
                    const std::filesystem::path& captures, const std::filesystem::path& proposedImages) {
    if (!capture) {
        Say(name + ": no capture: " + capture.error().message);
        return;
    }
    if (const auto saved = nexum::platform::SavePng(*capture, captures / name); !saved) {
        Say(name + ": " + saved.error().message);
    }
    if (const auto proposed = nexum::platform::LoadPng(proposedImages / name); proposed) {
        Measure(name, *capture, *proposed);
    } else {
        Say(name + ": " + proposed.error().message);
    }
}

} // namespace

// visual_proof_measures CAPTURES PROPOSED [direct3d12]: writes the captures to the first folder, and measures
// each one that has an image in the second. A capture that fails says why, and does not stop the build.
int main(int argc, char* argv[]) {
    nexum::platform::WriteFailuresAsTextWhenAsked();
    const std::span<char*> arguments(argv, static_cast<std::size_t>(argc));
    if (arguments.size() != 3 && arguments.size() != 4) {
        Say("needs CAPTURES PROPOSED [direct3d12]");
        return 2;
    }
    const std::filesystem::path captures(arguments[1]);
    const std::filesystem::path proposed(arguments[2]);
    std::filesystem::create_directories(captures);

    NoSink sink;
    nexum::debug::Logger log(sink);
    const auto video = nexum::platform::VideoSystem::Start();
    if (!video) {
        Say("has no video: " + video.error().message);
        return 0;
    }
    nexum::render::GpuDeviceOptions options;
    if (arguments.size() == 4) {
        options.forcedBackend = nexum::render::GpuBackend::Direct3D12;
    }
    auto device = nexum::render::GpuDevice::Create(*video, options);
    if (!device) {
        Say("has no GPU: " + device.error().message);
        return 0;
    }
    const nexum::render::GpuDeviceDescription& gpu = device->Description();
    Say("drawn by " + gpu.adapterName + ", " + gpu.driverName + " " + gpu.driverVersion);
    SaveAndMeasure("0010-ground.png", mu::maptool::CaptureGroundProofScene(*device, log), captures, proposed);
    SaveAndMeasure("0010-map-tool.png",
                   mu::maptool::CaptureMapProofScene(*device, mu::maptool::MapProofCenter::GroundAndMap, log),
                   captures, proposed);
    return 0;
}
