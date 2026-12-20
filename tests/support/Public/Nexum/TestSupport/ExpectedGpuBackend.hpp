#pragma once

// The GPU backend that a run of a test program asks its device to open on. On Windows, CTest runs each test
// program of the memory of the frames that uses the graphics card twice: once with the backend the computer
// picks, and once with Vulkan hidden and NEXUM_EXPECTED_GPU_BACKEND=direct3d12
// (tests/support/Direct3D12Run.cmake, P-0051). A case of each program checks the device against the variable,
// so that the second run fails when its device opens on another backend.

#include <filesystem>
#include <optional>
#include <string>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/EnvironmentPath.hpp"
#include "Nexum/Render/GpuBackend.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"

namespace nexum::test_support {

// The environment variable that names the backend the device of a run must open on, as --gpu-driver names it.
inline constexpr const char* kExpectedGpuBackendVariable = "NEXUM_EXPECTED_GPU_BACKEND";

// Whether a device that opened on `opened` is what this run asks for. A program without the variable, or with
// it empty, asks for no backend, and any backend passes. Otherwise, only the backend the variable names
// passes, and the error says which backend the device opened on and which one the run asks for, or that the
// value names no backend.
[[nodiscard]] inline core::Result<void> CheckExpectedGpuBackend(render::GpuBackend opened) {
    const std::optional<std::filesystem::path> value = platform::EnvironmentPath(kExpectedGpuBackendVariable);
    if (!value) {
        return {};
    }
    const core::Result<render::GpuBackend> expected = render::ParseGpuBackend(Utf8(*value));
    if (!expected) {
        return core::MakeError(std::string(kExpectedGpuBackendVariable) +
                               " names no GPU backend: " + expected.error().message);
    }
    if (opened != *expected) {
        return core::MakeError("the device opened on " + std::string(render::ToString(opened)) + ", but " +
                               kExpectedGpuBackendVariable + " asks for " +
                               std::string(render::ToString(*expected)));
    }
    return {};
}

} // namespace nexum::test_support
