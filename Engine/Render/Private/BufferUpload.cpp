#include "BufferUpload.hpp"

#include <cstring>
#include <limits>
#include <string>

#include "GpuColor.hpp"

namespace nexum::render {

namespace {

[[nodiscard]] std::uint64_t TotalSize(std::span<const BufferContent> contents) noexcept {
    std::uint64_t total = 0;
    for (const BufferContent& content : contents) {
        total += content.bytes.size();
    }
    return total;
}

// Puts every content in one buffer the GPU can read, one after the other, in order.
[[nodiscard]] core::Result<GpuTransferBufferPointer>
FillTransferBuffer(SDL_GPUDevice* device, std::span<const BufferContent> contents, std::uint32_t total) {
    auto buffer = CreateUploadBuffer(device, total, "upload buffer");
    if (!buffer) {
        return buffer;
    }
    auto* const mapped = static_cast<std::byte*>(SDL_MapGPUTransferBuffer(device, buffer->get(), false));
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure("could not write the upload buffer"));
    }
    std::size_t offset = 0;
    for (const BufferContent& content : contents) {
        std::memcpy(mapped + offset, content.bytes.data(), content.bytes.size());
        offset += content.bytes.size();
    }
    SDL_UnmapGPUTransferBuffer(device, buffer->get());
    return buffer;
}

} // namespace

core::Result<GpuBufferPointer> CreateGpuBuffer(SDL_GPUDevice* device, SDL_GPUBufferUsageFlags usage,
                                               std::uint32_t size, const char* what) {
    SDL_GPUBufferCreateInfo info{};
    info.usage = usage;
    info.size = size;
    GpuBufferPointer buffer(SDL_CreateGPUBuffer(device, &info), ReleaseGpuBuffer{device});
    if (!buffer) {
        return tl::unexpected(SdlFailure((std::string("could not create the ") + what).c_str()));
    }
    return buffer;
}

core::Result<GpuTransferBufferPointer> CreateUploadBuffer(SDL_GPUDevice* device, std::uint32_t size,
                                                          const char* what) {
    SDL_GPUTransferBufferCreateInfo info{};
    info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    info.size = size;
    GpuTransferBufferPointer buffer(SDL_CreateGPUTransferBuffer(device, &info),
                                    ReleaseGpuTransferBuffer{device});
    if (!buffer) {
        return tl::unexpected(SdlFailure((std::string("could not create the ") + what).c_str()));
    }
    return buffer;
}

core::Result<void> SubmitBufferUpload(SDL_GPUDevice* device, std::span<const BufferContent> contents) {
    const std::uint64_t total = TotalSize(contents);
    if (total > std::numeric_limits<std::uint32_t>::max()) {
        return core::MakeError("an upload to the GPU may have at most 4294967295 bytes, not " +
                               std::to_string(total));
    }
    auto transfer = FillTransferBuffer(device, contents, static_cast<std::uint32_t>(total));
    if (!transfer) {
        return tl::unexpected(transfer.error());
    }
    SDL_GPUCommandBuffer* const commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        return tl::unexpected(SdlFailure("could not start the GPU commands"));
    }
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        const core::Error error = SdlFailure("could not start the upload");
        SDL_CancelGPUCommandBuffer(commands);
        return tl::unexpected(error);
    }
    std::uint32_t offset = 0;
    for (const BufferContent& content : contents) {
        const auto size = static_cast<std::uint32_t>(content.bytes.size());
        const SDL_GPUTransferBufferLocation source{.transfer_buffer = transfer->get(), .offset = offset};
        const SDL_GPUBufferRegion destination{.buffer = content.buffer, .offset = 0, .size = size};
        SDL_UploadToGPUBuffer(copy, &source, &destination, false);
        offset += size;
    }
    SDL_EndGPUCopyPass(copy);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        return tl::unexpected(SdlFailure("could not submit the upload"));
    }
    return {};
}

core::Result<void> RecordBufferUpload(SDL_GPUDevice* device, SDL_GPUCommandBuffer* commands,
                                      SDL_GPUTransferBuffer* upload, const BufferContent& content,
                                      const char* what) {
    if (content.bytes.empty()) {
        return {};
    }
    void* const mapped = SDL_MapGPUTransferBuffer(device, upload, true);
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure((std::string("could not write ") + what).c_str()));
    }
    std::memcpy(mapped, content.bytes.data(), content.bytes.size());
    SDL_UnmapGPUTransferBuffer(device, upload);
    SDL_GPUCopyPass* const copy = SDL_BeginGPUCopyPass(commands);
    if (copy == nullptr) {
        return tl::unexpected(SdlFailure((std::string("could not start the copy of ") + what).c_str()));
    }
    const SDL_GPUTransferBufferLocation source{.transfer_buffer = upload, .offset = 0};
    const SDL_GPUBufferRegion destination{
        .buffer = content.buffer, .offset = 0, .size = static_cast<std::uint32_t>(content.bytes.size())};
    SDL_UploadToGPUBuffer(copy, &source, &destination, true);
    SDL_EndGPUCopyPass(copy);
    return {};
}

} // namespace nexum::render
