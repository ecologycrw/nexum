// The identification of an MP3, by the public formats of the MPEG-1 and MPEG-2 audio (ISO/IEC 11172-3 and
// 13818-3) and of the ID3v2 tag (the plan of slice 7, "Os áudios no muimport", a rule of the Nexum's own and
// not a behavior of the original game).

#include "MuImport/Formats/Audio/Mp3File.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace muimport::formats {

namespace {

// The header of the ID3v2 tag: "ID3", the two numbers of the version at bytes 3 and 4, the flags at 5 and the
// size at 6, in 4 bytes of 7 bits, the highest first.
constexpr std::string_view kTagName = "ID3";
constexpr std::size_t kTagVersionAt = 3;
constexpr std::size_t kTagFlagsAt = 5;
constexpr std::size_t kTagSizeAt = 6;
constexpr std::size_t kTagHeaderSize = 10;
constexpr std::size_t kTagFooterSize = 10;
constexpr std::uint8_t kTagFooterFlag = 0x10;
constexpr std::uint8_t kTagVersionBelow = 0xFF;
constexpr std::uint8_t kTagSizeByteBelow = 0x80;
constexpr unsigned kTagSizeByteBits = 7;

constexpr std::size_t kFrameHeaderSize = 4;

// The bitrates of the indexes 1 to 14, in kbit/s: the index 0 is the free bitrate, and 15 is not valid.
using BitrateTable = std::array<std::uint16_t, 14>;
constexpr std::array<std::array<BitrateTable, 3>, 2> kBitrates{{
    // MPEG-1: the layers I, II and III.
    {{{32, 64, 96, 128, 160, 192, 224, 256, 288, 320, 352, 384, 416, 448},
      {32, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320, 384},
      {32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320}}},
    // MPEG-2: the layer I, and the layers II and III, which share their table.
    {{{32, 48, 56, 64, 80, 96, 112, 128, 144, 160, 176, 192, 224, 256},
      {8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160},
      {8, 16, 24, 32, 40, 48, 56, 64, 80, 96, 112, 128, 144, 160}}},
}};

// The sample rates of the indexes 0 to 2 of each version: the index 3 is not valid.
constexpr std::array<std::array<std::uint32_t, 3>, 2> kSampleRates{{
    {44'100, 48'000, 32'000},
    {22'050, 24'000, 16'000},
}};

// The fields of a header: the version at the bits 4 and 3 of its second byte (3 is MPEG-1, 2 is MPEG-2), the
// layer at its bits 2 and 1 (3 is I, 2 is II, 1 is III), the bitrate at the 4 highest bits of the third
// byte, the sample rate at its bits 3 and 2 and the padding at its bit 1, and the mode at the 2 highest bits
// of the fourth byte.
constexpr unsigned kSyncFirstByte = 0xFF;
constexpr unsigned kSyncSecondBits = 0xE0;
constexpr unsigned kMpeg1Bits = 3;
constexpr unsigned kMpeg2Bits = 2;
constexpr unsigned kMonoMode = 3;
constexpr unsigned kNotValidBitrate = 15;
constexpr unsigned kNotValidSampleRate = 3;

// The bytes of a frame by each bit per second of the bitrate, times the sample rate: its samples ÷ 8, in
// slots of 4 bytes in layer I.
constexpr std::size_t kLayer1Slots = 12;
constexpr std::size_t kLayer1SlotSize = 4;
constexpr std::size_t kMpeg2Layer3Bytes = 72;
constexpr std::size_t kOtherLayerBytes = 144;

struct Frame {
    Mp3Format format;
    // The bytes of the frame, its header included.
    std::size_t size = 0;
};

[[nodiscard]] unsigned ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<unsigned>(bytes[at]);
}

[[nodiscard]] std::string BytesText(std::uint64_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// The header at byte `at` of `file`, which has its 4 bytes, or nothing when a field is not valid.
[[nodiscard]] std::optional<Frame> ReadFrameHeader(std::span<const std::byte> file, std::size_t at) noexcept {
    const unsigned second = ByteAt(file, at + 1);
    const unsigned third = ByteAt(file, at + 2);
    if (ByteAt(file, at) != kSyncFirstByte || (second & kSyncSecondBits) != kSyncSecondBits) {
        return std::nullopt;
    }
    const unsigned versionBits = (second >> 3U) & 3U;
    const unsigned layerBits = (second >> 1U) & 3U;
    const unsigned bitrateIndex = third >> 4U;
    const unsigned rateIndex = (third >> 2U) & 3U;
    // The version 0 (the MPEG 2.5, outside the norms) and 1 are not valid, nor the layer 0.
    if ((versionBits != kMpeg1Bits && versionBits != kMpeg2Bits) || layerBits == 0 || bitrateIndex == 0 ||
        bitrateIndex == kNotValidBitrate || rateIndex == kNotValidSampleRate) {
        return std::nullopt;
    }
    const unsigned version = versionBits == kMpeg1Bits ? 1U : 2U;
    const unsigned layer = 4U - layerBits;
    const std::size_t padding = (third >> 1U) & 1U;
    const std::size_t bitrate = std::size_t{1'000} * kBitrates[version - 1][layer - 1][bitrateIndex - 1];
    const std::uint32_t rate = kSampleRates[version - 1][rateIndex];
    std::size_t size = 0;
    if (layer == 1) {
        size = (kLayer1Slots * bitrate / rate + padding) * kLayer1SlotSize;
    } else if (layer == 3 && version == 2) {
        size = kMpeg2Layer3Bytes * bitrate / rate + padding;
    } else {
        size = kOtherLayerBytes * bitrate / rate + padding;
    }
    const unsigned mode = ByteAt(file, at + 3) >> 6U;
    return Frame{.format = Mp3Format{.version = static_cast<std::uint8_t>(version),
                                     .layer = static_cast<std::uint8_t>(layer),
                                     .channels = static_cast<std::uint16_t>(mode == kMonoMode ? 1U : 2U),
                                     .sampleRate = rate},
                 .size = size};
}

// The numbers of the first frame among the kMp3SearchBytes from byte `start`, or nothing.
[[nodiscard]] std::optional<Mp3Format> FindFirstFrame(std::span<const std::byte> file,
                                                      std::size_t start) noexcept {
    for (std::size_t at = start; at - start < kMp3SearchBytes && at + kFrameHeaderSize <= file.size(); ++at) {
        const std::optional<Frame> first = ReadFrameHeader(file, at);
        if (!first.has_value()) {
            continue;
        }
        // A frame has more than the 4 bytes of its header, so the second header comes after the first.
        const std::size_t next = at + first->size;
        if (next + kFrameHeaderSize <= file.size() && ReadFrameHeader(file, next).has_value()) {
            return first->format;
        }
    }
    return std::nullopt;
}

// Whether the bytes of `file` among its first 10, as many as it has, have the pattern of the header of an
// ID3v2 tag.
[[nodiscard]] bool HasTagPattern(std::span<const std::byte> file) noexcept {
    if (file.size() < kTagName.size()) {
        return false;
    }
    for (std::size_t letter = 0; letter < kTagName.size(); ++letter) {
        if (file[letter] != static_cast<std::byte>(kTagName[letter])) {
            return false;
        }
    }
    for (std::size_t at = kTagVersionAt; at < kTagFlagsAt && at < file.size(); ++at) {
        if (ByteAt(file, at) >= kTagVersionBelow) {
            return false;
        }
    }
    for (std::size_t at = kTagSizeAt; at < kTagHeaderSize && at < file.size(); ++at) {
        if (ByteAt(file, at) >= kTagSizeByteBelow) {
            return false;
        }
    }
    return true;
}

// The bytes of the tag whose whole header starts the file: the header, the size and the footer.
[[nodiscard]] std::size_t TagSize(std::span<const std::byte> file) noexcept {
    std::size_t size = 0;
    for (std::size_t at = kTagSizeAt; at < kTagHeaderSize; ++at) {
        size = (size << kTagSizeByteBits) | ByteAt(file, at);
    }
    const bool footer = (ByteAt(file, kTagFlagsAt) & kTagFooterFlag) != 0;
    return kTagHeaderSize + size + (footer ? kTagFooterSize : 0);
}

[[nodiscard]] AudioIdentity NotKnown(std::string warning) {
    AudioIdentity identity;
    identity.kind = AudioKind::Unknown;
    identity.warnings.push_back(std::move(warning));
    return identity;
}

} // namespace

std::optional<AudioIdentity> IdentifyMp3(std::span<const std::byte> file) {
    const bool tagged = HasTagPattern(file);
    std::size_t start = 0;
    if (tagged) {
        if (file.size() < kTagHeaderSize) {
            return NotKnown("the header is cut: the file has " + BytesText(file.size()) +
                            ", and the header of an ID3v2 tag needs " + std::to_string(kTagHeaderSize) +
                            ", so the kind is not known");
        }
        start = TagSize(file);
        if (start > file.size()) {
            return NotKnown("the header is cut: the ID3v2 tag has " + BytesText(start) +
                            ", and the file ends at byte " + std::to_string(file.size()) +
                            ", so the kind is not known");
        }
    }
    if (const std::optional<Mp3Format> format = FindFirstFrame(file, start)) {
        AudioIdentity identity;
        identity.kind = AudioKind::Mp3;
        identity.mp3 = *format;
        return identity;
    }
    if (!tagged) {
        return std::nullopt;
    }
    return NotKnown("the kind is not known: no frame of MPEG audio with a second header where it ends starts "
                    "in the " +
                    std::to_string(kMp3SearchBytes) + " bytes after the ID3v2 tag, which ends at byte " +
                    std::to_string(start));
}

} // namespace muimport::formats
