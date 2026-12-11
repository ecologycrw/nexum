#include "ClientStart.hpp"

#include <string>

#include "Nexum/Core/Assert.hpp"
#include "Nexum/Render/GpuBackend.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;

namespace {

constexpr nexum::debug::LogCategory kPlatform{"platform"};
constexpr nexum::debug::LogCategory kRender{"render"};

// "GPU backend vulkan on NVIDIA GeForce GTX 1060 6GB (driver NVIDIA 582.78)": the line CA-06 asks for.
[[nodiscard]] std::string Describe(const render::GpuDeviceDescription& gpu) {
    std::string line =
        "GPU backend " + std::string(render::ToString(gpu.backend)) + " on " +
        (gpu.adapterName.empty() ? std::string("a graphics card with no name") : gpu.adapterName);
    std::string driver = gpu.driverName;
    if (!gpu.driverVersion.empty()) {
        driver += (driver.empty() ? "" : " ") + gpu.driverVersion;
    }
    if (!driver.empty()) {
        line += " (driver " + driver + ")";
    }
    return line;
}

} // namespace

core::Result<platform::VideoSystem> StartVideo(nexum::debug::Logger& log) {
    auto video = platform::VideoSystem::Start();
    if (video) {
        log.Info(kPlatform, "video driver " + std::string(video->DriverName()));
    }
    return video;
}

core::Result<render::GpuDevice> CreateDevice(const platform::VideoSystem& video, const ClientOptions& options,
                                             nexum::debug::Logger& log) {
    auto device =
        render::GpuDevice::Create(video, render::GpuDeviceOptions{.forcedBackend = options.gpuBackend});
    if (device) {
        log.Info(kRender, Describe(device->Description()));
    }
    return device;
}

core::Result<platform::Window> OpenHiddenWindow(const platform::VideoSystem& video,
                                                platform::WindowOptions options, nexum::debug::Logger& log) {
    options.hidden = true;
    auto window = platform::Window::Open(video, options);
    if (window) {
        log.Info(kPlatform, "opened the window hidden, until its first frame is ready");
    }
    return window;
}

core::Result<void> ShowWithFirstFrame(platform::Window& window, nexum::debug::Logger& log,
                                      const std::function<core::Result<render::FrameOutcome>()>& present) {
    // A window already on the screen would show its black before the first frame.
    NEXUM_ASSERT(!window.IsVisible());
    auto hidden = present();
    if (!hidden) {
        return tl::unexpected(hidden.error());
    }
    if (*hidden == render::FrameOutcome::Shown) {
        log.Info(kRender, "drew the first frame into the hidden window");
        if (auto shown = window.Show(); !shown) {
            return shown;
        }
        log.Info(kPlatform, "showed the window with its first frame");
        return {};
    }
    // The measure of T26 on the owner's computer: Vulkan drew the frame 2 to 3 ms after the window was shown.
    log.Info(kRender,
             "the GPU backend draws nothing into a hidden window, so the window is shown just before its "
             "first frame");
    if (auto shown = window.Show(); !shown) {
        return shown;
    }
    log.Info(kPlatform, "showed the window");
    auto first = present();
    if (!first) {
        return tl::unexpected(first.error());
    }
    log.Info(kRender, *first == render::FrameOutcome::Shown ? "drew the first frame into the shown window"
                                                            : "the shown window skipped its first frame too");
    return {};
}

} // namespace mu::app
