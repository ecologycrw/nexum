#include "TextureRules.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "Nexum/Core/Assert.hpp"

namespace muimport::formats {

namespace {

// The mark: "MUX" and the scale ("Marcador MUX").
constexpr std::array<std::byte, 3> kMark{std::byte{'M'}, std::byte{'U'}, std::byte{'X'}};
constexpr std::size_t kMarkSize = kMark.size() + 1;

[[nodiscard]] std::uint32_t LargestSide(std::uint32_t markScale) noexcept {
    return kLargestTextureSide * markScale;
}

// What allows the largest side, for the messages.
[[nodiscard]] std::string LimitSource(std::uint32_t markScale) {
    if (markScale == 1U) {
        return "without the mark MUX of scale 2 or 4";
    }
    return "by the mark MUX of scale " + std::to_string(markScale);
}

} // namespace

tl::unexpected<TextureRefusal> Refused(std::string message) {
    return tl::unexpected(TextureRefusal{.message = std::move(message), .originalRefusesToo = false});
}

tl::unexpected<TextureRefusal> RefusedLikeOriginal(std::string message) {
    return tl::unexpected(TextureRefusal{.message = std::move(message), .originalRefusesToo = true});
}

std::uint32_t ReadMarkScale(std::span<const std::byte> file) noexcept {
    if (file.size() < kMarkSize || !std::equal(kMark.begin(), kMark.end(), file.begin())) {
        return 1;
    }
    const auto scale = std::to_integer<std::uint32_t>(file[kMark.size()]);
    return scale == 2U || scale == 4U ? scale : 1U;
}

TextureResult<void> CheckTextureSide(std::uint32_t side, std::string_view what, std::uint32_t markScale) {
    if (side == 0) {
        return Refused("the " + std::string(what) + " of the texture is 0 pixels");
    }
    const std::uint32_t largest = LargestSide(markScale);
    if (side > largest) {
        return RefusedLikeOriginal("the " + std::string(what) + " of the texture is " + std::to_string(side) +
                                   " pixels, more than the " + std::to_string(largest) + " allowed " +
                                   LimitSource(markScale));
    }
    return {};
}

SourceTexture EnlargedTexture(TextureSize original, std::uint32_t markScale, nexum::core::Rgba8 border) {
    // The knowledge center also keeps each enlarged side within the limit of the mark. That limit is a power
    // of two, and CheckTextureSide keeps the sides within it, so the next power of two never passes it.
    const std::uint32_t width = std::bit_ceil(original.width);
    const std::uint32_t height = std::bit_ceil(original.height);
    NEXUM_ASSERT(width <= LargestSide(markScale) && height <= LargestSide(markScale));

    // The scale counts only when both enlarged sides reach it ("Marcador MUX", the exception).
    const std::uint32_t scale = width >= markScale && height >= markScale ? markScale : 1U;

    SourceTexture texture;
    texture.image = nexum::core::Image(width, height, border);
    texture.original = original;
    texture.logical = TextureSize{.width = width / scale, .height = height / scale};
    return texture;
}

} // namespace muimport::formats
