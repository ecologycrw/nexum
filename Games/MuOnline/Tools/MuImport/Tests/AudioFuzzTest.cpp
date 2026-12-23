// Fuzz target of the audio files of the installation (.wav, .mp3 and .ogg) (cmake/NexumFuzzing.cmake),
// [0007-CA-09] and [0007-CA-10]: any bytes give an identification by their content (AudioFile.hpp), never a
// crash. The identification keeps its promises: the first bytes give the kind, a WAV from "RIFF" and "WAVE",
// an Ogg from "OggS", and an MP3 or a kind that is not known from any others; each kind has its numbers and
// no others, and the warnings that it may give, each with its text; the numbers of a WAV are the ones of a
// chunk "fmt " that the file holds whole, and the ones of an MP3 the ones of a header that starts in the
// search after the ID3v2 tag; a tag that ends after the file gives a kind that is not known; an Ogg is a
// Vorbis exactly when its first page and its first packet are the ones of the description, with their
// numbers; and a WAV without warnings and an Ogg Vorbis give the same identification with one byte more at
// their end, since nothing after their header is read. Some seeds hold the largest size of a chunk and of an
// ID3v2 tag, which libFuzzer, with its limit of memory, turns into a failure of an identification that asks
// memory for them.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Audio/AudioFile.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Audio/Mp3File.hpp"

