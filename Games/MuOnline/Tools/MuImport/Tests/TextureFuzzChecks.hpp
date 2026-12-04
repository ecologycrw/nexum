#pragma once

// What the fuzz targets of the two texture files (CA-14 of slice 3) check: any bytes give a texture or a
// refusal with a reason, never a crash. Each texture that a reading accepts keeps the promises of the reading
// (TextureFile.hpp), and is then converted, written in the format of the engine and read back, which must
// give the same texture: the conversion promises a texture that passes the rules of the writing
// (TextureConversion.hpp).

#include <bit>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <utility>

#include "MuImport/Convert/TextureConversion.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::tests {

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
inline void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// From 1 pixel on each side to the size of the image.
inline void RequireInsideImage(const formats::TextureSize& size, const nexum::core::Image& image) {
    Require(size.width >= 1 && size.height >= 1);
    Require(size.width <= image.Width() && size.height <= image.Height());
}

// The image, enlarged to powers of two of at most 4,096 pixels, with the image of the file in the top-left
// corner and the border of the kind of the file in the rest. A texture with an alpha channel turns the cutout
// on when a pixel of the image of the file has a low alpha; one without has only opaque pixels and no cutout.
inline void RequireReadingPromises(const formats::SourceTexture& texture, bool hasAlpha) {
    const nexum::core::Image& image = texture.image;
    constexpr std::uint32_t kLargestEnlargedSide = formats::kLargestTextureSide * 4U;
    Require(std::has_single_bit(image.Width()) && image.Width() <= kLargestEnlargedSide);
    Require(std::has_single_bit(image.Height()) && image.Height() <= kLargestEnlargedSide);
    RequireInsideImage(texture.original, image);
    RequireInsideImage(texture.logical, image);
    Require(texture.hasAlpha == hasAlpha);

    const nexum::core::Rgba8 border{
        .r = 0, .g = 0, .b = 0, .a = static_cast<std::uint8_t>(hasAlpha ? 0 : 255)};
    bool lowAlpha = false;
    for (std::uint32_t y = 0; y < image.Height(); ++y) {
        for (std::uint32_t x = 0; x < image.Width(); ++x) {
            const nexum::core::Rgba8 pixel = image.At(x, y);
            if (x >= texture.original.width || y >= texture.original.height) {
                Require(pixel == border);
                continue;
            }
            Require(hasAlpha || pixel.a == 255);
            if (pixel.a <= formats::kLargestCutoutAlpha) {
                lowAlpha = true;
            }
        }
    }
    Require(texture.cutout == lowAlpha);
}

// Checks what a reading gave for `file`: a refusal has a reason; a texture keeps the promises of the reading,
// and is converted, written and read back the same.
inline void CheckOpenedTexture(nexum::core::Result<formats::SourceTexture> opened,
                               std::span<const std::byte> file, bool hasAlpha) {
    if (!opened) {
        Require(!opened.error().message.empty());
        return;
    }
    RequireReadingPromises(*opened, hasAlpha);
    const nexum::assets::Texture converted =
        convert::ConvertTexture(std::move(*opened), nexum::core::Sha256Of(file));
    const auto written = nexum::assets::WriteTexture(converted);
    Require(written.has_value());
    const auto readBack = nexum::assets::ParseTexture(*written);
    Require(readBack.has_value() && *readBack == converted);
}

} // namespace muimport::tests
