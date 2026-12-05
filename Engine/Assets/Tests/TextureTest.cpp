// The texture of the engine (.ktx2) (CA-10 of slice 3): the 332 bytes of a texture of 2 by 2, fixed by hand
// from the layout of the plan of slice 3 ("A textura (.ktx2)"), the KTX 2.0 specification and the Khronos
// Data Format 1.3; the way back; each refusal of the reading with its exact reason; and the writer, which
// refuses the same textures with the same reasons.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::kTextureHeaderSize;
using nexum::assets::Origin;
using nexum::assets::ParseTexture;
using nexum::assets::ParseTextureOrigin;
using nexum::assets::Texture;
using nexum::assets::TextureSize;
using nexum::assets::WriteTexture;
using nexum::core::Image;
using nexum::core::Rgba8;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

void Append(Bytes& bytes, const Bytes& more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

// The letters of a key or of a text value and the NUL that ends it.
void AppendText(Bytes& bytes, std::string_view text) {
    for (const char letter : text) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
    bytes.push_back(std::byte{0x00});
}

// A texture of 2 by 2 of the engine's own, with a pixel of other bytes in each corner, an alpha channel and
// the cutout on; an original size of 1 by 2 and a logical size of 2 by 2, as an image enlarged to the right.
[[nodiscard]] Texture SmallTexture() {
    Texture texture;
    texture.image = Image(2, 2);
    texture.image.At(0, 0) = Rgba8{.r = 0x11, .g = 0x12, .b = 0x13, .a = 0x14};
    texture.image.At(1, 0) = Rgba8{.r = 0x21, .g = 0x22, .b = 0x23, .a = 0x24};
    texture.image.At(0, 1) = Rgba8{.r = 0x31, .g = 0x32, .b = 0x33, .a = 0x34};
    texture.image.At(1, 1) = Rgba8{.r = 0x41, .g = 0x42, .b = 0x43, .a = 0x44};
    texture.original = TextureSize{.width = 1, .height = 2};
    texture.logical = TextureSize{.width = 2, .height = 2};
    texture.hasAlpha = true;
    texture.cutout = true;
    texture.conversionVersion = 3;
    texture.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
    return texture;
}

// Where the fields of SmallTextureBytes are, for the refusals.
constexpr std::size_t kVkFormatAt = 12;
constexpr std::size_t kTypeSizeAt = 16;
constexpr std::size_t kWidthAt = 20;
constexpr std::size_t kHeightAt = 24;
constexpr std::size_t kPixelDepthAt = 28;
constexpr std::size_t kLayerCountAt = 32;
constexpr std::size_t kFaceCountAt = 36;
constexpr std::size_t kLevelCountAt = 40;
constexpr std::size_t kSupercompressionAt = 44;
constexpr std::size_t kDfdOffsetAt = 48;
constexpr std::size_t kDfdLengthAt = 52;
constexpr std::size_t kKvdOffsetAt = 56;
constexpr std::size_t kKvdLengthAt = 60;
constexpr std::size_t kSgdOffsetAt = 64;
constexpr std::size_t kSgdLengthAt = 72;
constexpr std::size_t kLevelOffsetAt = 80;
constexpr std::size_t kLevelLengthAt = 88;
constexpr std::size_t kLevelUncompressedAt = 96;
constexpr std::size_t kDfdTotalSizeAt = 104;
constexpr std::size_t kDfdVersionAt = 112;
constexpr std::size_t kPrimariesAt = 117;
constexpr std::size_t kTransferAt = 118;
constexpr std::size_t kAlphaFlagsAt = 119;
constexpr std::size_t kBytesPlane0At = 124;
constexpr std::size_t kRedUpperAt = 144;
constexpr std::size_t kAlphaChannelAt = 183;
constexpr std::size_t kOrientationSizeAt = 196;
constexpr std::size_t kOrientationKeyAt = 200;
constexpr std::size_t kOrientationValueAt = 215;
constexpr std::size_t kOrientationPaddingAt = 218;
constexpr std::size_t kWriterKeyAt = 224;
constexpr std::size_t kWriterValueAt = 234;
constexpr std::size_t kNexumSizeAt = 240;
constexpr std::size_t kNexumKeyAt = 244;
constexpr std::size_t kDataVersionAt = 257;
constexpr std::size_t kOptionsAt = 259;
constexpr std::size_t kOriginalAt = 261;
constexpr std::size_t kLogicalAt = 269;
constexpr std::size_t kNexumPaddingAt = 313;
constexpr std::size_t kPixelsAt = 316;
constexpr std::size_t kSmallTextureSize = 332;

// SmallTexture, byte by byte: the header, the index at 48, the level index at 80, the data format descriptor
// at 104, the key/value data at 196 and the pixels at 316, 332 bytes in all.
[[nodiscard]] Bytes SmallTextureBytes() {
    Bytes bytes = Make({
        0xAB,
        0x4B,
        0x54,
        0x58,
        0x20,
        0x32,
        0x30,
        0xBB,
        0x0D,
        0x0A,
        0x1A,
        0x0A, // «KTX 20», CR, LF, 1A, LF
        0x25,
        0x00,
        0x00,
        0x00,
        0x01,
        0x00,
        0x00,
        0x00, // vkFormat 37 (R8G8B8A8_UNORM), typeSize 1
        0x02,
        0x00,
        0x00,
        0x00,
        0x02,
        0x00,
        0x00,
        0x00, // 2 by 2 pixels
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // pixelDepth 0, layerCount 0
        0x01,
        0x00,
        0x00,
        0x00,
        0x01,
        0x00,
        0x00,
        0x00, // faceCount 1, levelCount 1
        0x00,
        0x00,
        0x00,
        0x00, // supercompressionScheme 0

        0x68,
        0x00,
        0x00,
        0x00,
        0x5C,
        0x00,
        0x00,
        0x00, // the data format descriptor at 104, 92 bytes
        // The key/value data at 196, 120 bytes. The 196 is written in decimal, because its hexadecimal form
        // is a term that the red line keeps out of the engine (INV-03).
        196,
        0x00,
        0x00,
        0x00,
        0x78,
        0x00,
        0x00,
        0x00, //
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // no supercompression global data: offset 0
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // and length 0

        0x3C,
        0x01,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // level 0 at 316,
        0x10,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // with 16 bytes,
        0x10,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 16 of them uncompressed

        0x5C,
        0x00,
        0x00,
        0x00, // dfdTotalSize 92
        0x00,
        0x00,
        0x00,
        0x00, // Khronos, the basic block
        0x02,
        0x00,
        0x58,
        0x00, // version 2 (1.3), 88 bytes in the block
        0x01,
        0x01,
        0x01,
        0x00, // RGBSDA, BT.709, linear, alpha not premultiplied
        0x00,
        0x00,
        0x00,
        0x00, // a block of 1 by 1 texel
        0x04,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // 4 bytes in plane 0, no other plane
        0x00,
        0x00,
        0x07,
        0x00,
        0x00,
        0x00,
        0x00,
        0x00, // red: 8 bits from bit 0, at (0, 0, 0, 0),
        0x00,
        0x00,
        0x00,
        0x00,
        0xFF,
        0x00,
        0x00,
        0x00, // from 0 to 255
        0x08,
        0x00,
        0x07,
        0x01,
        0x00,
        0x00,
        0x00,
        0x00, // green: 8 bits from bit 8
        0x00,
        0x00,
        0x00,
        0x00,
        0xFF,
        0x00,
        0x00,
        0x00, //
        0x10,
        0x00,
        0x07,
        0x02,
        0x00,
        0x00,
        0x00,
        0x00, // blue: 8 bits from bit 16
        0x00,
        0x00,
        0x00,
        0x00,
        0xFF,
        0x00,
        0x00,
        0x00, //
        0x18,
        0x00,
        0x07,
        0x0F,
        0x00,
        0x00,
        0x00,
        0x00, // alpha: 8 bits from bit 24
        0x00,
        0x00,
        0x00,
        0x00,
        0xFF,
        0x00,
        0x00,
        0x00, //

        0x12,
        0x00,
        0x00,
        0x00, // an entry of 18 bytes
    });
    AppendText(bytes, "KTXorientation");
    AppendText(bytes, "rd");
    Append(bytes, Make({0x00, 0x00, 0x10, 0x00, 0x00, 0x00})); // 2 bytes of padding; an entry of 16 bytes
    AppendText(bytes, "KTXwriter");
    AppendText(bytes, "Nexum");
    Append(bytes, Make({0x45, 0x00, 0x00, 0x00})); // an entry of 69 bytes
    AppendText(bytes, "NexumTexture");
    Append(bytes, Make({
                      0x01, 0x00, 0x03, 0x00,                         // data version 1; alpha and cutout
                      0x01, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, // original size 1 by 2
                      0x02, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, // logical size 2 by 2
                      0x03, 0x00, 0x00, 0x00,                         // conversion version 3
                      0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
                      0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
                      0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
                      0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
                      0x00, 0x00, 0x00,                               // 3 bytes of padding

                      0x11, 0x12, 0x13, 0x14, 0x21, 0x22, 0x23, 0x24, // the top row: left, right
                      0x31, 0x32, 0x33, 0x34, 0x41, 0x42, 0x43, 0x44, // the bottom row: left, right
                  }));
    return bytes;
}

// SmallTextureBytes with other bytes from `at` on.
[[nodiscard]] Bytes Patched(std::size_t at, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = SmallTextureBytes();
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
    return bytes;
}

// The reason the reading gives.
[[nodiscard]] std::string Refusal(const Bytes& bytes) {
    const auto read = ParseTexture(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const Texture& texture) {
    const auto written = WriteTexture(texture);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The texture goes to bytes and back unchanged, and the bytes read back write the same bytes again.
void CheckWayBack(const Texture& texture) {
    const auto written = WriteTexture(texture);
    REQUIRE(written.has_value());
    const auto read = ParseTexture(*written);
    REQUIRE(read.has_value());
    CHECK(*read == texture);
    const auto again = WriteTexture(*read);
    REQUIRE(again.has_value());
    CHECK(*again == *written);
}

// A texture of `width` by `height` pixels of one color, whose original and logical sizes are its own.
[[nodiscard]] Texture PlainTexture(std::uint32_t width, std::uint32_t height) {
    Texture texture;
    texture.image = Image(width, height, Rgba8{.r = 1, .g = 2, .b = 3, .a = 255});
    texture.original = TextureSize{.width = width, .height = height};
    texture.logical = texture.original;
    return texture;
}

} // namespace

TEST_CASE("[0003-CA-10] a texture of 2 by 2 gives these exact 332 bytes") {
    const auto written = WriteTexture(SmallTexture());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallTextureSize);
    CHECK(*written == SmallTextureBytes());
}

TEST_CASE("[0003-CA-10] the 332 bytes read back as the same texture, the top row first") {
    const auto read = ParseTexture(SmallTextureBytes());
    REQUIRE(read.has_value());
    CHECK(*read == SmallTexture());
    CHECK(read->image.At(1, 0) == Rgba8{.r = 0x21, .g = 0x22, .b = 0x23, .a = 0x24});
    CHECK(read->image.At(0, 1) == Rgba8{.r = 0x31, .g = 0x32, .b = 0x33, .a = 0x34});
    const auto again = WriteTexture(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallTextureBytes());
}

TEST_CASE("[0003-CA-10] the way back keeps what the format allows") {
    SUBCASE("a texture of 1 by 1 without an alpha channel") {
        CheckWayBack(PlainTexture(1, 1));
    }
    SUBCASE("the largest side, a logical size smaller than the image and the highest conversion version") {
        Texture texture = PlainTexture(nexum::assets::kLargestTextureSide, 1);
        texture.logical = TextureSize{.width = 1, .height = 1};
        texture.conversionVersion = 0xFFFF'FFFFU;
        CheckWayBack(texture);
    }
    SUBCASE("sides that are not powers of 2, with an alpha channel and the cutout off") {
        Texture texture = PlainTexture(3, 5);
        texture.hasAlpha = true;
        texture.image.At(2, 4) = Rgba8{.r = 0, .g = 0, .b = 0, .a = 0};
        CheckWayBack(texture);
    }
}

TEST_CASE("[0003-CA-11] the origin of a texture comes from the bytes before its pixels") {
    const Bytes bytes = SmallTextureBytes();
    const Origin expected{.conversionVersion = 3, .source = SmallTexture().source};
    const auto whole = ParseTextureOrigin(bytes);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(*whole == expected);
    const auto start = ParseTextureOrigin(std::span(bytes).first(kTextureHeaderSize));
    REQUIRE_MESSAGE(start.has_value(), (start ? "" : start.error().message));
    CHECK(*start == expected);

    // These bytes are checked as ParseTexture checks them, with the same reasons.
    const auto originRefusal = [](std::span<const std::byte> part) {
        const auto origin = ParseTextureOrigin(part);
        REQUIRE_FALSE(origin.has_value());
        return origin.error().message;
    };
    const Bytes cut(bytes.begin(), bytes.begin() + kTextureHeaderSize - 1);
    CHECK(originRefusal(cut) == Refusal(cut));
    CHECK(originRefusal(cut) ==
          "the data is cut in the key/value data: 120 bytes from byte 196, but the data ends at byte 315");
    for (const Bytes& patched : {Patched(0, {0xAC}), Patched(kWidthAt, {0x00}), Patched(kTransferAt, {0x02}),
                                 Patched(kDataVersionAt, {0x02}), Patched(kNexumPaddingAt, {0x01})}) {
        CHECK(originRefusal(patched) == Refusal(patched));
    }
}

TEST_CASE("[0003-CA-10] the reading refuses a header outside the subset, with the reason") {
    CHECK(Refusal(Bytes{}) == "the data does not start with the identifier of KTX 2.0");
    CHECK(Refusal(Patched(0, {0xAC})) == "the data does not start with the identifier of KTX 2.0");
    // A file of KTX 1: «KTX 11».
    CHECK(Refusal(Patched(5, {0x31, 0x31})) == "the data does not start with the identifier of KTX 2.0");
    // R8G8B8A8_SRGB and R8G8B8A8_UINT.
    CHECK(Refusal(Patched(kVkFormatAt, {0x2B})) == "the vkFormat is 43, not 37");
    CHECK(Refusal(Patched(kVkFormatAt, {0x29})) == "the vkFormat is 41, not 37");
    CHECK(Refusal(Patched(kTypeSizeAt, {0x04})) == "the typeSize is 4, not 1");
    CHECK(Refusal(Patched(kWidthAt, {0x00})) ==
          "the image has 0 by 2 pixels, but each side goes from 1 to 16384");
    CHECK(Refusal(Patched(kHeightAt, {0x01, 0x40})) ==
          "the image has 2 by 16385 pixels, but each side goes from 1 to 16384");
    CHECK(Refusal(Patched(kPixelDepthAt, {0x01})) == "the pixelDepth is 1, not 0");
    CHECK(Refusal(Patched(kLayerCountAt, {0x01})) == "the layerCount is 1, not 0");
    CHECK(Refusal(Patched(kFaceCountAt, {0x06})) == "the faceCount is 6, not 1");
    CHECK(Refusal(Patched(kLevelCountAt, {0x00})) == "the levelCount is 0, not 1");
    CHECK(Refusal(Patched(kLevelCountAt, {0x02})) == "the levelCount is 2, not 1");
    CHECK(Refusal(Patched(kSupercompressionAt, {0x02})) == "the supercompressionScheme is 2, not 0");

    Bytes cut = SmallTextureBytes();
    cut.resize(26);
    CHECK(Refusal(cut) ==
          "the data is cut in the pixelHeight: 4 bytes from byte 24, but the data ends at byte 26");
    cut.resize(11);
    CHECK(Refusal(cut) == "the data does not start with the identifier of KTX 2.0");
}

TEST_CASE("[0003-CA-10] the reading refuses an index or a level index outside the subset, with the reason") {
    CHECK(Refusal(Patched(kDfdOffsetAt, {0x6C})) == "the dfdByteOffset is 108, not 104");
    CHECK(Refusal(Patched(kDfdLengthAt, {0x60})) == "the dfdByteLength is 96, not 92");
    CHECK(Refusal(Patched(kKvdOffsetAt, {0x00})) == "the kvdByteOffset is 0, not 196");
    CHECK(Refusal(Patched(kKvdLengthAt, {0x00})) == "the kvdByteLength is 0, not 120");
    CHECK(Refusal(Patched(kSgdOffsetAt + 7, {0x01})) == "the sgdByteOffset is 72057594037927936, not 0");
    CHECK(Refusal(Patched(kSgdLengthAt, {0x08})) == "the sgdByteLength is 8, not 0");
    CHECK(Refusal(Patched(kLevelOffsetAt, {0x40})) == "the byteOffset of level 0 is 320, not 316");
    CHECK(Refusal(Patched(kLevelLengthAt, {0x0F})) == "the byteLength of level 0 is 15, not 16");
    CHECK(Refusal(Patched(kLevelLengthAt + 4, {0x01})) == "the byteLength of level 0 is 4294967312, not 16");
    CHECK(Refusal(Patched(kLevelUncompressedAt, {0x11})) ==
          "the uncompressedByteLength of level 0 is 17, not 16");
}

TEST_CASE(
    "[0003-CA-10] the reading refuses a data format descriptor other than RGBA of 8 bits, linear, with the "
    "reason") {
    CHECK(Refusal(Patched(kDfdTotalSizeAt, {0x5D})) ==
          "in the data format descriptor, word 0 (dfdTotalSize) is 0x0000005D, not 0x0000005C");
    CHECK(Refusal(Patched(kDfdVersionAt, {0x01})) ==
          "in the data format descriptor, word 2 (versionNumber and "
          "descriptorBlockSize) is 0x00580001, not 0x00580002");
    // The primaries of BT.601, the transfer of sRGB and the alpha premultiplied.
    CHECK(Refusal(Patched(kPrimariesAt, {0x02})) ==
          "in the data format descriptor, word 3 (colorModel, colorPrimaries, transferFunction and flags) is "
          "0x00010201, not 0x00010101");
    CHECK(Refusal(Patched(kTransferAt, {0x02})) ==
          "in the data format descriptor, word 3 (colorModel, colorPrimaries, transferFunction and flags) is "
          "0x00020101, not 0x00010101");
    CHECK(Refusal(Patched(kAlphaFlagsAt, {0x01})) ==
          "in the data format descriptor, word 3 (colorModel, colorPrimaries, transferFunction and flags) is "
          "0x01010101, not 0x00010101");
    CHECK(Refusal(Patched(kBytesPlane0At, {0x03})) ==
          "in the data format descriptor, word 5 (bytesPlane0 to 3) is 0x00000003, not 0x00000004");
    CHECK(Refusal(Patched(kRedUpperAt, {0xFF, 0xFF})) ==
          "in the data format descriptor, word 10 (sampleUpper of the red sample) is 0x0000FFFF, not "
          "0x000000FF");
    // The alpha with the qualifier of a linear sample, which goes only with a transfer that is not linear.
    CHECK(Refusal(Patched(kAlphaChannelAt, {0x1F})) == "in the data format descriptor, word 19 (bitOffset, "
                                                       "bitLength and channelType of the alpha sample) is "
                                                       "0x1F070018, not 0x0F070018");

    Bytes cut = SmallTextureBytes();
    cut.resize(150);
    CHECK(Refusal(cut) == "the data is cut in the data format descriptor: 92 bytes from byte 104, but the "
                          "data ends at byte 150");
}

TEST_CASE("[0003-CA-10] the reading refuses key/value data outside the subset, with the reason") {
    CHECK(Refusal(Patched(kOrientationKeyAt + 3, {0x4F})) ==
          "in the key/value data, entry 0 is not KTXorientation");
    // The key without its NUL.
    CHECK(Refusal(Patched(kOrientationValueAt - 1, {0x72})) ==
          "in the key/value data, entry 0 is not KTXorientation");
    CHECK(Refusal(Patched(kOrientationSizeAt, {0x13})) ==
          "in the key/value data, the entry KTXorientation has 19 bytes, not 18");
    // The origin at the bottom-left corner, and the value without its NUL.
    CHECK(Refusal(Patched(kOrientationValueAt + 1, {0x75})) ==
          "in the key/value data, the value of KTXorientation is not rd");
    CHECK(Refusal(Patched(kOrientationValueAt + 2, {0x20})) ==
          "in the key/value data, the value of KTXorientation is not rd");
    CHECK(Refusal(Patched(kOrientationPaddingAt + 1, {0x01})) ==
          "in the key/value data, the padding after KTXorientation is not zero");
    CHECK(Refusal(Patched(kWriterKeyAt, {0x6B})) == "in the key/value data, entry 1 is not KTXwriter");
    CHECK(Refusal(Patched(kWriterValueAt + 4, {0x73})) ==
          "in the key/value data, the value of KTXwriter is not Nexum");
    CHECK(Refusal(Patched(kNexumKeyAt + 5, {0x74})) == "in the key/value data, entry 2 is not NexumTexture");
    CHECK(Refusal(Patched(kNexumSizeAt, {0x46})) ==
          "in the key/value data, the entry NexumTexture has 70 bytes, not 69");
    CHECK(Refusal(Patched(kDataVersionAt, {0x02})) ==
          "in the key/value data, the data version 2 of NexumTexture is unknown: this Nexum reads the "
          "version 1");
    CHECK(Refusal(Patched(kOptionsAt, {0x07})) ==
          "in the key/value data, NexumTexture sets the reserved bits 0x0004 of its options");
    CHECK(Refusal(Patched(kOptionsAt + 1, {0x80})) ==
          "in the key/value data, NexumTexture sets the reserved bits 0x8000 of its options");
    CHECK(Refusal(Patched(kNexumPaddingAt + 2, {0x20})) ==
          "in the key/value data, the padding after NexumTexture is not zero");

    Bytes cut = SmallTextureBytes();
    cut.resize(200);
    CHECK(Refusal(cut) ==
          "the data is cut in the key/value data: 120 bytes from byte 196, but the data ends at byte 200");
}

TEST_CASE("[0003-CA-10] the reading refuses pixels that are cut or bytes left over, with the reason") {
    Bytes cut = SmallTextureBytes();
    cut.resize(kSmallTextureSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in the pixels: 16 bytes from byte 316, but the data ends at byte 331");
    cut.resize(kPixelsAt);
    CHECK(Refusal(cut) ==
          "the data is cut in the pixels: 16 bytes from byte 316, but the data ends at byte 316");

    Bytes after = SmallTextureBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 332");
}

TEST_CASE("[0003-CA-10] the reading refuses sizes and options outside the rules, with the reason") {
    CHECK(Refusal(Patched(kOriginalAt, {0x00})) == "the original size is 0 by 2, outside 1 by 1 to 2 by 2");
    CHECK(Refusal(Patched(kOriginalAt, {0x03})) == "the original size is 3 by 2, outside 1 by 1 to 2 by 2");
    CHECK(Refusal(Patched(kOriginalAt + 4, {0x00})) ==
          "the original size is 1 by 0, outside 1 by 1 to 2 by 2");
    CHECK(Refusal(Patched(kLogicalAt + 4, {0x03})) == "the logical size is 2 by 3, outside 1 by 1 to 2 by 2");
    CHECK(Refusal(Patched(kLogicalAt, {0x00})) == "the logical size is 0 by 2, outside 1 by 1 to 2 by 2");
    CHECK(Refusal(Patched(kOptionsAt, {0x02})) == "the cutout is on, but the texture has no alpha channel");
}

TEST_CASE("[0003-CA-10] the writing refuses a texture outside the rules, with the reason") {
    CHECK(WriteRefusal(Texture{}) == "the image has 0 by 0 pixels, but each side goes from 1 to 16384");
    CHECK(WriteRefusal(PlainTexture(nexum::assets::kLargestTextureSide + 1, 1)) ==
          "the image has 16385 by 1 pixels, but each side goes from 1 to 16384");

    Texture texture = SmallTexture();
    texture.original = TextureSize{.width = 0, .height = 1};
    CHECK(WriteRefusal(texture) == "the original size is 0 by 1, outside 1 by 1 to 2 by 2");
    texture = SmallTexture();
    texture.logical = TextureSize{.width = 3, .height = 2};
    CHECK(WriteRefusal(texture) == "the logical size is 3 by 2, outside 1 by 1 to 2 by 2");
    texture = SmallTexture();
    texture.hasAlpha = false;
    CHECK(WriteRefusal(texture) == "the cutout is on, but the texture has no alpha channel");
}
