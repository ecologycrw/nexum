#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::render {

// Creates a buffer of the GPU with `size` bytes for `usage`. `what` names it in the error.
[[nodiscard]] core::Result<GpuBufferPointer>
CreateGpuBuffer(SDL_GPUDevice* device, SDL_GPUBufferUsageFlags usage, std::uint32_t size, const char* what);

// The bytes that go to the start of a buffer of the GPU. The buffer has room for them.
struct BufferContent {
    SDL_GPUBuffer* buffer = nullptr;
    std::span<const std::byte> bytes;
};

// Copies each content into its buffer, through one transfer buffer and one copy pass. The copy runs on the
// GPU before any frame submitted later, so the buffers are ready when a frame draws them. The contents
// together must fit in 32 bits, and none is empty.
[[nodiscard]] core::Result<void> SubmitBufferUpload(SDL_GPUDevice* device,
                                                    std::span<const BufferContent> contents);

} // namespace nexum::render
