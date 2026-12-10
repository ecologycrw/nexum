#pragma once

// The texture of the engine (.ktx2): a subset of KTX 2.0 (ADR 0044 and the plan of slice 3, "A textura
// (.ktx2)"), with a single image of RGBA of 8 bits, one level and no supercompression, so the tools of the
// Khronos Group open it too. A texture has a single way to be written, so reading a valid file and writing it
// again gives the same bytes. The reading accepts only this subset and refuses everything else with the exact
// reason (INV-12).
//
// The layout, all in little-endian, with the names of the KTX 2.0 specification:
// - 0: the identifier of KTX 2.0 and the header: vkFormat 37 (VK_FORMAT_R8G8B8A8_UNORM), typeSize 1, the
//   pixelWidth and the pixelHeight, from 1 to 16,384; pixelDepth 0, layerCount 0, faceCount 1, levelCount 1
//   and supercompressionScheme 0.
// - 48: the index: the data format descriptor at 104, with 92 bytes; the key/value data at 196, with 120
//   bytes; and no supercompression global data (offset and length 0).
// - 80: the level index: one level, at 316, with width × height × 4 bytes, uncompressed as well.
// - 104: the data format descriptor (Khronos Data Format 1.3): one basic block of 4 samples, red, green, blue
//   and alpha, of 8 bits each, in this order of the bytes; the primaries of BT.709, the linear transfer and
//   the alpha not premultiplied. Linear means the GPU uses the values as they are.
// - 196: the key/value data, sorted by key: KTXorientation "rd" (the first row is the top one), KTXwriter
//   "Nexum" and NexumTexture, 56 bytes: the data version (2); the options (2; bit 0, the source has an alpha
//   channel; bit 1, the texture has holes); the original size and the logical size (4 for each side); the
//   conversion version (4); and the SHA-256 of the source (32). Each entry is padded with zeros to 4 bytes.
// - 316: the pixels, row by row from the top, 4 bytes each: red, green, blue and alpha.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// The version of the data of the key NexumTexture that this Nexum writes and reads. It grows when the layout
// of that data changes.
inline constexpr std::uint16_t kTextureDataVersion = 1;
// The largest side of the image of a texture, in pixels.
inline constexpr std::uint32_t kLargestTextureSide = 16384;
// The bytes before the pixels, from the identifier to the end of the key/value data, which give the size and
// the origin of the texture.
inline constexpr std::size_t kTextureHeaderSize = 316;
// The largest file of a texture: the bytes before the pixels and an image of kLargestTextureSide on each
// side, 4 bytes per pixel.
inline constexpr std::size_t kLargestTextureFile =
    kTextureHeaderSize + (std::size_t{kLargestTextureSide} * kLargestTextureSide * 4);

struct TextureSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend bool operator==(const TextureSize&, const TextureSize&) = default;
};

struct Texture {
    // The pixels as the GPU gets them, row by row from the top-left corner. The image of a texture of a model
    // already comes enlarged.
    core::Image image;
    // The size of the image in the source, before it was enlarged. It fits in the image, from 1 pixel on each
    // side.
    TextureSize original;
    // The size that the game gives the texture, which may differ from the size of its pixels. It fits in the
    // image, from 1 pixel on each side.
    TextureSize logical;
    // Whether the source has an alpha channel, even when every pixel is opaque: the game may draw a texture
    // with an alpha channel in another way.
    bool hasAlpha = false;
    // Whether the source has pixels of very low alpha, which only a texture with an alpha channel has. The
    // mark does not change how the meshes are drawn: it serves the layers of the items, in a later milestone.
    bool hasHoles = false;
    // Grows when the same source starts to give another result.
    std::uint32_t conversionVersion = 0;
    // Of the whole source file.
    core::Sha256Digest source;

    friend bool operator==(const Texture&, const Texture&) = default;
};

// The bytes of the file. Refuses, with the reason, a texture that breaks a rule of the format: an image with
// a side of 0 or larger than kLargestTextureSide, an original or a logical size outside 1 × 1 to the size of
// the image, and the holes without an alpha channel.
[[nodiscard]] core::Result<std::vector<std::byte>> WriteTexture(const Texture& texture);

// Checks the whole file, in this order: the identifier, each field of the header, of the index and of the
// level index, with the size of the image checked before the size of its pixels; the data format descriptor,
// word by word; the key/value data, entry by entry; the pixels, which must all be there before any memory is
// asked for them; the bytes left over at the end; and then the rules of WriteTexture. Gives the first reason
// it found.
[[nodiscard]] core::Result<Texture> ParseTexture(std::span<const std::byte> bytes);

// The origin of the texture, from the start of its file: its first kTextureHeaderSize bytes, or more. Checks
// these bytes as ParseTexture does, and nothing after them. Gives the first reason it found.
[[nodiscard]] core::Result<Origin> ParseTextureOrigin(std::span<const std::byte> start);

} // namespace nexum::assets
