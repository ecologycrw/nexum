// The texture with transparency (.OZT), as the knowledge center describes it
// (docs/specs/formatos/texturas-ozj-ozt.md, "Estrutura" and "Ler a imagem"): 4 bytes of prefix and a TGA of
// 32 bits without compression, whose pixels start at byte 22, from the bottom row up.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "TextureRules.hpp"

namespace muimport::formats {

namespace {

using nexum::core::ByteReader;
using nexum::core::Rgba8;

// The places of the fields of the header in the whole file, after the prefix. The palette data (5 bytes from
// byte 7) and the position of the image (4 bytes from byte 12) do not change how the pixels are read.
constexpr std::size_t kIdentificationSizeAt = 4;
constexpr std::size_t kPaletteTypeAt = 5;
constexpr std::size_t kImageTypeAt = 6;
constexpr std::size_t kWidthAt = 16;
constexpr std::size_t kHeightAt = 18;
constexpr std::size_t kBitsPerPixelAt = 20;
constexpr std::size_t kDescriptorAt = 21;

// The values of every file of the original game: true color without compression, and 32 bits per pixel,
// blue, green, red and alpha.
constexpr std::uint8_t kTrueColorImageType = 2;
constexpr std::uint8_t kBitsPerPixel = 32;
constexpr std::size_t kBytesPerPixel = 4;
// The bits of the descriptor that move the first pixel from the bottom-left corner: to the right, and to the
// top.
constexpr std::uint8_t kRightToLeftBit = 0x10;
constexpr std::uint8_t kTopToBottomBit = 0x20;

// The border around the image of the file: black and transparent ("Aumentar até potência de 2").
constexpr Rgba8 kTransparentBorder{.r = 0, .g = 0, .b = 0, .a = 0};

// The byte at `offset`, which the caller has checked to be in the bytes.
[[nodiscard]] std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return std::to_integer<std::uint8_t>(bytes[offset]);
}

[[nodiscard]] std::uint16_t Uint16At(std::span<const std::byte> bytes, std::size_t offset) noexcept {
    return static_cast<std::uint16_t>(ByteAt(bytes, offset) | (ByteAt(bytes, offset + 1) << 8U));
}

[[nodiscard]] std::string_view FirstPixelCorner(std::uint8_t descriptor) noexcept {
    const bool right = (descriptor & kRightToLeftBit) != 0;
    if ((descriptor & kTopToBottomBit) != 0) {
        return right ? "top-right" : "top-left";
    }
    return right ? "bottom-right" : "bottom-left";
}

// The bits per pixel, checked as the original game checks them: it refuses the same files.
[[nodiscard]] TextureResult<void> CheckBitsPerPixel(std::span<const std::byte> file) {
    const std::uint8_t bitsPerPixel = ByteAt(file, kBitsPerPixelAt);
    if (bitsPerPixel != kBitsPerPixel) {
        return RefusedLikeOriginal("the TGA has " + std::to_string(bitsPerPixel) +
                                   " bits per pixel, and the original game reads only 32");
    }
    return {};
}

// The fields of the header that the original game ignores: the Nexum accepts only the values of the files of
// the original game, because reading another one as the original game does could give a wrong image
// ("Ler a imagem"). They are checked after the fields that the original game reads, so a file that it refuses
// counts as refused like the original even when one of these fields is unusual too.
[[nodiscard]] TextureResult<void> CheckIgnoredFields(std::span<const std::byte> file) {
    const std::uint8_t identificationSize = ByteAt(file, kIdentificationSizeAt);
    if (identificationSize != 0) {
        return Refused("the TGA has an identification of " + std::to_string(identificationSize) +
                       (identificationSize == 1 ? " byte" : " bytes") +
                       ", which the files of the original game do not have");
    }
    const std::uint8_t paletteType = ByteAt(file, kPaletteTypeAt);
    if (paletteType != 0) {
        return Refused("the TGA has a palette of type " + std::to_string(paletteType) +
                       ", which the files of the original game do not have");
    }
    const std::uint8_t imageType = ByteAt(file, kImageTypeAt);
    if (imageType != kTrueColorImageType) {
        return Refused("the TGA has the type of image " + std::to_string(imageType) +
                       ": the Nexum reads only the type 2, true color without compression, the one of the "
                       "files of the original game");
    }
    const std::uint8_t descriptor = ByteAt(file, kDescriptorAt);
    if ((descriptor & (kRightToLeftBit | kTopToBottomBit)) != 0) {
        return Refused("the first pixel of the TGA is in the " + std::string(FirstPixelCorner(descriptor)) +
                       " corner, and in the files of the original game it is in the bottom-left one");
    }
    return {};
}

} // namespace

TextureResult<SourceTexture> OpenTgaTexture(std::span<const std::byte> file) {
    const std::uint32_t markScale = ReadMarkScale(file);

    ByteReader reader(file);
    if (auto prefix = reader.Skip(kTgaTexturePrefixSize, "the prefix"); !prefix) {
        return Refused(std::move(prefix.error().message));
    }
    if (auto header = reader.Skip(kTgaTexturePixelsStart - kTgaTexturePrefixSize, "the header of the TGA");
        !header) {
        return Refused(std::move(header.error().message));
    }
    // From here on, the file has the 22 bytes of the prefix and of the header. First what the original game
    // reads, the bits per pixel and the sides, and then the fields it ignores.
    if (auto bits = CheckBitsPerPixel(file); !bits) {
        return tl::unexpected(bits.error());
    }
    const TextureSize size{.width = Uint16At(file, kWidthAt), .height = Uint16At(file, kHeightAt)};
    if (auto width = CheckTextureSide(size.width, "width", markScale); !width) {
        return tl::unexpected(width.error());
    }
    if (auto height = CheckTextureSide(size.height, "height", markScale); !height) {
        return tl::unexpected(height.error());
    }
    if (auto ignored = CheckIgnoredFields(file); !ignored) {
        return tl::unexpected(ignored.error());
    }

    // At most 4,096 × 4,096 pixels of 4 bytes, so the product fits in a std::size_t on every system. The
    // pixels are found in the file before the image asks for its memory.
    const std::size_t pixelCount = static_cast<std::size_t>(size.width) * size.height;
    auto pixels = reader.ReadBytes(pixelCount * kBytesPerPixel, "the pixels");
    if (!pixels) {
        return Refused(std::move(pixels.error().message));
    }

    SourceTexture texture = EnlargedTexture(size, markScale, kTransparentBorder);
    texture.hasAlpha = true;
    // The rows come from the bottom one up, and each pixel as blue, green, red and alpha.
    std::size_t at = 0;
    for (std::uint32_t row = 0; row < size.height; ++row) {
        const std::uint32_t y = size.height - 1 - row;
        for (std::uint32_t x = 0; x < size.width; ++x) {
            const Rgba8 pixel{.r = ByteAt(*pixels, at + 2),
                              .g = ByteAt(*pixels, at + 1),
                              .b = ByteAt(*pixels, at),
                              .a = ByteAt(*pixels, at + 3)};
            texture.image.At(x, y) = pixel;
            if (pixel.a <= kLargestCutoutAlpha) {
                texture.cutout = true;
            }
            at += kBytesPerPixel;
        }
    }
    return texture;
}

} // namespace muimport::formats
