// The identification of an Ogg Vorbis, by the public formats of the Ogg of RFC 3533 and of the Vorbis I of
// the Xiph.org (the plan of slice 7, "Os áudios no muimport", a rule of the Nexum's own and not a behavior of
// the original game).

#include "MuImport/Formats/Audio/OggFile.hpp"

#include <algorithm>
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

// The header of a page: "OggS", the version, the flags, and, at byte 26, the count of the segments, whose
// table follows the 27 bytes.
constexpr std::string_view kCapturePattern = "OggS";
constexpr std::size_t kVersionAt = 4;
constexpr std::size_t kFlagsAt = 5;
constexpr std::size_t kSegmentCountAt = 26;
constexpr std::size_t kPageHeaderSize = 27;
constexpr unsigned kStartFlag = 0x02;
// A segment of 255 bytes, the most, does not end its packet.
constexpr unsigned kLongestSegment = 255;

// The fields of the identification of a Vorbis that the identification reads: the type at byte 0, "vorbis"
// at 1, the version at 7, the channels at 11 and the samples per second at 12.
constexpr unsigned kIdentificationType = 1;
constexpr std::string_view kVorbisName = "vorbis";
constexpr std::size_t kVorbisNameAt = 1;
constexpr std::size_t kVorbisVersionAt = 7;
constexpr std::size_t kVorbisChannelsAt = 11;
constexpr std::size_t kVorbisSampleRateAt = 12;
constexpr std::size_t kVorbisFieldsSize = 16;

// Where the first packet starts, and its bytes on the first page.
struct Packet {
    std::size_t at = 0;
    std::size_t size = 0;
};

[[nodiscard]] unsigned ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<unsigned>(bytes[at]);
}

[[nodiscard]] std::uint32_t U32At(std::span<const std::byte> bytes, std::size_t at) noexcept {
    std::uint32_t value = 0;
    for (std::size_t place = 0; place < 4; ++place) {
        value |= static_cast<std::uint32_t>(ByteAt(bytes, at + place) << (8U * place));
    }
    return value;
}

[[nodiscard]] bool IsName(std::span<const std::byte> bytes, std::size_t at, std::string_view name) noexcept {
    if (at + name.size() > bytes.size()) {
        return false;
    }
    for (std::size_t letter = 0; letter < name.size(); ++letter) {
        if (bytes[at + letter] != static_cast<std::byte>(name[letter])) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] std::string BytesText(std::uint64_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// "0x" and the 2 hexadecimal digits of a byte, in capitals.
[[nodiscard]] std::string ByteText(unsigned value) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string text = "0x";
    text += kDigits[(value >> 4U) & 0xFU];
    text += kDigits[value & 0xFU];
    return text;
}

// Finds the first packet of the first page, whose header starts the file. Gives the warning that ends the
// reading, or nothing, with the packet in `packet`.
[[nodiscard]] std::optional<std::string> FindFirstPacket(std::span<const std::byte> file, Packet& packet) {
    if (file.size() < kPageHeaderSize) {
        return "the header is cut: the file has " + BytesText(file.size()) +
               ", and the header of the first page needs " + std::to_string(kPageHeaderSize) +
               " before its table of segments";
    }
    if (const unsigned version = ByteAt(file, kVersionAt); version != 0) {
        return "the version " + std::to_string(version) +
               " of the first page is not 0, the one of the Ogg of RFC 3533, so the file is another Ogg";
    }
    if (const unsigned flags = ByteAt(file, kFlagsAt); (flags & kStartFlag) == 0) {
        return "the first page does not start a stream: its flags " + ByteText(flags) + " do not have " +
               ByteText(kStartFlag) + ", so the file is another Ogg";
    }
    const std::size_t segments = ByteAt(file, kSegmentCountAt);
    packet.at = kPageHeaderSize + segments;
    if (packet.at > file.size()) {
        return "the header is cut: the first page has a table of " + std::to_string(segments) +
               (segments == 1 ? " segment" : " segments") + " from byte " + std::to_string(kPageHeaderSize) +
               ", and the file ends at byte " + std::to_string(file.size());
    }
    packet.size = 0;
    for (std::size_t segment = 0; segment < segments; ++segment) {
        const unsigned size = ByteAt(file, kPageHeaderSize + segment);
        packet.size += size;
        if (size < kLongestSegment) {
            break;
        }
    }
    return std::nullopt;
}

// Reads the identification of a Vorbis from the first packet, which starts in the file. Gives the warning
// that ends the reading, or nothing, with the numbers in `vorbis`.
[[nodiscard]] std::optional<std::string> ReadIdentification(std::span<const std::byte> file,
                                                            const Packet& packet, VorbisFormat& vorbis) {
    const std::string from = "the first packet, from byte " + std::to_string(packet.at) + ",";
    if (file.size() - packet.at < std::min(packet.size, kVorbisFieldsSize)) {
        return "the header is cut: " + from + " has " + BytesText(packet.size) +
               " on the first page, and the file ends at byte " + std::to_string(file.size());
    }
    if (packet.size < kVorbisFieldsSize) {
        return from + " has " + BytesText(packet.size) + " on the first page, and the identification of a " +
               "Vorbis needs " + std::to_string(kVorbisFieldsSize) +
               ": its type, \"vorbis\", its version, its channels and its samples per second, so the file "
               "is " +
               "another Ogg";
    }
    const std::span<const std::byte> fields = file.subspan(packet.at, kVorbisFieldsSize);
    if (ByteAt(fields, 0) != kIdentificationType || !IsName(fields, kVorbisNameAt, kVorbisName)) {
        return from +
               " does not start with the type 1 and \"vorbis\" of the identification of a Vorbis, so " +
               "the file is another Ogg";
    }
    if (const std::uint32_t version = U32At(fields, kVorbisVersionAt); version != 0) {
        return "the version " + std::to_string(version) +
               " of the identification of the Vorbis is not 0, the one of Vorbis I, so the file is another "
               "Ogg";
    }
    vorbis.channels = static_cast<std::uint16_t>(ByteAt(fields, kVorbisChannelsAt));
    vorbis.sampleRate = U32At(fields, kVorbisSampleRateAt);
    if (vorbis.channels == 0) {
        return std::string("the identification of the Vorbis has 0 channels, so the file is another Ogg");
    }
    if (vorbis.sampleRate == 0) {
        return std::string(
            "the identification of the Vorbis has 0 samples per second, so the file is another Ogg");
    }
    return std::nullopt;
}

} // namespace

std::optional<AudioIdentity> IdentifyOgg(std::span<const std::byte> file) {
    if (!IsName(file, 0, kCapturePattern)) {
        return std::nullopt;
    }
    AudioIdentity identity;
    identity.kind = AudioKind::OtherOgg;
    Packet packet;
    VorbisFormat vorbis;
    std::optional<std::string> warning = FindFirstPacket(file, packet);
    if (!warning.has_value()) {
        warning = ReadIdentification(file, packet, vorbis);
    }
    if (warning.has_value()) {
        identity.warnings.push_back(std::move(*warning));
        return identity;
    }
    identity.kind = AudioKind::OggVorbis;
    identity.vorbis = vorbis;
    return identity;
}

} // namespace muimport::formats
