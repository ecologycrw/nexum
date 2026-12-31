#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace nexum::render {

// The textures of a ground piled up, as the GPU reads them: one layer for each, all of the same size. It is
// made on the CPU, with no GPU, so a worker can make it, and GroundStore sends it.
class TextureStack {
public:
    // Every GPU takes at least this many layers, and it is all that one byte of a vertex can name.
    static constexpr std::size_t kMaxLayers = 256;
    static constexpr std::uint32_t kMaxSide = kMaxTextureSide;

    // The image n becomes the layer n. The stack is as wide as the widest image and as tall as the tallest
    // one, and a smaller image is enlarged to it by repeating each of its points, which shows the same colors
    // at the same places when the texture is drawn without smoothing. An empty image stands for a texture
    // that is missing, and its layer is white; when every one is missing, the stack has 1 x 1 pixels.
    //
    // Refuses, with the reason: no image, more than kMaxLayers of them, a side above kMaxSide, a side that
    // does not fit a whole number of times in that of the stack, and more bytes than an upload may have. All
    // of it is checked before the memory of the stack is asked for.
    [[nodiscard]] static core::Result<TextureStack> Create(std::span<const core::Image> images);

    // The size of every layer.
    [[nodiscard]] TextureSize Size() const noexcept { return m_size; }
    [[nodiscard]] std::uint32_t LayerCount() const noexcept { return m_layers; }

    // The pixels of the layers, one after the other, each row by row from the top.
    [[nodiscard]] std::span<const core::Rgba8> Pixels() const noexcept { return m_pixels; }

private:
    TextureStack(TextureSize size, std::uint32_t layers, std::vector<core::Rgba8> pixels) noexcept
        : m_size(size), m_layers(layers), m_pixels(std::move(pixels)) {}

    TextureSize m_size;
    std::uint32_t m_layers = 0;
    std::vector<core::Rgba8> m_pixels;
};

} // namespace nexum::render
