#pragma once

// The numbers of the layout of the texture file (Nexum/Assets/Texture.hpp), shared by the writing and the
// reading. The names of the fields are those of the KTX 2.0 specification (sections 3.1 to 3.11) and of the
// Khronos Data Format 1.3 (sections 4 and 5); the reasons of the reading use them.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace nexum::assets::texture_layout {

// «KTX 20», CR, LF, the byte 1A and LF (KTX 2.0, section 3.1).
inline constexpr std::array kIdentifier{std::byte{0xAB}, std::byte{0x4B}, std::byte{0x54}, std::byte{0x58},
                                        std::byte{0x20}, std::byte{0x32}, std::byte{0x30}, std::byte{0xBB},
                                        std::byte{0x0D}, std::byte{0x0A}, std::byte{0x1A}, std::byte{0x0A}};

// A field of 4 or 8 bytes that has a single value in the subset.
template <typename Value>
struct FixedField {
    std::string_view name;
    Value value;
};

// Where each part starts and how long it is.
inline constexpr std::uint32_t kDescriptorOffset = 104;
inline constexpr std::uint32_t kDescriptorLength = 92;
inline constexpr std::uint32_t kKeyValueOffset = 196;
inline constexpr std::uint32_t kKeyValueLength = 120;
inline constexpr std::uint64_t kPixelsOffset = 316;
inline constexpr std::uint64_t kBytesPerPixel = 4;

// The bytes of the pixels of an image of `width` by `height`: at most 16,384 × 16,384 × 4, which is 1 GiB.
[[nodiscard]] constexpr std::uint64_t PixelBytes(std::uint32_t width, std::uint32_t height) noexcept {
    return std::uint64_t{width} * height * kBytesPerPixel;
}

// The header, before the size of the image: VK_FORMAT_R8G8B8A8_UNORM, whose components have 1 byte.
inline constexpr std::array kFormatFields{FixedField<std::uint32_t>{"the vkFormat", 37},
                                          FixedField<std::uint32_t>{"the typeSize", 1}};

// The header, after the size of the image: a 2D texture, neither an array nor a cube map, with one level and
// no supercompression; and the index (KTX 2.0, section 3.9), with the two parts that follow each other.
inline constexpr std::array kShapeAndIndexFields{
    FixedField<std::uint32_t>{"the pixelDepth", 0},
    FixedField<std::uint32_t>{"the layerCount", 0},
    FixedField<std::uint32_t>{"the faceCount", 1},
    FixedField<std::uint32_t>{"the levelCount", 1},
    FixedField<std::uint32_t>{"the supercompressionScheme", 0},
    FixedField<std::uint32_t>{"the dfdByteOffset", kDescriptorOffset},
    FixedField<std::uint32_t>{"the dfdByteLength", kDescriptorLength},
    FixedField<std::uint32_t>{"the kvdByteOffset", kKeyValueOffset},
    FixedField<std::uint32_t>{"the kvdByteLength", kKeyValueLength},
};

// No supercompression global data: its offset and its length are 0.
inline constexpr std::array kGlobalDataFields{FixedField<std::uint64_t>{"the sgdByteOffset", 0},
                                              FixedField<std::uint64_t>{"the sgdByteLength", 0}};

// The level index has one level, right after the key/value data: the identifier, the header, the index, the
// level index, the descriptor and the key/value data end at a multiple of 4, the alignment of the pixels of
// this format, so there is no padding before them (KTX 2.0, section 3.13.2).
inline constexpr FixedField<std::uint64_t> kLevelOffset{"the byteOffset of level 0", kPixelsOffset};
inline constexpr std::string_view kLevelLength = "the byteLength of level 0";
inline constexpr std::string_view kLevelUncompressedLength = "the uncompressedByteLength of level 0";

