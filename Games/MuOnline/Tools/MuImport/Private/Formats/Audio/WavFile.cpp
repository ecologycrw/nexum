// The identification of a WAV, by the public format of the RIFF/WAVE of Microsoft and IBM, and by the
// WAVEFORMATEXTENSIBLE of Microsoft for the format 0xFFFE (the plan of slice 7, "Os áudios no muimport", a
// rule of the Nexum's own and not a behavior of the original game).

#include "MuImport/Formats/Audio/WavFile.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/ByteReader.hpp"

namespace muimport::formats {

namespace {

// The header of the RIFF: "RIFF", the size of what follows, and the form "WAVE".
constexpr std::string_view kRiffName = "RIFF";
constexpr std::string_view kWaveName = "WAVE";
constexpr std::size_t kFormAt = 8;
constexpr std::size_t kRiffHeaderSize = 12;

// The header of a chunk: its name and the size of its bytes, without the byte that completes an odd size.
constexpr std::size_t kNameSize = 4;
constexpr std::size_t kChunkHeaderSize = 8;
constexpr std::string_view kFormatChunk = "fmt ";
constexpr std::string_view kDataChunk = "data";

// The fields of the chunk "fmt ": the format at byte 0, the channels at 2, the samples per second at 4, the
// bytes per second at 8, the alignment of a block at 12 and the bits per sample at 14. The format 0xFFFE has
// its subformat at byte 24, after the size of the extension, the valid bits and the mask of the channels.
constexpr std::size_t kFormatFieldsSize = 16;
constexpr std::size_t kChannelsAt = 2;
constexpr std::size_t kSampleRateAt = 4;
constexpr std::size_t kBitsPerSampleAt = 14;
constexpr std::size_t kSubformatAt = 24;
constexpr std::size_t kSubformatSize = 16;
constexpr std::size_t kExtensibleFormatSize = kSubformatAt + kSubformatSize;

constexpr std::uint16_t kPcmFormat = 0x0001;
constexpr std::uint16_t kMicrosoftAdpcmFormat = 0x0002;
constexpr std::uint16_t kImaAdpcmFormat = 0x0011;
constexpr std::uint16_t kExtensibleFormat = 0xFFFE;

// The subformat of PCM, 00000001-0000-0010-8000-00aa00389b71, as the file keeps it: the first three numbers
// of the GUID, the lowest byte first, and then its last 8 bytes.
constexpr std::array<std::uint8_t, kSubformatSize> kPcmSubformat{
    0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

[[nodiscard]] std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<std::uint8_t>(bytes[at]);
}

// The integer at `at` of `bytes`, which hold it, the lowest byte first.
template <typename Value>
[[nodiscard]] Value IntegerAt(std::span<const std::byte> bytes, std::size_t at) {
    nexum::core::ByteReader reader(bytes.subspan(at, sizeof(Value)));
    const auto value = reader.Read<Value>("a number of a WAV");
    NEXUM_ASSERT(value.has_value());
    return *value;
}

// Whether the bytes of `file` from `at`, as many as it has up to the size of `name`, are the start of `name`.
[[nodiscard]] bool StartsName(std::span<const std::byte> file, std::size_t at,
                              std::string_view name) noexcept {
    for (std::size_t letter = 0; letter < name.size() && at + letter < file.size(); ++letter) {
        if (ByteAt(file, at + letter) != static_cast<std::uint8_t>(name[letter])) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool IsName(std::span<const std::byte> file, std::size_t at, std::string_view name) noexcept {
    return at + name.size() <= file.size() && StartsName(file, at, name);
}

// "0x" and the 4 hexadecimal digits of a format, in capitals.
[[nodiscard]] std::string FormatText(std::uint16_t format) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    std::string text = "0x";
    for (unsigned shift = 16; shift > 0; shift -= 4) {
        text += kDigits[(static_cast<unsigned>(format) >> (shift - 4U)) & 0xFU];
    }
    return text;
}

// The usual text of a GUID kept as a subformat: its first three numbers, the lowest byte first, and then its
// last 8 bytes, in small hexadecimal digits.
[[nodiscard]] std::string GuidText(std::span<const std::byte> guid) {
    constexpr std::string_view kDigits = "0123456789abcdef";
    // The bytes in the order of the text, and where a hyphen comes before one.
    constexpr std::array<std::size_t, kSubformatSize> kOrder{3, 2, 1,  0,  5,  4,  7,  6,
                                                             8, 9, 10, 11, 12, 13, 14, 15};
    std::string text;
    for (std::size_t place = 0; place < kOrder.size(); ++place) {
        if (place == 4 || place == 6 || place == 8 || place == 10) {
            text += '-';
        }
        const unsigned value = ByteAt(guid, kOrder[place]);
        text += kDigits[value >> 4U];
        text += kDigits[value & 0xFU];
    }
    return text;
}

[[nodiscard]] std::string BytesText(std::uint64_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// The chunk of a name that the search looks for, or "a chunk": the names of the other chunks are not written,
// since they may be any bytes.
[[nodiscard]] std::string ChunkText(std::span<const std::byte> name) {
    for (const std::string_view known : {kFormatChunk, kDataChunk}) {
        if (IsName(name, 0, known)) {
            return "the chunk \"" + std::string(known) + "\"";
        }
    }
    return "a chunk";
}

// What the search has found until now.
struct Search {
    bool formatFound = false;
    bool dataFound = false;

    [[nodiscard]] bool Done() const noexcept { return formatFound && dataFound; }

    // The chunks still missing, but `current`, which is being read: an empty text when there is none.
    [[nodiscard]] std::string Missing(std::string_view current = {}) const {
        const bool format = !formatFound && current != kFormatChunk;
        const bool data = !dataFound && current != kDataChunk;
        if (format && data) {
            return "the chunks \"fmt \" and \"data\"";
        }
        if (format) {
            return "the chunk \"fmt \"";
        }
        if (data) {
            return "the chunk \"data\"";
        }
        return {};
    }
};

[[nodiscard]] std::string BeforeText(const std::string& missing) {
    return missing.empty() ? std::string{} : ", before " + missing;
}

// The kind of the format of a chunk "fmt " that has every field that the format needs, and the warning of a
// format that the identification does not know.
[[nodiscard]] AudioKind KindOf(std::span<const std::byte> chunk, std::uint16_t format,
                               AudioIdentity& identity) {
    if (format == kPcmFormat) {
        return AudioKind::WavPcm;
    }
    if (format == kMicrosoftAdpcmFormat || format == kImaAdpcmFormat) {
        return AudioKind::WavAdpcm;
    }
    if (format == kExtensibleFormat) {
        const std::span<const std::byte> subformat = chunk.subspan(kSubformatAt, kSubformatSize);
        bool pcm = true;
        for (std::size_t at = 0; at < kSubformatSize; ++at) {
            pcm = pcm && ByteAt(subformat, at) == kPcmSubformat[at];
        }
        if (pcm) {
            return AudioKind::WavPcm;
        }
        identity.warnings.push_back("the subformat " + GuidText(subformat) + " of the format " +
                                    FormatText(format) + " is not the one of PCM, " +
                                    GuidText(std::as_bytes(std::span(kPcmSubformat))) +
                                    ", so the file is another WAV");
        return AudioKind::OtherWav;
    }
    identity.warnings.push_back(
        "the format " + FormatText(format) +
        " is not one that the identification knows, so the file is another WAV: PCM is " +
        FormatText(kPcmFormat) + ", or " + FormatText(kExtensibleFormat) +
        " with the subformat of PCM, and ADPCM is " + FormatText(kMicrosoftAdpcmFormat) + " (Microsoft) or " +
        FormatText(kImaAdpcmFormat) + " (IMA)");
    return AudioKind::OtherWav;
}

// Reads the chunk "fmt " from byte `at` of the file, whose `size` bytes the file has. Gives false, with the
// warning, when its fields are cut.
[[nodiscard]] bool ReadFormat(std::span<const std::byte> file, std::size_t at, std::uint32_t size,
                              AudioIdentity& identity) {
    const std::span<const std::byte> chunk = file.subspan(at + kChunkHeaderSize, size);
    if (size < kFormatFieldsSize) {
        identity.warnings.push_back("the header is cut: the chunk \"fmt \" from byte " + std::to_string(at) +
                                    " has " + BytesText(size) + ", and its fields need " +
                                    std::to_string(kFormatFieldsSize));
        return false;
    }
    const auto format = IntegerAt<std::uint16_t>(chunk, 0);
    identity.wav = WavFormat{.format = format,
                             .channels = IntegerAt<std::uint16_t>(chunk, kChannelsAt),
                             .sampleRate = IntegerAt<std::uint32_t>(chunk, kSampleRateAt),
                             .bitsPerSample = IntegerAt<std::uint16_t>(chunk, kBitsPerSampleAt)};
    if (format == kExtensibleFormat && size < kExtensibleFormatSize) {
        identity.warnings.push_back("the header is cut: the chunk \"fmt \" from byte " + std::to_string(at) +
                                    " has " + BytesText(size) + ", and the subformat of the format " +
                                    FormatText(format) + " needs " + std::to_string(kExtensibleFormatSize));
        return false;
    }
    identity.kind = KindOf(chunk, format, identity);
    return true;
}

// The warning of a file that has no whole header of a chunk at byte `at`, or nothing when it has one.
[[nodiscard]] std::optional<std::string> CutChunkHeader(std::span<const std::byte> file, std::size_t at,
                                                        const Search& search) {
    const std::size_t left = file.size() - at;
    if (left == 0) {
        return "the header is cut: the file ends at byte " + std::to_string(at) +
               BeforeText(search.Missing());
    }
    if (left < kChunkHeaderSize) {
        return "the header is cut: the file ends at byte " + std::to_string(file.size()) +
               ", in the header of " + std::to_string(kChunkHeaderSize) + " bytes of a chunk from byte " +
               std::to_string(at) + BeforeText(search.Missing());
    }
    return std::nullopt;
}

// The name of a chunk that the search still looks for, "fmt " or "data", or an empty text.
[[nodiscard]] std::string_view SoughtName(std::span<const std::byte> name, const Search& search) noexcept {
    if (!search.formatFound && IsName(name, 0, kFormatChunk)) {
        return kFormatChunk;
    }
    if (!search.dataFound && IsName(name, 0, kDataChunk)) {
        return kDataChunk;
    }
    return {};
}

// Reads the chunk whose whole header is at byte `at`, and moves `at` to the next chunk, unless the search is
// done. Gives false, with the warning, when the reading ends at this chunk: it is cut, or its fields are.
[[nodiscard]] bool ReadChunk(std::span<const std::byte> file, std::size_t& at, Search& search,
                             AudioIdentity& identity) {
    const std::span<const std::byte> name = file.subspan(at, kNameSize);
    const auto size = IntegerAt<std::uint32_t>(file, at + kNameSize);
    const std::string_view sought = SoughtName(name, search);
    if (sought == kDataChunk) {
        search.dataFound = true;
        if (search.Done()) {
            return true;
        }
    }
    // Compared in 64 bits: the size of a chunk may be any 32-bit number.
    const std::uint64_t bytesLeft = file.size() - at - kChunkHeaderSize;
    if (size > bytesLeft) {
        identity.warnings.push_back("the header is cut: " + ChunkText(name) + " from byte " +
                                    std::to_string(at) + " has " + BytesText(size) +
                                    ", and the file ends at byte " + std::to_string(file.size()) +
                                    BeforeText(search.Missing(sought)));
        return false;
    }
    if (sought == kFormatChunk) {
        if (!ReadFormat(file, at, size, identity)) {
            return false;
        }
        search.formatFound = true;
    }
    // The byte that completes an odd size, when the file has it: without it, the file ends after the chunk.
    at += kChunkHeaderSize + size;
    if (size % 2 != 0 && at < file.size()) {
        ++at;
    }
    return true;
}

} // namespace

std::optional<AudioIdentity> IdentifyWav(std::span<const std::byte> file) {
    if (!IsName(file, 0, kRiffName) || !StartsName(file, kFormAt, kWaveName)) {
        return std::nullopt;
    }
    AudioIdentity identity;
    identity.kind = AudioKind::OtherWav;
    if (file.size() < kRiffHeaderSize) {
        identity.warnings.push_back("the header is cut: the file has " + BytesText(file.size()) +
                                    ", and the header of a RIFF needs " + std::to_string(kRiffHeaderSize) +
                                    ": \"RIFF\", its size and \"WAVE\"");
        return identity;
    }

    Search search;
    std::size_t at = kRiffHeaderSize;
    for (std::size_t chunks = 0; !search.Done(); ++chunks) {
        if (chunks == kMostWavChunks) {
            identity.warnings.push_back("the reading stops after " + std::to_string(kMostWavChunks) +
                                        " chunks, at byte " + std::to_string(at) +
                                        BeforeText(search.Missing()));
            return identity;
        }
        if (std::optional<std::string> cut = CutChunkHeader(file, at, search)) {
            identity.warnings.push_back(std::move(*cut));
            return identity;
        }
        if (!ReadChunk(file, at, search, identity)) {
            return identity;
        }
    }
    return identity;
}

} // namespace muimport::formats
