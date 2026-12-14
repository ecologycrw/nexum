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
    // so a frame never calls it. The tests of the memory of the frames call it right before the frames of
    // their warm-up, for two lists of SDL 3.4.20 (the Metal backend, and the Vulkan one keeps its fences the
    // same way):
    // - the free fences, whose list grows when a fence comes back and finds it full, and reaches its final
    //   size only when every fence is free at once: after the wait, the first frame lets go of the fence its
    //   target still held, and nothing else holds one;
    // - the free command buffers, a stack that SDL takes from and gives back to on top. Each command buffer
    //   keeps lists of what it used, which grow the first time it is used for a kind of work, such as a
    //   pipeline with uniforms. After the wait, the frames take their command buffers from the top of that
    //   stack, and from the third frame on they take turns with the two that the first two frames took: a
    //   warm-up of three frames uses every command buffer the frames after it use.
    [[nodiscard]] core::Result<void> WaitForIdle();

private:
    struct State;
    friend struct GpuDeviceAccess;

    explicit GpuDevice(std::unique_ptr<State> state) noexcept;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::render
