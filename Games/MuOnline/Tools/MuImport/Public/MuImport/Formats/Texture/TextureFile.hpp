#pragma once

// The texture files of the original game, as the knowledge center describes them
// (docs/specs/formatos/texturas-ozj-ozt.md, "Estrutura", "Ler a imagem" and "Aumentar até potência de 2"): a
// texture with transparency (.OZT) is a TGA of 32 bits after 4 bytes of prefix, and a texture without it
// (.OZJ) is a JPEG after 24 bytes. The content of the prefix does not matter, but its first 4 bytes may be
// the mark MUX, which raises the limit of the sides and divides the logical size. Every texture of a model is
// enlarged to powers of two, with the image of the file in the top-left corner.
//
// The reading gives the texture as the GPU will get it: RGBA, row by row from the top, so V = 0 is the top
// row and U = 0 the left column ("Sentido do U e do V"). The UVs of the meshes refer to the enlarged image
// and do not change.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// Why a reading refused a texture file, and whether the original game refuses it too. The knowledge center
// describes three such cases, which the importer counts apart from the failures (CA-12 of slice 3): a texture
// without transparency without a JPEG after its prefix, an image larger than the limit of the mark, and a
// texture with transparency without 32 bits per pixel. Every other refusal is a rule of the Nexum's own.
struct TextureRefusal {
    std::string message;
    bool originalRefusesToo = false;
};

// What the readings of a texture file give: a value, or why the file was refused. The reason is in `message`,
// as in the other readings.
template <typename Value>
using TextureResult = tl::expected<Value, TextureRefusal>;

// The largest side of a texture without the mark, in pixels. The mark multiplies it by its scale.
inline constexpr std::uint32_t kLargestTextureSide = 1024;
// A pixel of a texture with transparency with this alpha or less marks it as having holes. The mark does not
// turn a cutout on: the game cuts out every texture with transparency, with holes or without.
inline constexpr std::uint8_t kLargestHoleAlpha = 63;
// The bytes before the TGA of a texture with transparency, and the first byte of its pixels.
inline constexpr std::size_t kTgaTexturePrefixSize = 4;
inline constexpr std::size_t kTgaTexturePixelsStart = 22;
// The bytes before the JPEG of a texture without transparency.
inline constexpr std::size_t kJpegTexturePrefixSize = 24;

struct TextureSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TextureSize&, const TextureSize&) = default;
};

struct SourceTexture {
    // RGBA, row by row from the top-left corner, with each side enlarged to a power of two. The image of the
    // file fills the top-left corner, and the rest is the border: black and opaque in a texture without
    // transparency, black and transparent in one with it.
    nexum::core::Image image;
    // The size of the image in the file, before the enlargement.
    TextureSize original;
    // The enlarged size divided by the scale of the mark, which the game gives sprites, the interface and
    // part of the terrain. The meshes do not use it.
    TextureSize logical;
    // Whether the file has an alpha channel, which follows its kind: every texture with transparency has
    // one, even when all its pixels are opaque, and none without transparency has, because the original game
    // draws the two kinds in different ways (the plan of slice 3, "A textura (.ktx2)").
    bool hasAlpha = false;
    // Whether the texture has holes: a pixel of the image of the file has an alpha of kLargestHoleAlpha or
    // less. The border does not count, and a texture without an alpha channel never has holes.
    bool hasHoles = false;
};

// The scale of the mark at the start of a texture file: 2 or 4 when the file starts with "MUX" and one of
// them, and 1 otherwise, also for another value after "MUX".
[[nodiscard]] std::uint32_t ReadMarkScale(std::span<const std::byte> file) noexcept;

// Opens the bytes of a whole texture with transparency (.OZT), with an alpha channel. Refuses, with the
// reason, in this order: a file cut before the end of the header of the TGA; bits per pixel other than 32; a
// width or a height of 0 or larger than the limit of the mark; an identification; a palette; a type of image
// other than 2, true color without compression; a first pixel other than the bottom-left one; and pixels cut.
// The original game refuses too the bits per pixel other than 32 and a side larger than the limit, which come
// first, so such a file counts as refused like the original even with another unusual field. The original
// game ignores the identification, the palette, the type and the corner of the first pixel, but all its files
// have the values accepted here, and reading another one as it does could give a wrong image. The bytes after
// the pixels are accepted, as in the original game. Nothing is reserved for the image before its pixels are
// found in the file.
[[nodiscard]] TextureResult<SourceTexture> OpenTgaTexture(std::span<const std::byte> file);

// The JPEG inside the bytes of a whole texture without transparency (.OZJ): every byte after the prefix,
// whatever the prefix holds. Refuses, with the reason, a file cut before the first 2 bytes after the prefix,
// and one whose bytes after the prefix do not start as a JPEG does (FF D8). The original game refuses both
// too: it needs more than the 24 bytes of the prefix, and a JPEG after them.
[[nodiscard]] TextureResult<std::span<const std::byte>> JpegOfTexture(std::span<const std::byte> file);

// Opens the bytes of a whole texture without transparency (.OZJ): the JPEG after the prefix, with an alpha
// of 255 in every pixel, no alpha channel and no holes. The decoder reads the header first and stops at
// its first warning, which counts as a failure, as an error does; it uses its most accurate calculations and
// has limits of scans, of memory and of pixels. Refuses, with the reason, in this order: what JpegOfTexture
// refuses; an error or a warning of the decoder in the header; a JPEG that ends before its image, with only
// tables; a JPEG in CMYK or YCCK, which the decoder does not turn into RGB; a width or a height larger than
// the limit of the mark; and an error or a warning of the decoder in the image. Nothing is reserved for the
// image before the header gives its size and the size is checked. The original game refuses too what
// JpegOfTexture refuses and a side larger than the limit.
[[nodiscard]] TextureResult<SourceTexture> OpenJpegTexture(std::span<const std::byte> file);

} // namespace muimport::formats
