#include "TextureUpload.hpp"

#include <cstring>

#include "BufferUpload.hpp"
#include "GpuColor.hpp"

namespace nexum::render {

namespace {

[[nodiscard]] core::Result<GpuTexturePointer> CreateTexture(SDL_GPUDevice* device,
                                                            const TextureContent& content) {
    SDL_GPUTextureCreateInfo info{};
    info.type = content.type;
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    // A copy source must be a texture the GPU can sample.
    info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = content.size.width;
    info.height = content.size.height;
    info.layer_count_or_depth = content.layers;
    info.num_levels = 1;
    info.sample_count = SDL_GPU_SAMPLECOUNT_1;
    GpuTexturePointer texture(SDL_CreateGPUTexture(device, &info), ReleaseGpuTexture{device});
    if (!texture) {
        return tl::unexpected(SdlFailure("could not create the texture"));
    }
    return texture;
}

// Puts the pixels in a buffer the GPU can read, in the order of the content.
[[nodiscard]] core::Result<GpuTransferBufferPointer> FillUploadBuffer(SDL_GPUDevice* device,
                                                                      std::span<const core::Rgba8> pixels) {
    auto buffer =
        CreateUploadBuffer(device, static_cast<std::uint32_t>(pixels.size_bytes()), "upload buffer");
    if (!buffer) {
        return buffer;
    }
    void* const mapped = SDL_MapGPUTransferBuffer(device, buffer->get(), false);
    if (mapped == nullptr) {
        return tl::unexpected(SdlFailure("could not write the upload buffer"));
    }
    std::memcpy(mapped, pixels.data(), pixels.size_bytes());
    SDL_UnmapGPUTransferBuffer(device, buffer->get());
    return buffer;
}

// Copies each layer from its place in the buffer.
void RecordLayers(SDL_GPUCopyPass* copy, SDL_GPUTransferBuffer* buffer, SDL_GPUTexture* texture,
                  const TextureContent& content) noexcept {
    const auto layerBytes = static_cast<std::uint32_t>(content.pixels.size_bytes() / content.layers);
    for (std::uint32_t layer = 0; layer < content.layers; ++layer) {
        SDL_GPUTextureTransferInfo source{};
        source.transfer_buffer = buffer;
        source.offset = layer * layerBytes;
        source.pixels_per_row = content.size.width;
        source.rows_per_layer = content.size.height;
        SDL_GPUTextureRegion destination{};
        destination.texture = texture;
        destination.layer = layer;
        destination.w = content.size.width;
        destination.h = content.size.height;
        destination.d = 1;
        SDL_UploadToGPUTexture(copy, &source, &destination, false);
    }
}

[[nodiscard]] core::Result<void> SubmitUpload(SDL_GPUDevice* device, SDL_GPUTransferBuffer* buffer,
                                              SDL_GPUTexture* texture, const TextureContent& content) {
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
    RecordLayers(copy, buffer, texture, content);
    SDL_EndGPUCopyPass(copy);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        return tl::unexpected(SdlFailure("could not submit the upload"));
    }
    return {};
}

} // namespace

core::Result<GpuTexturePointer> UploadTexture(SDL_GPUDevice* device, const TextureContent& content) {
    auto texture = CreateTexture(device, content);
    if (!texture) {
        return texture;
    }
    const auto buffer = FillUploadBuffer(device, content.pixels);
    if (!buffer) {
        return tl::unexpected(buffer.error());
    }
    if (auto sent = SubmitUpload(device, buffer->get(), texture->get(), content); !sent) {
        return tl::unexpected(sent.error());
    }
    return texture;
}

} // namespace nexum::render