namespace {

using muimport::formats::AudioIdentity;
using muimport::formats::AudioKind;
using muimport::formats::IdentifyAudio;
using muimport::formats::kMp3SearchBytes;
using muimport::formats::Mp3Format;
using muimport::formats::VorbisFormat;
using muimport::formats::WavFormat;

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

[[nodiscard]] unsigned ByteAt(std::span<const std::byte> bytes, std::size_t at) {
    return std::to_integer<unsigned>(bytes[at]);
}

// The u16 and the u32 at `at` of `bytes`, which hold them, the lowest byte first.
[[nodiscard]] std::uint16_t U16At(std::span<const std::byte> bytes, std::size_t at) {
    return static_cast<std::uint16_t>(ByteAt(bytes, at) | (ByteAt(bytes, at + 1) << 8U));
}

[[nodiscard]] std::uint32_t U32At(std::span<const std::byte> bytes, std::size_t at) {
    return std::uint32_t{U16At(bytes, at)} | (std::uint32_t{U16At(bytes, at + 2)} << 16U);
}

// Whether the bytes of `bytes` from `at`, as many as it has up to the size of `text`, are the start of
// `text`.
[[nodiscard]] bool StartsText(std::span<const std::byte> bytes, std::size_t at, std::string_view text) {
    for (std::size_t letter = 0; letter < text.size() && at + letter < bytes.size(); ++letter) {
        if (ByteAt(bytes, at + letter) != static_cast<unsigned char>(text[letter])) {
            return false;
        }
    }
    return true;
}

[[nodiscard]] bool HasText(std::span<const std::byte> bytes, std::size_t at, std::string_view text) {
    return at + text.size() <= bytes.size() && StartsText(bytes, at, text);
}

[[nodiscard]] bool IsWav(AudioKind kind) {
    return kind == AudioKind::WavPcm || kind == AudioKind::WavAdpcm || kind == AudioKind::OtherWav;
}

[[nodiscard]] bool IsOgg(AudioKind kind) {
    return kind == AudioKind::OggVorbis || kind == AudioKind::OtherOgg;
}

// The fewest and the most warnings of each kind: a WAV of PCM or ADPCM, the header cut after its format;
// another WAV, the format that is not known or the header cut before it, and then the header cut after it;
// an MP3 and an Ogg Vorbis, none; another Ogg and a kind that is not known, the one that tells why.
struct WarningCount {
    std::size_t fewest = 0;
    std::size_t most = 0;
};

[[nodiscard]] WarningCount WarningsOf(AudioKind kind) {
    switch (kind) {
    case AudioKind::WavPcm:
    case AudioKind::WavAdpcm:
        return {.fewest = 0, .most = 1};
    case AudioKind::OtherWav:
        return {.fewest = 1, .most = 2};
    case AudioKind::Mp3:
    case AudioKind::OggVorbis:
        return {.fewest = 0, .most = 0};
    case AudioKind::OtherOgg:
    case AudioKind::Unknown:
        break;
    }
    return {.fewest = 1, .most = 1};
}

// The kind, from the first bytes: a WAV exactly when they are "RIFF" and, from byte 8, "WAVE" or its start;
// an Ogg exactly when they are "OggS"; an MP3 or a kind that is not known otherwise. Each kind has its
// numbers and no others, and its warnings, each with its text.
void RequireKindPromises(std::span<const std::byte> file, const AudioIdentity& identity) {
    const AudioKind kind = identity.kind;
    const bool wav = HasText(file, 0, "RIFF") && StartsText(file, 8, "WAVE");
    Require(IsWav(kind) == wav);
    Require(IsOgg(kind) == HasText(file, 0, "OggS"));
    Require(IsWav(kind) || IsOgg(kind) || kind == AudioKind::Mp3 || kind == AudioKind::Unknown);

    Require(IsWav(kind) || !identity.wav.has_value());
    Require(identity.wav.has_value() || (kind != AudioKind::WavPcm && kind != AudioKind::WavAdpcm));
    Require(identity.mp3.has_value() == (kind == AudioKind::Mp3));
    Require(identity.vorbis.has_value() == (kind == AudioKind::OggVorbis));

    const WarningCount count = WarningsOf(kind);
    Require(identity.warnings.size() >= count.fewest && identity.warnings.size() <= count.most);
    Require(
        std::ranges::none_of(identity.warnings, [](const std::string& warning) { return warning.empty(); }));
}

// The chunk "fmt " of a WAV: its fields after the header of 8 bytes of the chunk, and the subformat of the
// format 0xFFFE at byte 24 of them, the one of PCM as the file keeps it.
constexpr std::size_t kChunkHeaderSize = 8;
constexpr std::size_t kRiffHeaderSize = 12;
constexpr std::uint32_t kFormatFieldsSize = 16;
constexpr std::uint32_t kExtensibleFormatSize = 40;
constexpr std::size_t kSubformatAt = 24;
constexpr std::array<std::uint8_t, 16> kPcmSubformat{0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                                                     0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

// Whether the chunk "fmt " whose header is at `at`, with `size` bytes that the file holds, has the subformat
// of PCM.
[[nodiscard]] bool HasPcmSubformat(std::span<const std::byte> file, std::size_t at, std::uint32_t size) {
    if (size < kExtensibleFormatSize) {
        return false;
    }
    const std::size_t from = at + kChunkHeaderSize + kSubformatAt;
    for (std::size_t place = 0; place < kPcmSubformat.size(); ++place) {
        if (ByteAt(file, from + place) != kPcmSubformat[place]) {
            return false;
        }
    }
    return true;
}

// Whether the format of a chunk "fmt " gives `kind`: PCM is 1, or 0xFFFE with the subformat of PCM; ADPCM is
// 2 or 0x11; another WAV is any other format, also 0xFFFE without the subformat of PCM or without the bytes
// of a subformat.
[[nodiscard]] bool FormatGives(AudioKind kind, std::uint16_t format, bool pcmSubformat) {
    const bool pcm = format == 0x0001 || (format == 0xFFFE && pcmSubformat);
    const bool adpcm = format == 0x0002 || format == 0x0011;
    switch (kind) {
    case AudioKind::WavPcm:
        return pcm;
    case AudioKind::WavAdpcm:
        return adpcm;
    case AudioKind::OtherWav:
    case AudioKind::Mp3:
    case AudioKind::OggVorbis:
    case AudioKind::OtherOgg:
    case AudioKind::Unknown:
        break;
    }
    return !pcm && !adpcm;
}

// The numbers of a WAV are the ones of a chunk "fmt " after the header of the RIFF that the file holds whole,
// with at least its 16 bytes of fields, and whose format gives the kind.
void RequireWavNumbers(std::span<const std::byte> file, const AudioIdentity& identity) {
    if (!identity.wav) {
        return;
    }
    const WavFormat& wav = *identity.wav;
    bool found = false;
    for (std::size_t at = kRiffHeaderSize; !found && at + kChunkHeaderSize <= file.size(); ++at) {
        if (!HasText(file, at, "fmt ")) {
            continue;
        }
        const std::uint32_t size = U32At(file, at + 4);
        // Compared in 64 bits: the size of a chunk may be any 32-bit number.
        if (size < kFormatFieldsSize || std::uint64_t{size} > file.size() - at - kChunkHeaderSize) {
            continue;
        }
        const std::size_t fields = at + kChunkHeaderSize;
        found = U16At(file, fields) == wav.format && U16At(file, fields + 2) == wav.channels &&
                U32At(file, fields + 4) == wav.sampleRate && U16At(file, fields + 14) == wav.bitsPerSample &&
                FormatGives(identity.kind, wav.format, HasPcmSubformat(file, at, size));
    }
    Require(found);
}

// The header of an ID3v2 tag at the start of the file: "ID3", the two numbers of its version, each one below
// 0xFF, its flags, and its size in 4 bytes of 7 bits, each one below 0x80, the highest first. It takes those
// 10 bytes, its size and, with the flag 0x10, a footer of 10 bytes.
constexpr std::size_t kTagHeaderSize = 10;

// The bytes of the tag whose whole header starts the file, or nothing when the file does not start with one.
[[nodiscard]] std::optional<std::size_t> TagSize(std::span<const std::byte> file) {
    if (!HasText(file, 0, "ID3") || file.size() < kTagHeaderSize || ByteAt(file, 3) == 0xFF ||
        ByteAt(file, 4) == 0xFF) {
        return std::nullopt;
    }
    std::size_t size = 0;
    for (std::size_t at = 6; at < kTagHeaderSize; ++at) {
        if (ByteAt(file, at) >= 0x80) {
            return std::nullopt;
        }
        size = (size << 7U) | ByteAt(file, at);
    }
    const bool footer = (ByteAt(file, 5) & 0x10U) != 0;
    return kTagHeaderSize + size + (footer ? 10U : 0U);
}

// The numbers of a header of MPEG audio at `at`, which the file holds, or nothing when a field is not valid:
// the 11 bits of the sync; the version at the bits 4 and 3 of the second byte, 3 for MPEG-1 and 2 for
// MPEG-2; the layer at its bits 2 and 1, 3 for I, 2 for II and 1 for III; a bitrate at the 4 highest bits of
// the third byte, neither 0, the free one, nor 15; a sample rate of the version at its bits 3 and 2; and the
// mode at the 2 highest bits of the fourth byte, 3 for mono.
[[nodiscard]] std::optional<Mp3Format> MpegHeaderAt(std::span<const std::byte> file, std::size_t at) {
    constexpr std::array<std::array<std::uint32_t, 3>, 2> kRates{
        {{44'100, 48'000, 32'000}, {22'050, 24'000, 16'000}}};
    const unsigned second = ByteAt(file, at + 1);
    const unsigned third = ByteAt(file, at + 2);
    const unsigned versionBits = (second >> 3U) & 3U;
    const unsigned layerBits = (second >> 1U) & 3U;
    const unsigned bitrate = third >> 4U;
    const unsigned rate = (third >> 2U) & 3U;
    if (ByteAt(file, at) != 0xFF || (second & 0xE0U) != 0xE0U || versionBits < 2 || layerBits == 0 ||
        bitrate == 0 || bitrate == 15 || rate == 3) {
        return std::nullopt;
    }
    const unsigned version = versionBits == 3 ? 1U : 2U;
    return Mp3Format{.version = static_cast<std::uint8_t>(version),
                     .layer = static_cast<std::uint8_t>(4U - layerBits),
                     .channels = static_cast<std::uint16_t>((ByteAt(file, at + 3) >> 6U) == 3 ? 1U : 2U),
                     .sampleRate = kRates[version - 1][rate]};
}

// A tag that ends after the file gives a kind that is not known; and the numbers of an MP3 are the ones of a
// header that starts among the kMp3SearchBytes after the tag, or from the start of a file without one.
void RequireMp3Promises(std::span<const std::byte> file, const AudioIdentity& identity) {
    const std::optional<std::size_t> tag = TagSize(file);
    if (tag && *tag > file.size()) {
        Require(identity.kind == AudioKind::Unknown);
    }
    if (!identity.mp3) {
        return;
    }
    const std::size_t start = tag.value_or(0);
    Require(start <= file.size());
    bool found = false;
    for (std::size_t at = start; !found && at - start < kMp3SearchBytes && at + 4 <= file.size(); ++at) {
        found = MpegHeaderAt(file, at) == identity.mp3;
    }
    Require(found);
}

// The header of the first page of an Ogg has 27 bytes before its table of segments, the version at byte 4,
// the flags at 5 and the count of the segments at 26. The identification of a Vorbis: the type 1 at byte 0 of
// the first packet, "vorbis" at 1, the version at 7, the channels at 11 and the samples per second at 12.
constexpr std::size_t kPageHeaderSize = 27;
constexpr std::size_t kVorbisFieldsSize = 16;

// The numbers of the Vorbis of an Ogg whose first page and first packet are the ones of the description, or
// nothing: the version 0 and the flag 0x02 of the start of a stream; the first packet after the table of
// segments, up to the first segment of fewer than 255 bytes, or all of them, with at least the 16 bytes of
// the fields of the identification, which the file holds; and the type 1, "vorbis", the version 0, and more
// than 0 channels and samples per second.
[[nodiscard]] std::optional<VorbisFormat> VorbisOf(std::span<const std::byte> file) {
    if (file.size() < kPageHeaderSize || ByteAt(file, 4) != 0 || (ByteAt(file, 5) & 0x02U) == 0) {
        return std::nullopt;
    }
    const std::size_t segments = ByteAt(file, 26);
    const std::size_t packet = kPageHeaderSize + segments;
    std::size_t packetSize = 0;
    for (std::size_t segment = 0; segment < segments && packet <= file.size(); ++segment) {
        packetSize += ByteAt(file, kPageHeaderSize + segment);
        if (ByteAt(file, kPageHeaderSize + segment) < 255) {
            break;
        }
    }
    if (packetSize < kVorbisFieldsSize || packet + kVorbisFieldsSize > file.size() ||
        ByteAt(file, packet) != 1 || !HasText(file, packet + 1, "vorbis") || U32At(file, packet + 7) != 0) {
        return std::nullopt;
    }
    const VorbisFormat vorbis{.channels = static_cast<std::uint16_t>(ByteAt(file, packet + 11)),
                              .sampleRate = U32At(file, packet + 12)};
    if (vorbis.channels == 0 || vorbis.sampleRate == 0) {
        return std::nullopt;
    }
    return vorbis;
}

// An Ogg is a Vorbis exactly when its first page and its first packet are the ones of the description, with
// their numbers.
void RequireOggPromises(std::span<const std::byte> file, const AudioIdentity& identity) {
    if (!IsOgg(identity.kind)) {
        return;
    }
    Require(identity.vorbis == VorbisOf(file));
}

[[nodiscard]] bool SameIdentity(const AudioIdentity& left, const AudioIdentity& right) {
    return left.kind == right.kind && left.wav == right.wav && left.mp3 == right.mp3 &&
           left.vorbis == right.vorbis && left.warnings == right.warnings;
}

// A WAV without warnings has found its chunks "fmt " and "data", and an Ogg Vorbis has read the fields of its
// identification: nothing after them is read, so one byte more at the end of the file changes nothing.
void RequireNothingAfterHeader(std::span<const std::byte> file, const AudioIdentity& identity) {
    const bool wholeWav = IsWav(identity.kind) && identity.warnings.empty();
    if (!wholeWav && identity.kind != AudioKind::OggVorbis) {
        return;
    }
    std::vector<std::byte> longer(file.begin(), file.end());
    longer.push_back(std::byte{0});
    Require(SameIdentity(IdentifyAudio(longer), identity));
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const AudioIdentity identity = IdentifyAudio(file);
    RequireKindPromises(file, identity);
    RequireWavNumbers(file, identity);
    RequireMp3Promises(file, identity);
    RequireOggPromises(file, identity);
    RequireNothingAfterHeader(file, identity);
    return 0;
}
