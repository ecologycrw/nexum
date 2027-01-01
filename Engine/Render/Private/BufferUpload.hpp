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

// Creates a buffer that takes `size` bytes to the GPU. `what` names it in the error.
[[nodiscard]] core::Result<GpuTransferBufferPointer> CreateUploadBuffer(SDL_GPUDevice* device,
                                                                        std::uint32_t size, const char* what);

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

// Records, in the commands of a frame or of an upload, the copy of a content to its buffer, through `upload`,
// which has room for it. Both buffers cycle: when an earlier frame still reads one of them, SDL writes into
// another one, and that frame keeps what it had. An empty content copies nothing. `what` names it in the
// errors, as in "the bones of the scene". Asks for no memory once SDL has as many buffers as the frames that
// wait for the GPU need (INV-13).
[[nodiscard]] core::Result<void> RecordBufferUpload(SDL_GPUDevice* device, SDL_GPUCommandBuffer* commands,
                                                    SDL_GPUTransferBuffer* upload,
                                                    const BufferContent& content, const char* what);

} // namespace nexum::render
