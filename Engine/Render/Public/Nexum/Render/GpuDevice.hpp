#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuBackend.hpp"

namespace nexum::render {

// The largest side Direct3D 12 guarantees for a texture, and so for every texture and target of this module.
inline constexpr std::uint32_t kMaxTextureSide = 16384;

struct GpuDeviceOptions {
    // Empty: the backends are tried in the order of PreferredBackends. Set: only this one (the --gpu-driver
    // option).
    std::optional<GpuBackend> forcedBackend;
};

// What the device runs on, for the log and the reports.
struct GpuDeviceDescription {
    GpuBackend backend = GpuBackend::Vulkan;
    // The graphics card, such as "NVIDIA GeForce RTX 4070", "llvmpipe (LLVM 17.0.6, 256 bits)" or
    // "Microsoft Basic Render Driver".
    std::string adapterName;
    std::string driverName;
    std::string driverVersion;
};

// The connection to the graphics card. Everything the GPU draws or stores belongs to one device,
// and is destroyed before it.
class GpuDevice {
public:
    // The video system must be running for the whole life of the device.
    [[nodiscard]] static core::Result<GpuDevice> Create(const platform::VideoSystem& video,
                                                        const GpuDeviceOptions& options);

    GpuDevice(GpuDevice&& other) noexcept;
    GpuDevice& operator=(GpuDevice&& other) noexcept;
    GpuDevice(const GpuDevice&) = delete;
    GpuDevice& operator=(const GpuDevice&) = delete;
    ~GpuDevice();

    [[nodiscard]] const GpuDeviceDescription& Description() const noexcept;

    // Waits until the GPU has run every command sent to the device, and lets SDL take back what those
    // commands held: their command buffers, and the fences that no target still holds. It may ask for memory,
    // so a frame never calls it. The tests of the memory of the frames call it at the end of their warm-up,
    // before one more frame: SDL keeps the free fences in a list that grows when a fence comes back and finds
    // it full, and the list reaches its final size only when every fence is free at once, which the frames
    // alone reach only when the GPU happens to finish a frame before SDL looks at it (SDL 3.4.20, the Metal
    // and Vulkan backends).
    [[nodiscard]] core::Result<void> WaitForIdle();

private:
    struct State;
    friend struct GpuDeviceAccess;

    explicit GpuDevice(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
