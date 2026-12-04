#include "TextureRules.hpp"

#include <string>
#include <string_view>

namespace nexum::assets {

namespace {

using core::MakeError;
using core::Result;

// "2 by 3".
[[nodiscard]] std::string By(std::uint32_t width, std::uint32_t height) {
    return std::to_string(width) + " by " + std::to_string(height);
}

// A size of the texture from 1 by 1 to the size of the image.
[[nodiscard]] Result<void> CheckInsideImage(const TextureSize& size, std::string_view name,
                                            const core::Image& image) {
    if (size.width == 0 || size.height == 0 || size.width > image.Width() || size.height > image.Height()) {
        return MakeError("the " + std::string(name) + " size is " + By(size.width, size.height) +
                         ", outside 1 by 1 to " + By(image.Width(), image.Height()));
    }
    return {};
}

} // namespace

Result<void> CheckImageSides(std::uint32_t width, std::uint32_t height) {
    const auto inside = [](std::uint32_t side) { return side >= 1 && side <= kLargestTextureSide; };
    if (!inside(width) || !inside(height)) {
        return MakeError("the image has " + By(width, height) + " pixels, but each side goes from 1 to " +
                         std::to_string(kLargestTextureSide));
    }
    return {};
}

Result<void> CheckTexture(const Texture& texture) {
    if (auto sides = CheckImageSides(texture.image.Width(), texture.image.Height()); !sides) {
        return sides;
    }
    if (auto original = CheckInsideImage(texture.original, "original", texture.image); !original) {
        return original;
    }
    if (auto logical = CheckInsideImage(texture.logical, "logical", texture.image); !logical) {
        return logical;
    }
    if (texture.cutout && !texture.hasAlpha) {
        return MakeError("the cutout is on, but the texture has no alpha channel");
    }
    return {};
}

} // namespace nexum::assets