// The data format descriptor (Khronos Data Format 1.3, sections 4 and 5): the total size, which counts
// itself, and one basic block of the Khronos Group (vendorId 0, descriptorType 0), version 2, the number
// of 1.3, with 24 bytes and 16 for each of its 4 samples. Each word is named by the fields it holds.
namespace descriptor {

inline constexpr std::uint32_t kVersionNumber = 2;
inline constexpr std::uint32_t kBlockSize = 24 + (16 * 4);
inline constexpr std::uint32_t kColorModelRgbsda = 1;
inline constexpr std::uint32_t kPrimariesBt709 = 1;
inline constexpr std::uint32_t kTransferLinear = 1;
inline constexpr std::uint32_t kAlphaStraight = 0;
inline constexpr std::uint32_t kBytesPerTexel = 4;
// Each sample has 8 bits: the bitLength is the count minus 1, and an unsigned normalized value goes from 0 to
// the largest number of its bits. With the linear transfer, no sample has a qualifier (section 5.8).
inline constexpr std::uint32_t kEightBits = 8 - 1;
inline constexpr std::uint32_t kLowest = 0;
inline constexpr std::uint32_t kHighest = 255;

// The first word of a sample: the bitOffset (bits 0 to 15), the bitLength (16 to 23) and the channelType (24
// to 31). The channels of RGBSDA: red 0, green 1, blue 2 and alpha 15.
[[nodiscard]] constexpr std::uint32_t SampleWord(std::uint32_t byte, std::uint32_t channel) noexcept {
    return (byte * 8U) | (kEightBits << 16U) | (channel << 24U);
}

} // namespace descriptor

inline constexpr std::array<FixedField<std::uint32_t>, kDescriptorLength / 4> kDescriptorWords{{
    {"dfdTotalSize", kDescriptorLength},
    {"vendorId and descriptorType", 0},
    {"versionNumber and descriptorBlockSize", descriptor::kVersionNumber | (descriptor::kBlockSize << 16U)},
    {"colorModel, colorPrimaries, transferFunction and flags",
     descriptor::kColorModelRgbsda | (descriptor::kPrimariesBt709 << 8U) |
         (descriptor::kTransferLinear << 16U) | (descriptor::kAlphaStraight << 24U)},
    {"texelBlockDimension0 to 3", 0}, // a block of 1 by 1: each dimension is written minus 1
    {"bytesPlane0 to 3", descriptor::kBytesPerTexel},
    {"bytesPlane4 to 7", 0},
    {"bitOffset, bitLength and channelType of the red sample", descriptor::SampleWord(0, 0)},
    {"samplePosition0 to 3 of the red sample", 0},
    {"sampleLower of the red sample", descriptor::kLowest},
    {"sampleUpper of the red sample", descriptor::kHighest},
    {"bitOffset, bitLength and channelType of the green sample", descriptor::SampleWord(1, 1)},
    {"samplePosition0 to 3 of the green sample", 0},
    {"sampleLower of the green sample", descriptor::kLowest},
    {"sampleUpper of the green sample", descriptor::kHighest},
    {"bitOffset, bitLength and channelType of the blue sample", descriptor::SampleWord(2, 2)},
    {"samplePosition0 to 3 of the blue sample", 0},
    {"sampleLower of the blue sample", descriptor::kLowest},
    {"sampleUpper of the blue sample", descriptor::kHighest},
    {"bitOffset, bitLength and channelType of the alpha sample", descriptor::SampleWord(3, 15)},
    {"samplePosition0 to 3 of the alpha sample", 0},
    {"sampleLower of the alpha sample", descriptor::kLowest},
    {"sampleUpper of the alpha sample", descriptor::kHighest},
}};

// The key/value data (KTX 2.0, section 3.11): each entry has its size, the key and the value, and then zeros
// up to a multiple of 4. The size counts the key, its NUL and the value, but not the zeros. The entries are
// sorted by the bytes of their keys. The values of text end with a NUL too (sections 5.2 and 5.5).
inline constexpr std::size_t kAlignment = 4;

// The size of an entry, written before its key: the key, its NUL and the value.
[[nodiscard]] constexpr std::size_t EntrySize(std::string_view key, std::size_t valueSize) noexcept {
    return key.size() + 1 + valueSize;
}

struct TextEntry {
    std::string_view key;
    // Written with a NUL after it.
    std::string_view value;
};

inline constexpr std::array kTextEntries{TextEntry{"KTXorientation", "rd"}, TextEntry{"KTXwriter", "Nexum"}};

// The last entry: the data of the engine's own.
inline constexpr std::string_view kTextureKey = "NexumTexture";
inline constexpr std::size_t kTextureValueSize = 56;
inline constexpr std::uint16_t kHasAlpha = 0x0001;
inline constexpr std::uint16_t kHasHoles = 0x0002;

// The zeros after the key and the value of an entry, `size` bytes in all. The 4 bytes of the size before them
// do not change the alignment.
[[nodiscard]] constexpr std::size_t PaddingAfter(std::size_t size) noexcept {
    return (kAlignment - (size % kAlignment)) % kAlignment;
}

} // namespace nexum::assets::texture_layout
