#include "Nexum/Render/TextureStack.hpp"

#include <algorithm>
#include <limits>
#include <string>

namespace nexum::render {

namespace {

constexpr core::Rgba8 kWhite{.r = 255, .g = 255, .b = 255, .a = 255};

// Whether the image stands for a texture that is missing.
[[nodiscard]] bool IsMissing(const core::Image& image) noexcept {
    return image.Pixels().empty();
}

[[nodiscard]] std::string SizeText(std::uint32_t width, std::uint32_t height) {
    return std::to_string(width) + "x" + std::to_string(height);
}

// The widest and the tallest of the images, and 1 x 1 when every one is missing.
[[nodiscard]] TextureSize LargestSize(std::span<const core::Image> images) noexcept {
    TextureSize size{.width = 1, .height = 1};
    for (const core::Image& image : images) {
        size.width = std::max(size.width, image.Width());
        size.height = std::max(size.height, image.Height());
    }
    return size;
}

[[nodiscard]] core::Result<void> CheckImage(const core::Image& image, std::size_t number, TextureSize stack) {
    if (IsMissing(image)) {
        return {};
    }
    const std::string name =
        "texture " + std::to_string(number) + " of the stack has " + SizeText(image.Width(), image.Height());
    if (image.Width() > TextureStack::kMaxSide || image.Height() > TextureStack::kMaxSide) {
        return core::MakeError(name + " pixels, more than " + std::to_string(TextureStack::kMaxSide) +
                               " on a side");
    }
    if (stack.width % image.Width() != 0 || stack.height % image.Height() != 0) {
        return core::MakeError(name + " pixels, which do not fit a whole number of times in the " +
                               SizeText(stack.width, stack.height) + " of the largest");
    }
    return {};
}

[[nodiscard]] core::Result<void> CheckBytes(TextureSize size, std::size_t layers) {
    // At most 256 layers of 16384 x 16384 pixels of 4 bytes, which fits in 64 bits.
    const std::uint64_t bytes = std::uint64_t{size.width} * size.height * layers * sizeof(core::Rgba8);
    if (bytes > std::numeric_limits<std::uint32_t>::max()) {
        return core::MakeError("a texture stack may have at most 4294967295 bytes, not " +
                               std::to_string(bytes));
    }
    return {};
}

// Adds the image as a layer of `size` pixels: each of its points as many times as it takes, in both
// directions.
void AppendLayer(std::vector<core::Rgba8>& pixels, const core::Image& image, TextureSize size) {
    if (IsMissing(image)) {
        pixels.insert(pixels.end(), std::size_t{size.width} * size.height, kWhite);
        return;
    }
    const std::uint32_t across = size.width / image.Width();
    const std::uint32_t down = size.height / image.Height();
    for (std::uint32_t y = 0; y < size.height; ++y) {
        for (std::uint32_t x = 0; x < size.width; ++x) {
            pixels.push_back(image.At(x / across, y / down));
        }
    }
}

} // namespace

core::Result<TextureStack> TextureStack::Create(std::span<const core::Image> images) {
    if (images.empty() || images.size() > kMaxLayers) {
        return core::MakeError("a texture stack must have between 1 and " + std::to_string(kMaxLayers) +
                               " textures, not " + std::to_string(images.size()));
    }
    const TextureSize size = LargestSize(images);
    for (std::size_t number = 0; number < images.size(); ++number) {
        if (auto valid = CheckImage(images[number], number, size); !valid) {
            return tl::unexpected(valid.error());
        }
    }
    if (auto valid = CheckBytes(size, images.size()); !valid) {
        return tl::unexpected(valid.error());
    }
    std::vector<core::Rgba8> pixels;
    pixels.reserve(std::size_t{size.width} * size.height * images.size());
    for (const core::Image& image : images) {
        AppendLayer(pixels, image, size);
    }
    return TextureStack(size, static_cast<std::uint32_t>(images.size()), std::move(pixels));
}

} // namespace nexum::render
