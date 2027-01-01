#pragma once

#include <cstdint>
#include <span>

#include <SDL3/SDL.h>

#include "GpuResources.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// The pixels of a texture: `layers` images of the same size, one after the other, each row by row from the
// top. There are exactly width x height x layers of them, and their bytes fit in 32 bits.
struct TextureContent {
    SDL_GPUTextureType type = SDL_GPU_TEXTURETYPE_2D;
    TextureSize size;
    std::uint32_t layers = 1;
    std::span<const core::Rgba8> pixels;
};

// Creates a texture that the shaders sample, in RGBA with 8 bits per channel, and sends its pixels to the
// GPU. The copy runs on the GPU before any frame submitted later, so the texture is ready when a frame draws
// it.
[[nodiscard]] core::Result<GpuTexturePointer> UploadTexture(SDL_GPUDevice* device,
                                                            const TextureContent& content);

} // namespace nexum::render
