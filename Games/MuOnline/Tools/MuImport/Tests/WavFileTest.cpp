// The identification of a WAV (CA-09 of slice 7), by the public format of the RIFF/WAVE and by the
// WAVEFORMATEXTENSIBLE of Microsoft, as the plan of slice 7 writes them ("Os áudios no muimport"): each kind,
// with its numbers; the chunks, each one completed to an even number, in any order; each header that is cut,
// with the exact warning; and the limit of the chunks. Every WAV is written here, chunk by chunk, with the
// offsets of the warnings written out and not taken from the reader.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Audio/WavFile.hpp"

namespace {

using namespace std::string_view_literals;

using Bytes = std::vector<std::byte>;
using muimport::formats::AudioIdentity;
using muimport::formats::AudioKind;
using muimport::formats::IdentifyWav;
using muimport::formats::WavFormat;

using Guid = std::array<std::uint8_t, 16>;

// The subformats, as a file keeps them: the first three numbers of the GUID, the lowest byte first, and then
// its last 8 bytes. PCM is 00000001-0000-0010-8000-00aa00389b71, and the float of IEEE, 00000003-….
constexpr Guid kPcmSubformat{0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                             0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};
constexpr Guid kFloatSubformat{0x03, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00,
                               0x80, 0x00, 0x00, 0xAA, 0x00, 0x38, 0x9B, 0x71};

void Append(Bytes& bytes, std::string_view text) {
    for (const char letter : text) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
}

void AppendU16(Bytes& bytes, std::uint16_t value) {
    bytes.push_back(std::byte{static_cast<std::uint8_t>(value & 0xFFU)});
    bytes.push_back(std::byte{static_cast<std::uint8_t>(value >> 8U)});
}

void AppendU32(Bytes& bytes, std::uint32_t value) {
    AppendU16(bytes, static_cast<std::uint16_t>(value & 0xFFFFU));
    AppendU16(bytes, static_cast<std::uint16_t>(value >> 16U));
}

void AppendBytes(Bytes& bytes, std::span<const std::byte> more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

// The bytes 1, 2, 3… of a chunk that the identification does not read.
[[nodiscard]] Bytes Samples(std::size_t count) {
    Bytes samples;
    for (std::size_t at = 0; at < count; ++at) {
        samples.push_back(std::byte{static_cast<std::uint8_t>((at + 1) & 0xFFU)});
    }
    return samples;
}

// A chunk whose header says `size` bytes, with `body` after it, as it is: no byte completes an odd size.
[[nodiscard]] Bytes ChunkWithSize(std::string_view name, std::uint32_t size,
                                  std::span<const std::byte> body) {
    Bytes chunk;
    Append(chunk, name);
    AppendU32(chunk, size);
    AppendBytes(chunk, body);
    return chunk;
}

// A whole chunk: its name, its size, its bytes and, after an odd size, the byte 0 that completes it.
[[nodiscard]] Bytes Chunk(std::string_view name, const Bytes& body) {
    Bytes chunk = ChunkWithSize(name, static_cast<std::uint32_t>(body.size()), body);
    if (body.size() % 2 != 0) {
        chunk.push_back(std::byte{0});
    }
    return chunk;
}

// The 16 bytes of the fields of a chunk "fmt ": the format, the channels, the samples per second, the bytes
// per second, the alignment of a block and the bits per sample.
[[nodiscard]] Bytes FormatFields(std::uint16_t format, std::uint16_t channels, std::uint32_t sampleRate,
                                 std::uint16_t bitsPerSample) {
    const auto blockAlign = static_cast<std::uint16_t>(channels * ((bitsPerSample + 7U) / 8U));
    Bytes fields;
    AppendU16(fields, format);
    AppendU16(fields, channels);
    AppendU32(fields, sampleRate);
    AppendU32(fields, sampleRate * blockAlign);
    AppendU16(fields, blockAlign);
    AppendU16(fields, bitsPerSample);
    return fields;
}

// The 40 bytes of a chunk "fmt " of the format 0xFFFE: the fields, the size of the extension (22), the valid
// bits, the mask of the channels and the subformat.
[[nodiscard]] Bytes ExtensibleFields(std::uint16_t channels, std::uint32_t sampleRate,
                                     std::uint16_t bitsPerSample, const Guid& subformat) {
    Bytes fields = FormatFields(0xFFFE, channels, sampleRate, bitsPerSample);
    AppendU16(fields, 22);
    AppendU16(fields, bitsPerSample);
    AppendU32(fields, 3);
    AppendBytes(fields, std::as_bytes(std::span(subformat)));
    return fields;
}

[[nodiscard]] Bytes Pcm(std::uint16_t channels, std::uint32_t sampleRate, std::uint16_t bitsPerSample) {
    return Chunk("fmt ", FormatFields(1, channels, sampleRate, bitsPerSample));
}

[[nodiscard]] Bytes Data(std::size_t count) {
    return Chunk("data", Samples(count));
}

// The header of the RIFF, with the size of what follows it, and the chunks.
[[nodiscard]] Bytes Wav(const std::vector<Bytes>& chunks) {
    Bytes body;
    Append(body, "WAVE");
    for (const Bytes& chunk : chunks) {
        AppendBytes(body, chunk);
    }
    Bytes file;
    Append(file, "RIFF");
    AppendU32(file, static_cast<std::uint32_t>(body.size()));
    AppendBytes(file, body);
    return file;
}

[[nodiscard]] Bytes Text(std::string_view text) {
    Bytes bytes;
    Append(bytes, text);
    return bytes;
}

[[nodiscard]] AudioIdentity Identify(std::span<const std::byte> file) {
    std::optional<AudioIdentity> identity = IdentifyWav(file);
    REQUIRE(identity.has_value());
    return std::move(*identity);
}

// The warnings of an identification, one per line, so a failure shows them.
[[nodiscard]] std::string Lines(const std::vector<std::string>& warnings) {
    std::string lines;
    for (const std::string& warning : warnings) {
        lines += warning;
        lines += '\n';
    }
    return lines;
}

[[nodiscard]] std::string Expected(std::initializer_list<std::string_view> warnings) {
    std::string lines;
    for (const std::string_view warning : warnings) {
        lines += warning;
        lines += '\n';
    }
    return lines;
}

// Checks a WAV identified without a warning, with its kind and its numbers.
void CheckWithoutWarning(std::span<const std::byte> file, AudioKind kind, const WavFormat& format) {
    const AudioIdentity identity = Identify(file);
    CHECK(identity.kind == kind);
    CHECK(identity.wav == std::optional<WavFormat>(format));
    CHECK(Lines(identity.warnings) == Expected({}));
}

// Checks a WAV whose header is cut before its numbers: another WAV, without numbers, and the warning.
void CheckCutBeforeNumbers(std::span<const std::byte> file, std::string_view warning) {
    const AudioIdentity identity = Identify(file);
    CHECK(identity.kind == AudioKind::OtherWav);
    CHECK_FALSE(identity.wav.has_value());
    CHECK(Lines(identity.warnings) == Expected({warning}));
}

constexpr std::string_view kUnknownFormatEnd =
    " is not one that the identification knows, so the file is another "
    "WAV: PCM is 0x0001, or 0xFFFE with the subformat of PCM, and ADPCM "
    "is 0x0002 (Microsoft) or 0x0011 (IMA)";

TEST_CASE(
    "[0007-CA-09] a WAV of the format 1 is PCM, with its channels, its samples per second and its bits per "
    "sample") {
    CheckWithoutWarning(Wav({Pcm(2, 44'100, 16), Data(8)}), AudioKind::WavPcm,
                        {.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16});
    CheckWithoutWarning(Wav({Pcm(1, 22'050, 8), Data(5)}), AudioKind::WavPcm,
                        {.format = 1, .channels = 1, .sampleRate = 22'050, .bitsPerSample = 8});
    // The lowest and the highest of the other rates of the copy of the knowledge center ("Os áudios
    // analisados").
    CheckWithoutWarning(Wav({Pcm(1, 6'116, 8), Data(2)}), AudioKind::WavPcm,
                        {.format = 1, .channels = 1, .sampleRate = 6'116, .bitsPerSample = 8});
    CheckWithoutWarning(Wav({Pcm(2, 55'400, 16), Data(4)}), AudioKind::WavPcm,
                        {.format = 1, .channels = 2, .sampleRate = 55'400, .bitsPerSample = 16});
    // Each number takes all its bytes.
    CheckWithoutWarning(Wav({Pcm(0x0102, 0x01020304, 0x0A0B), Data(0)}), AudioKind::WavPcm,
                        {.format = 1, .channels = 0x0102, .sampleRate = 0x01020304, .bitsPerSample = 0x0A0B});
}

TEST_CASE("[0007-CA-09] a WAV of the format 0xFFFE with the subformat of PCM is PCM") {
    CheckWithoutWarning(Wav({Chunk("fmt ", ExtensibleFields(2, 48'000, 24, kPcmSubformat)), Data(6)}),
                        AudioKind::WavPcm,
                        {.format = 0xFFFE, .channels = 2, .sampleRate = 48'000, .bitsPerSample = 24});
    // A longer chunk "fmt " keeps the subformat at its byte 24.
    Bytes longer = ExtensibleFields(1, 44'100, 16, kPcmSubformat);
    AppendU16(longer, 0x7777);
    CheckWithoutWarning(Wav({Chunk("fmt ", longer), Data(2)}), AudioKind::WavPcm,
                        {.format = 0xFFFE, .channels = 1, .sampleRate = 44'100, .bitsPerSample = 16});
}

TEST_CASE(
    "[0007-CA-09] a WAV of the format 2 (Microsoft) or 0x11 (IMA) is ADPCM, with a chunk \"fmt \" longer "
    "than its 16 bytes") {
    // The Microsoft ADPCM has 32 more bytes in its extension, and the IMA ADPCM 2.
    Bytes microsoft = FormatFields(2, 1, 22'050, 4);
    AppendU16(microsoft, 32);
    AppendBytes(microsoft, Samples(32));
    CheckWithoutWarning(Wav({Chunk("fmt ", microsoft), Data(9)}), AudioKind::WavAdpcm,
                        {.format = 2, .channels = 1, .sampleRate = 22'050, .bitsPerSample = 4});
    Bytes ima = FormatFields(0x11, 2, 44'100, 4);
    AppendU16(ima, 2);
    AppendU16(ima, 1'017);
    CheckWithoutWarning(Wav({Chunk("fmt ", ima), Data(9)}), AudioKind::WavAdpcm,
                        {.format = 0x11, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 4});
}

TEST_CASE("[0007-CA-09] a WAV of another format is another WAV, with its numbers and a warning") {
    for (const std::uint16_t format :
         {std::uint16_t{0x0000}, std::uint16_t{0x0003}, std::uint16_t{0x0055}, std::uint16_t{0x0010},
          std::uint16_t{0x0012}, std::uint16_t{0x0101}, std::uint16_t{0xFFFF}}) {
        CAPTURE(format);
        const AudioIdentity identity =
            Identify(Wav({Chunk("fmt ", FormatFields(format, 2, 44'100, 32)), Data(8)}));
        CHECK(identity.kind == AudioKind::OtherWav);
        CHECK(identity.wav ==
              std::optional<WavFormat>(
                  {.format = format, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 32}));
        REQUIRE(identity.warnings.size() == 1);
        CHECK(identity.warnings.front().ends_with(kUnknownFormatEnd));
    }
    CHECK(Lines(Identify(Wav({Chunk("fmt ", FormatFields(3, 2, 44'100, 32)), Data(8)})).warnings) ==
          "the format 0x0003" + std::string(kUnknownFormatEnd) + "\n");
    CHECK(Lines(Identify(Wav({Chunk("fmt ", FormatFields(0xABCD, 1, 8'000, 8)), Data(8)})).warnings) ==
          "the format 0xABCD" + std::string(kUnknownFormatEnd) + "\n");
}

TEST_CASE("[0007-CA-09] a WAV of the format 0xFFFE with another subformat is another WAV, with a warning") {
    const AudioIdentity floats =
        Identify(Wav({Chunk("fmt ", ExtensibleFields(2, 48'000, 32, kFloatSubformat)), Data(8)}));
    CHECK(floats.kind == AudioKind::OtherWav);
    CHECK(floats.wav == std::optional<WavFormat>(
                            {.format = 0xFFFE, .channels = 2, .sampleRate = 48'000, .bitsPerSample = 32}));
    CHECK(
        Lines(floats.warnings) ==
        Expected(
            {"the subformat 00000003-0000-0010-8000-00aa00389b71 of the format 0xFFFE is not the one of PCM, "
             "00000001-0000-0010-8000-00aa00389b71, so the file is another WAV"}));

    // The whole subformat counts, up to its last byte.
    Guid lastApart = kPcmSubformat;
    lastApart.back() = 0x72;
    CHECK(
        Lines(Identify(Wav({Chunk("fmt ", ExtensibleFields(1, 44'100, 16, lastApart)), Data(2)})).warnings) ==
        Expected(
            {"the subformat 00000001-0000-0010-8000-00aa00389b72 of the format 0xFFFE is not the one of PCM, "
             "00000001-0000-0010-8000-00aa00389b71, so the file is another WAV"}));
    // The text of the GUID takes its first three numbers with the lowest byte first.
    Guid counted{};
    for (std::size_t at = 0; at < counted.size(); ++at) {
        counted[at] = static_cast<std::uint8_t>(at);
    }
    CHECK(
        Lines(Identify(Wav({Chunk("fmt ", ExtensibleFields(1, 44'100, 16, counted)), Data(2)})).warnings) ==
        Expected(
            {"the subformat 03020100-0504-0706-0809-0a0b0c0d0e0f of the format 0xFFFE is not the one of PCM, "
             "00000001-0000-0010-8000-00aa00389b71, so the file is another WAV"}));
}

TEST_CASE(
    "[0007-CA-09] the chunks are skipped, each completed to an even number, until \"fmt \" and \"data\", in "
    "any order") {
    const WavFormat pcm{.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16};
    // A chunk of 5 bytes and its byte 0, before "fmt ".
    CheckWithoutWarning(Wav({Chunk("LIST", Samples(5)), Pcm(2, 44'100, 16), Data(4)}), AudioKind::WavPcm,
                        pcm);
    // "data" before "fmt ", with an odd size and its byte 0.
    CheckWithoutWarning(Wav({Data(3), Pcm(2, 44'100, 16)}), AudioKind::WavPcm, pcm);
    CheckWithoutWarning(
        Wav({Chunk("fact", Samples(4)), Data(7), Chunk("LIST", Samples(1)), Pcm(2, 44'100, 16)}),
        AudioKind::WavPcm, pcm);
    // The names have their case: "FMT " and "DATA" are other chunks.
    CheckWithoutWarning(Wav({Chunk("FMT ", FormatFields(3, 1, 8'000, 8)), Chunk("DATA", Samples(2)),
                             Pcm(2, 44'100, 16), Data(4)}),
                        AudioKind::WavPcm, pcm);
    // The first "fmt " counts, and another one is skipped.
    CheckWithoutWarning(Wav({Pcm(2, 44'100, 16), Chunk("fmt ", FormatFields(3, 1, 8'000, 8)), Data(4)}),
                        AudioKind::WavPcm, pcm);
    const AudioIdentity firstOther =
        Identify(Wav({Chunk("fmt ", FormatFields(3, 1, 8'000, 8)), Pcm(2, 44'100, 16), Data(4)}));
    CHECK(firstOther.kind == AudioKind::OtherWav);
    CHECK(Lines(firstOther.warnings) == "the format 0x0003" + std::string(kUnknownFormatEnd) + "\n");
}

TEST_CASE("[0007-CA-09] bytes that do not start with \"RIFF\" and \"WAVE\", or its start, are not a WAV") {
    Bytes avi = Wav({Pcm(2, 44'100, 16), Data(4)});
    avi[8] = std::byte{'A'};
    avi[9] = std::byte{'V'};
    avi[10] = std::byte{'I'};
    avi[11] = std::byte{' '};
    Bytes lastLetter = Wav({Pcm(2, 44'100, 16), Data(4)});
    lastLetter[11] = std::byte{'X'};
    Bytes rifx = Wav({Pcm(2, 44'100, 16), Data(4)});
    rifx[3] = std::byte{'X'};
    Bytes small = Wav({Pcm(2, 44'100, 16), Data(4)});
    small[0] = std::byte{'r'};
    small[8] = std::byte{'w'};
    const std::vector<Bytes> others{
        Bytes{},
        Text("R"sv),
        Text("RIF"sv),
        Text("RIFX\x10\x00\x00\x00WAVE"sv),
        Text("OggS"sv),
        Text("ID3\x04"sv),
        Text("RIFF\x10\x00\x00\x00WAX"sv),
        Text("RIFF\x10\x00\x00\x00X"sv),
        avi,
        lastLetter,
        rifx,
        small,
    };
    for (std::size_t at = 0; at < others.size(); ++at) {
        CAPTURE(at);
        CHECK_FALSE(IdentifyWav(others[at]).has_value());
    }
}

TEST_CASE("[0007-CA-09] a header of the RIFF that is cut after \"RIFF\" is another WAV, with a warning") {
    CheckCutBeforeNumbers(Text("RIFF"sv),
                          "the header is cut: the file has 4 bytes, and the header of a RIFF needs "
                          "12: \"RIFF\", its size and \"WAVE\"");
    CheckCutBeforeNumbers(Text("RIFF\x10\x00\x00"sv),
                          "the header is cut: the file has 7 bytes, and the header of a "
                          "RIFF needs 12: \"RIFF\", its size and \"WAVE\"");
    CheckCutBeforeNumbers(
        Text("RIFF\x10\x00\x00\x00WAV"sv),
        "the header is cut: the file has 11 bytes, and the header of a RIFF needs 12: \"RIFF\", "
        "its size and \"WAVE\"");
}

TEST_CASE("[0007-CA-09] a file that ends before \"fmt \" or \"data\" has a cut header") {
    CheckCutBeforeNumbers(
        Wav({}), "the header is cut: the file ends at byte 12, before the chunks \"fmt \" and \"data\"");
    CheckCutBeforeNumbers(Wav({Data(4)}),
                          "the header is cut: the file ends at byte 24, before the chunk \"fmt \"");
    CheckCutBeforeNumbers(
        Wav({Chunk("LIST", Samples(6))}),
        "the header is cut: the file ends at byte 26, before the chunks \"fmt \" and \"data\"");

    // After "fmt ", the identification keeps the kind and the numbers.
    const AudioIdentity withoutData = Identify(Wav({Pcm(2, 44'100, 16)}));
    CHECK(withoutData.kind == AudioKind::WavPcm);
    CHECK(withoutData.wav ==
          std::optional<WavFormat>({.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16}));
    CHECK(Lines(withoutData.warnings) ==
          Expected({"the header is cut: the file ends at byte 36, before the chunk \"data\""}));
    // A chunk of 3 bytes without the byte that completes it: the file ends after it.
    Bytes withoutPad = Wav({Pcm(2, 44'100, 16)});
    AppendBytes(withoutPad, ChunkWithSize("LIST", 3, Samples(3)));
    CHECK(Lines(Identify(withoutPad).warnings) ==
          Expected({"the header is cut: the file ends at byte 47, before the chunk \"data\""}));
    // The warnings come in the order of the file: the format, then the end of the file.
    const std::string unknownFormat = "the format 0x0003" + std::string(kUnknownFormatEnd);
    CHECK(
        Lines(Identify(Wav({Chunk("fmt ", FormatFields(3, 1, 8'000, 8))})).warnings) ==
        Expected({unknownFormat, "the header is cut: the file ends at byte 36, before the chunk \"data\""}));
}

TEST_CASE("[0007-CA-09] a header of a chunk that is cut gives a warning") {
    Bytes file = Wav({Pcm(2, 44'100, 16)});
    AppendBytes(file, Text("data\x01"sv));
    CHECK(
        Lines(Identify(file).warnings) ==
        Expected(
            {"the header is cut: the file ends at byte 41, in the header of 8 bytes of a chunk from byte 36, "
             "before the chunk \"data\""}));
    Bytes first = Wav({});
    AppendBytes(first, Text("fmt \x10\x00\x00"sv));
    CheckCutBeforeNumbers(first,
                          "the header is cut: the file ends at byte 19, in the header of 8 bytes of a chunk "
                          "from byte 12, before the chunks \"fmt \" and \"data\"");
}

TEST_CASE("[0007-CA-09] a chunk longer than the bytes that remain gives a warning, in 64 bits") {
    const Bytes fields = FormatFields(1, 2, 44'100, 16);
    CheckCutBeforeNumbers(
        Wav({ChunkWithSize("fmt ", 16, std::span(fields).first(10))}),
        "the header is cut: the chunk \"fmt \" from byte 12 has 16 bytes, and the file ends at "
        "byte 30, before the chunk \"data\"");
    CheckCutBeforeNumbers(
        Wav({Data(2), ChunkWithSize("fmt ", 17, fields)}),
        "the header is cut: the chunk \"fmt \" from byte 22 has 17 bytes, and the file ends at "
        "byte 46");
    CheckCutBeforeNumbers(
        Wav({ChunkWithSize("fmt ", 0xFFFF'FFFF, fields)}),
        "the header is cut: the chunk \"fmt \" from byte 12 has 4294967295 bytes, and the file ends "
        "at byte 36, before the chunk \"data\"");
    CheckCutBeforeNumbers(
        Wav({ChunkWithSize("data", 1'000, Samples(10))}),
        "the header is cut: the chunk \"data\" from byte 12 has 1000 bytes, and the file ends at "
        "byte 30, before the chunk \"fmt \"");
    CheckCutBeforeNumbers(
        Wav({ChunkWithSize("LIST", 100, Samples(20))}),
        "the header is cut: a chunk from byte 12 has 100 bytes, and the file ends at byte 40, "
        "before the chunks \"fmt \" and \"data\"");
    CheckCutBeforeNumbers(
        Wav({ChunkWithSize("LIST", 0x8000'0000, Samples(1))}),
        "the header is cut: a chunk from byte 12 has 2147483648 bytes, and the file ends at byte "
        "21, before the chunks \"fmt \" and \"data\"");
    // A chunk named "fmt " after the first one is like any other.
    const AudioIdentity second = Identify(Wav({Pcm(2, 44'100, 16), ChunkWithSize("fmt ", 40, fields)}));
    CHECK(second.kind == AudioKind::WavPcm);
    CHECK(
        Lines(second.warnings) ==
        Expected(
            {"the header is cut: the chunk \"fmt \" from byte 36 has 40 bytes, and the file ends at byte 60, "
             "before the chunk \"data\""}));
}

TEST_CASE("[0007-CA-09] a chunk \"fmt \" smaller than its fields, or than the subformat of 0xFFFE, has a cut "
          "header") {
    const Bytes fields = FormatFields(1, 2, 44'100, 16);
    CheckCutBeforeNumbers(
        Wav({Chunk("fmt ", Bytes(fields.begin(), fields.begin() + 14)), Data(4)}),
        "the header is cut: the chunk \"fmt \" from byte 12 has 14 bytes, and its fields need 16");
    CheckCutBeforeNumbers(
        Wav({Chunk("fmt ", Bytes(fields.begin(), fields.begin() + 15)), Data(4)}),
        "the header is cut: the chunk \"fmt \" from byte 12 has 15 bytes, and its fields need 16");
    CheckCutBeforeNumbers(
        Wav({Chunk("fmt ", {}), Data(4)}),
        "the header is cut: the chunk \"fmt \" from byte 12 has 0 bytes, and its fields need 16");

    // The format 0xFFFE without its subformat keeps its numbers.
    Bytes extensible = FormatFields(0xFFFE, 2, 44'100, 16);
    AppendU16(extensible, 0);
    const AudioIdentity shortExtensible = Identify(Wav({Chunk("fmt ", extensible), Data(4)}));
    CHECK(shortExtensible.kind == AudioKind::OtherWav);
    CHECK(shortExtensible.wav ==
          std::optional<WavFormat>(
              {.format = 0xFFFE, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16}));
    CHECK(
        Lines(shortExtensible.warnings) ==
        Expected({"the header is cut: the chunk \"fmt \" from byte 12 has 18 bytes, and the subformat of the "
                  "format 0xFFFE needs 40"}));
    Bytes almost = ExtensibleFields(2, 44'100, 16, kPcmSubformat);
    almost.pop_back();
    CHECK(
        Lines(Identify(Wav({Chunk("fmt ", almost), Data(4)})).warnings) ==
        Expected({"the header is cut: the chunk \"fmt \" from byte 12 has 39 bytes, and the subformat of the "
                  "format 0xFFFE needs 40"}));
}

TEST_CASE("[0007-CA-09] nothing after \"fmt \" and \"data\" is read: the samples, the bytes after the chunks "
          "and the "
          "size of the RIFF give no warning") {
    const WavFormat pcm{.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16};
    // "data" says more bytes than the file has: its samples are not read.
    CheckWithoutWarning(Wav({Pcm(2, 44'100, 16), ChunkWithSize("data", 100'000, Samples(10))}),
                        AudioKind::WavPcm, pcm);
    // "data" of an odd size, the last chunk, without the byte that completes it.
    CheckWithoutWarning(Wav({Pcm(2, 44'100, 16), ChunkWithSize("data", 3, Samples(3))}), AudioKind::WavPcm,
                        pcm);
    // A byte after the chunks, which the size of the RIFF does not count, and a chunk cut after them.
    Bytes oneMore = Wav({Pcm(2, 44'100, 16), Data(4)});
    oneMore.push_back(std::byte{0});
    CheckWithoutWarning(oneMore, AudioKind::WavPcm, pcm);
    Bytes cutAfter = Wav({Pcm(2, 44'100, 16), Data(4)});
    AppendBytes(cutAfter, Text("LIST\xFF"sv));
    CheckWithoutWarning(cutAfter, AudioKind::WavPcm, pcm);
    // The size of the RIFF is not compared with the file.
    for (const std::uint8_t value : {std::uint8_t{0x00}, std::uint8_t{0xFF}}) {
        Bytes size = Wav({Pcm(2, 44'100, 16), Data(4)});
        for (std::size_t at = 4; at < 8; ++at) {
            size[at] = std::byte{value};
        }
        CheckWithoutWarning(size, AudioKind::WavPcm, pcm);
    }
}

TEST_CASE("[0007-CA-09] the search reads at most 1000 chunks, \"fmt \" and \"data\" included") {
    const auto withEmptyChunks = [](std::size_t count, std::vector<Bytes> last) {
        std::vector<Bytes> chunks(count, Chunk("junk", {}));
        for (Bytes& chunk : last) {
            chunks.push_back(std::move(chunk));
        }
        return Wav(chunks);
    };
    const WavFormat pcm{.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16};
    CheckWithoutWarning(withEmptyChunks(998, {Pcm(2, 44'100, 16), Data(4)}), AudioKind::WavPcm, pcm);
    CheckWithoutWarning(withEmptyChunks(998, {Data(4), Pcm(2, 44'100, 16)}), AudioKind::WavPcm, pcm);

    // "fmt " is the chunk 1000: its numbers count, and "data", the chunk 1001, is not read.
    const AudioIdentity formatLast = Identify(withEmptyChunks(999, {Pcm(2, 44'100, 16), Data(4)}));
    CHECK(formatLast.kind == AudioKind::WavPcm);
    CHECK(formatLast.wav == std::optional<WavFormat>(pcm));
    CHECK(Lines(formatLast.warnings) ==
          Expected({"the reading stops after 1000 chunks, at byte 8028, before the chunk \"data\""}));
    CheckCutBeforeNumbers(withEmptyChunks(999, {Data(4), Pcm(2, 44'100, 16)}),
                          "the reading stops after 1000 chunks, at byte 8016, before the chunk \"fmt \"");
    CheckCutBeforeNumbers(withEmptyChunks(1'000, {Pcm(2, 44'100, 16), Data(4)}),
                          "the reading stops after 1000 chunks, at byte 8012, before the chunks \"fmt \" and "
                          "\"data\"");
}

} // namespace
