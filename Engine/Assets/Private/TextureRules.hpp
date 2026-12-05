#pragma once

// The rules of a texture that the writing and the reading share (Nexum/Assets/Texture.hpp): what WriteTexture
// refuses is exactly what ParseTexture refuses after the layout, with the same reason.

#include <cstdint>

#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// Each side of the image goes from 1 to kLargestTextureSide. The reading checks it before it works out the
// size of the pixels.
[[nodiscard]] core::Result<void> CheckImageSides(std::uint32_t width, std::uint32_t height);

// Gives the first rule the texture breaks: the sides of the image, the original size, the logical size and
// the cutout without an alpha channel.
[[nodiscard]] core::Result<void> CheckTexture(const Texture& texture);

} // namespace nexum::assets
