// The identification of an Ogg Vorbis (CA-09 of slice 7), by the public formats of the Ogg of RFC 3533 and of
// the Vorbis I of the Xiph.org, as the plan of slice 7 writes them ("Os áudios no muimport"): the first page,
// its table of segments and its first packet, the identification of a Vorbis with its numbers, each other
// first page or first packet and each header that is cut, with the exact warning, and what is not read. Every
// page is written here, byte by byte (AudioFiles.hpp), with the offsets of the warnings written out.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "AudioFiles.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Audio/OggFile.hpp"

namespace {

using namespace std::string_view_literals;

using muimport::formats::AudioIdentity;
using muimport::formats::AudioKind;
using muimport::formats::IdentifyOgg;
using muimport::formats::VorbisFormat;
using muimport::tests::audio::AppendBytes;
using muimport::tests::audio::Bytes;
using muimport::tests::audio::kStartOfStream;
using muimport::tests::audio::OggPage;
using muimport::tests::audio::OggVorbis;
using muimport::tests::audio::Samples;
using muimport::tests::audio::Text;
using muimport::tests::audio::VorbisIdentification;

[[nodiscard]] Bytes Joined(std::initializer_list<Bytes> parts) {
    Bytes joined;
    for (const Bytes& part : parts) {
        AppendBytes(joined, part);
    }
    return joined;
}

[[nodiscard]] Bytes FirstBytes(Bytes bytes, std::size_t count) {
    bytes.resize(count);
    return bytes;
}

// Checks an Ogg Vorbis: its numbers, and no warning.
void CheckVorbis(std::span<const std::byte> file, const VorbisFormat& format) {
    const std::optional<AudioIdentity> identity = IdentifyOgg(file);
    REQUIRE(identity.has_value());
    CHECK(identity->kind == AudioKind::OggVorbis);
    CHECK(identity->vorbis == std::optional<VorbisFormat>(format));
    CHECK_FALSE(identity->wav.has_value());
    CHECK_FALSE(identity->mp3.has_value());
    CHECK(identity->warnings.empty());
}

// Checks another Ogg: no numbers, and the warning.
void CheckOtherOgg(std::span<const std::byte> file, std::string_view warning) {
    const std::optional<AudioIdentity> identity = IdentifyOgg(file);
    REQUIRE(identity.has_value());
    CHECK(identity->kind == AudioKind::OtherOgg);
    CHECK_FALSE(identity->vorbis.has_value());
    REQUIRE(identity->warnings.size() == 1);
    CHECK(identity->warnings.front() == warning);
}

constexpr std::string_view kNotVorbis = "the first packet, from byte 28, does not start with the type 1 and "
                                        "\"vorbis\" of the identification of a "
                                        "Vorbis, so the file is another Ogg";

TEST_CASE(
    "[0007-CA-09] an Ogg whose first page starts the stream and whose first packet is the identification "
    "of a Vorbis is an Ogg Vorbis, with its channels and its sample rate") {
    CheckVorbis(OggVorbis(2, 44'100), {.channels = 2, .sampleRate = 44'100});
    CheckVorbis(OggVorbis(1, 22'050), {.channels = 1, .sampleRate = 22'050});
    // Each number takes all its bytes, the lowest first.
    CheckVorbis(OggVorbis(255, 0x01020304), {.channels = 255, .sampleRate = 0x01020304});
    // The flags of the end of the stream and of a continued packet are not read, nor the pages after the
    // first.
    CheckVorbis(OggPage(0, 0x06, {30}, VorbisIdentification(0, 2, 44'100)),
                {.channels = 2, .sampleRate = 44'100});
    CheckVorbis(OggPage(0, 0x03, {30}, VorbisIdentification(0, 2, 44'100)),
                {.channels = 2, .sampleRate = 44'100});
    CheckVorbis(Joined({OggVorbis(2, 44'100), OggPage(1, 0, {3}, Samples(3))}),
                {.channels = 2, .sampleRate = 44'100});
}

TEST_CASE(
    "[0007-CA-09] what the identification does not read: the other fields of the page and the rest of the "
    "identification") {
    // The position, the serial number, the number of the page and the checksum, the bytes 6 to 25.
    Bytes fields = OggVorbis(2, 44'100);
    for (std::size_t at = 6; at < 26; ++at) {
        fields[at] = std::byte{0xFF};
    }
    CheckVorbis(fields, {.channels = 2, .sampleRate = 44'100});
    // The bitrates, the sizes of a block and the bit of the framing, the bytes 16 to 29 of the
    // identification.
    Bytes rest = OggVorbis(2, 44'100);
    for (std::size_t at = 28 + 16; at < rest.size(); ++at) {
        rest[at] = std::byte{0xFF};
    }
    CheckVorbis(rest, {.channels = 2, .sampleRate = 44'100});
    // A packet of 16 bytes, and a file that ends after the first 16 bytes of the identification.
    CheckVorbis(OggPage(0, kStartOfStream, {16}, FirstBytes(VorbisIdentification(0, 2, 44'100), 16)),
                {.channels = 2, .sampleRate = 44'100});
    CheckVorbis(FirstBytes(OggVorbis(2, 44'100), 28 + 16), {.channels = 2, .sampleRate = 44'100});
}

TEST_CASE("[0007-CA-09] the first packet starts after the table of segments and takes the segments up to the "
          "first one of fewer than 255 bytes") {
    const Bytes identification = VorbisIdentification(0, 2, 44'100);
    const VorbisFormat format{.channels = 2, .sampleRate = 44'100};
    // Another packet after the first one.
    CheckVorbis(OggPage(0, kStartOfStream, {30, 50}, Joined({identification, Samples(50)})), format);
    // A packet of 300 bytes, and one that goes on in the next page.
    CheckVorbis(OggPage(0, kStartOfStream, {255, 45}, Joined({identification, Samples(270)})), format);
    CheckVorbis(OggPage(0, kStartOfStream, {255}, Joined({identification, Samples(225)})), format);
    // A table of 200 segments: the packet starts at byte 227.
    std::vector<std::uint8_t> segments(200, 1);
    segments.front() = 30;
    CheckVorbis(OggPage(0, kStartOfStream, segments, Joined({identification, Samples(199)})), format);

    // The first segment of fewer than 255 bytes ends the packet, even when the next ones complete the fields.
    CheckOtherOgg(
        OggPage(0, kStartOfStream, {10, 20}, identification),
        "the first packet, from byte 29, has 10 bytes on the first page, and the identification of a "
        "Vorbis needs 16: its type, \"vorbis\", its version, its channels and its samples per second, so "
        "the file is another Ogg");
}

TEST_CASE("[0007-CA-09] bytes that do not start with \"OggS\" are not an Ogg") {
    const std::vector<Bytes> others{
        Bytes{},
        Text("O"sv),
        Text("Ogg"sv),
        Text("oggS"sv),
        Text("OggT"sv),
        Joined({Text("\x00"sv), OggVorbis(2, 44'100)}),
        Text("RIFF\x24\x00\x00\x00WAVE"sv),
        Text("ID3\x04\x00\x00\x00\x00\x00\x00"sv),
    };
    for (std::size_t at = 0; at < others.size(); ++at) {
        CAPTURE(at);
        CHECK_FALSE(IdentifyOgg(others[at]).has_value());
    }
}

TEST_CASE("[0007-CA-09] a first page of another version, or that does not start the stream, is another Ogg") {
    CheckOtherOgg(OggPage(1, kStartOfStream, {30}, VorbisIdentification(0, 2, 44'100)),
                  "the version 1 of the first page is not 0, the one of the Ogg of RFC 3533, so the file is "
                  "another Ogg");
    CheckOtherOgg(
        OggPage(255, kStartOfStream, {30}, VorbisIdentification(0, 2, 44'100)),
        "the version 255 of the first page is not 0, the one of the Ogg of RFC 3533, so the file is "
        "another Ogg");
    CheckOtherOgg(OggPage(0, 0x00, {30}, VorbisIdentification(0, 2, 44'100)),
                  "the first page does not start a stream: its flags 0x00 do not have 0x02, so the file is "
                  "another Ogg");
    CheckOtherOgg(OggPage(0, 0x05, {30}, VorbisIdentification(0, 2, 44'100)),
                  "the first page does not start a stream: its flags 0x05 do not have 0x02, so the file is "
                  "another Ogg");
    CheckOtherOgg(OggPage(0, 0xFD, {30}, VorbisIdentification(0, 2, 44'100)),
                  "the first page does not start a stream: its flags 0xFD do not have 0x02, so the file is "
                  "another Ogg");
}

TEST_CASE("[0007-CA-09] a header of the first page, a table of segments or the fields of a first packet that "
          "are cut give a warning") {
    CheckOtherOgg(Text("OggS"sv), "the header is cut: the file has 4 bytes, and the header of the first page "
                                  "needs 27 before its table of segments");
    CheckOtherOgg(
        FirstBytes(OggVorbis(2, 44'100), 26),
        "the header is cut: the file has 26 bytes, and the header of the first page needs 27 before its "
        "table of segments");
    CheckOtherOgg(
        FirstBytes(OggVorbis(2, 44'100), 27),
        "the header is cut: the first page has a table of 1 segment from byte 27, and the file ends at "
        "byte 27");
    CheckOtherOgg(
        FirstBytes(OggPage(0, kStartOfStream, {30, 40, 50}, {}), 28),
        "the header is cut: the first page has a table of 3 segments from byte 27, and the file ends at "
        "byte 28");
    CheckOtherOgg(
        FirstBytes(OggVorbis(2, 44'100), 28),
        "the header is cut: the first packet, from byte 28, has 30 bytes on the first page, and the file "
        "ends at byte 28");
    CheckOtherOgg(
        FirstBytes(OggVorbis(2, 44'100), 28 + 15),
        "the header is cut: the first packet, from byte 28, has 30 bytes on the first page, and the file "
        "ends at byte 43");
    const Bytes longPacket = Joined({VorbisIdentification(0, 2, 44'100), Samples(270)});
    CheckOtherOgg(FirstBytes(OggPage(0, kStartOfStream, {255, 45}, longPacket), 29 + 15),
                  "the header is cut: the first packet, from byte 29, has 300 bytes on the first page, and "
                  "the file ends at byte 44");
    // A packet shorter than the fields, which the file cuts.
    CheckOtherOgg(
        FirstBytes(OggPage(0, kStartOfStream, {10}, Text("\x01vorbis\x00\x00\x00"sv)), 28 + 5),
        "the header is cut: the first packet, from byte 28, has 10 bytes on the first page, and the file "
        "ends at byte 33");
}

TEST_CASE(
    "[0007-CA-09] a first packet that is not the identification of a Vorbis I, or whose channels or sample "
    "rate are 0, is another Ogg") {
    const std::string_view shortEnd = " on the first page, and the identification of a Vorbis needs 16: its "
                                      "type, \"vorbis\", its version, its channels and its samples per "
                                      "second, so the file is another Ogg";
    CheckOtherOgg(OggPage(0, kStartOfStream, {10}, Text("\x01vorbis\x00\x00\x00"sv)),
                  "the first packet, from byte 28, has 10 bytes" + std::string(shortEnd));
    CheckOtherOgg(OggPage(0, kStartOfStream, {}, {}),
                  "the first packet, from byte 27, has 0 bytes" + std::string(shortEnd));
    CheckOtherOgg(OggPage(0, kStartOfStream, {0, 30}, VorbisIdentification(0, 2, 44'100)),
                  "the first packet, from byte 29, has 0 bytes" + std::string(shortEnd));
    CheckOtherOgg(OggPage(0, kStartOfStream, {15}, FirstBytes(VorbisIdentification(0, 2, 44'100), 15)),
                  "the first packet, from byte 28, has 15 bytes" + std::string(shortEnd));

    // The identification of an Opus, a comment header of a Vorbis (the type 3), the name with a capital, and
    // the start of a FLAC.
    Bytes opus = Text("OpusHead\x01\x02"sv);
    AppendBytes(opus, Samples(9));
    CheckOtherOgg(OggPage(0, kStartOfStream, {19}, opus), kNotVorbis);
    Bytes comment = VorbisIdentification(0, 2, 44'100);
    comment[0] = std::byte{3};
    CheckOtherOgg(OggPage(0, kStartOfStream, {30}, comment), kNotVorbis);
    Bytes capital = VorbisIdentification(0, 2, 44'100);
    capital[1] = std::byte{'V'};
    CheckOtherOgg(OggPage(0, kStartOfStream, {30}, capital), kNotVorbis);
    Bytes lastLetter = VorbisIdentification(0, 2, 44'100);
    lastLetter[6] = std::byte{'S'};
    CheckOtherOgg(OggPage(0, kStartOfStream, {30}, lastLetter), kNotVorbis);
    Bytes flac{std::byte{0x7F}};
    AppendBytes(flac, Text("FLAC"sv));
    AppendBytes(flac, Samples(46));
    CheckOtherOgg(OggPage(0, kStartOfStream, {51}, flac), kNotVorbis);

    CheckOtherOgg(
        OggPage(0, kStartOfStream, {30}, VorbisIdentification(1, 2, 44'100)),
        "the version 1 of the identification of the Vorbis is not 0, the one of Vorbis I, so the file is "
        "another Ogg");
    CheckOtherOgg(
        OggPage(0, kStartOfStream, {30}, VorbisIdentification(0x01000000, 2, 44'100)),
        "the version 16777216 of the identification of the Vorbis is not 0, the one of Vorbis I, so the "
        "file is another Ogg");
    CheckOtherOgg(OggVorbis(0, 44'100),
                  "the identification of the Vorbis has 0 channels, so the file is another Ogg");
    CheckOtherOgg(OggVorbis(2, 0),
                  "the identification of the Vorbis has 0 samples per second, so the file is another Ogg");
    CheckOtherOgg(OggVorbis(0, 0),
                  "the identification of the Vorbis has 0 channels, so the file is another Ogg");
}

} // namespace
