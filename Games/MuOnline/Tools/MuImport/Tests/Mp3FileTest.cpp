// The identification of an MP3 (CA-09 of slice 7), by the public formats of the MPEG-1 and MPEG-2 audio
// (ISO/IEC 11172-3 and 13818-3) and of the ID3v2 tag, as the plan of slice 7 writes them ("Os áudios no
// muimport"): the first frame and its second header, the size of a frame of each version, layer, bitrate,
// sample rate and padding, the tag with and without its footer, the 64 KiB of the search, each field that the
// norms do not allow and each tag that is cut, with the exact warning. Every file is written here, frame by
// frame (AudioFiles.hpp), and the sizes of the frames come from an account of their own in Python, from the
// norms alone (the commit of T19 of slice 7).
#include <array>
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
#include "MuImport/Formats/Audio/Mp3File.hpp"

namespace {

using namespace std::string_view_literals;

using muimport::formats::AudioIdentity;
using muimport::formats::AudioKind;
using muimport::formats::IdentifyMp3;
using muimport::formats::Mp3Format;
using muimport::tests::audio::AppendBytes;
using muimport::tests::audio::Bytes;
using muimport::tests::audio::HeaderBytes;
using muimport::tests::audio::Id3Tag;
using muimport::tests::audio::kMpeg1Layer3;
using muimport::tests::audio::kMpeg1Layer3FrameSize;
using muimport::tests::audio::MpegFrame;
using muimport::tests::audio::MpegHeader;
using muimport::tests::audio::Samples;
using muimport::tests::audio::Text;
using muimport::tests::audio::TwoFrames;

// The numbers of kMpeg1Layer3.
constexpr Mp3Format kMpeg1Layer3Format{.version = 1, .layer = 3, .channels = 2, .sampleRate = 44'100};

// MPEG-2, layer III, 64 kbit/s (the index 8), 22050 Hz (the index 0), mono, without padding: frames of
// 72 × 64,000 ÷ 22,050 = 208 bytes, rounded down.
constexpr MpegHeader kMpeg2Mono{
    .version = 2, .layer = 1, .bitrate = 8, .sampleRate = 0, .padding = 0, .mode = 3};
constexpr std::size_t kMpeg2MonoFrameSize = 208;
constexpr Mp3Format kMpeg2MonoFormat{.version = 2, .layer = 3, .channels = 1, .sampleRate = 22'050};

[[nodiscard]] Bytes Zeros(std::size_t count) {
    return Bytes(count, std::byte{0});
}

[[nodiscard]] Bytes Joined(std::initializer_list<Bytes> parts) {
    Bytes joined;
    for (const Bytes& part : parts) {
        AppendBytes(joined, part);
    }
    return joined;
}

// The header `base` with one field changed.
[[nodiscard]] MpegHeader WithVersion(MpegHeader base, std::uint8_t version) {
    base.version = version;
    return base;
}

[[nodiscard]] MpegHeader WithLayer(MpegHeader base, std::uint8_t layer) {
    base.layer = layer;
    return base;
}

[[nodiscard]] MpegHeader WithBitrate(MpegHeader base, std::uint8_t bitrate) {
    base.bitrate = bitrate;
    return base;
}

[[nodiscard]] MpegHeader WithSampleRate(MpegHeader base, std::uint8_t sampleRate) {
    base.sampleRate = sampleRate;
    return base;
}

[[nodiscard]] MpegHeader WithPadding(MpegHeader base) {
    base.padding = 1;
    return base;
}

[[nodiscard]] MpegHeader WithMode(MpegHeader base, std::uint8_t mode) {
    base.mode = mode;
    return base;
}

// Checks an MP3 identified by its first frame: its numbers, and no warning.
void CheckMp3(std::span<const std::byte> file, const Mp3Format& format) {
    const std::optional<AudioIdentity> identity = IdentifyMp3(file);
    REQUIRE(identity.has_value());
    CHECK(identity->kind == AudioKind::Mp3);
    CHECK(identity->mp3 == std::optional<Mp3Format>(format));
    CHECK_FALSE(identity->wav.has_value());
    CHECK_FALSE(identity->vorbis.has_value());
    CHECK(identity->warnings.empty());
}

// Checks bytes that start with an ID3v2 tag and whose kind is not known: no numbers, and the warning.
void CheckNotKnown(std::span<const std::byte> file, std::string_view warning) {
    const std::optional<AudioIdentity> identity = IdentifyMp3(file);
    REQUIRE(identity.has_value());
    CHECK(identity->kind == AudioKind::Unknown);
    CHECK_FALSE(identity->mp3.has_value());
    REQUIRE(identity->warnings.size() == 1);
    CHECK(identity->warnings.front() == warning);
}

void CheckNotMp3(std::span<const std::byte> file) {
    CHECK_FALSE(IdentifyMp3(file).has_value());
}

TEST_CASE(
    "[0007-CA-09] an MP3 without a tag starts with its first frame, which ends where a second header starts, "
    "and gives the version, the layer, the channels and the sample rate") {
    CheckMp3(TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize), kMpeg1Layer3Format);
    CheckMp3(TwoFrames(kMpeg2Mono, kMpeg2MonoFrameSize), kMpeg2MonoFormat);
    // The modes stereo, joint stereo and dual channel have 2 channels, and mono has 1.
    for (const std::uint8_t mode : {std::uint8_t{0}, std::uint8_t{1}, std::uint8_t{2}}) {
        CAPTURE(mode);
        CheckMp3(TwoFrames(WithMode(kMpeg1Layer3, mode), kMpeg1Layer3FrameSize), kMpeg1Layer3Format);
    }
    CheckMp3(TwoFrames(WithMode(kMpeg1Layer3, 3), kMpeg1Layer3FrameSize),
             {.version = 1, .layer = 3, .channels = 1, .sampleRate = 44'100});
    // Each sample rate of each version: 144 × 128,000 ÷ 48,000 and ÷ 32,000; 72 × 64,000 ÷ 24,000 and
    // ÷ 16,000.
    CheckMp3(TwoFrames(WithSampleRate(kMpeg1Layer3, 1), 384),
             {.version = 1, .layer = 3, .channels = 2, .sampleRate = 48'000});
    CheckMp3(TwoFrames(WithSampleRate(kMpeg1Layer3, 2), 576),
             {.version = 1, .layer = 3, .channels = 2, .sampleRate = 32'000});
    CheckMp3(TwoFrames(WithSampleRate(kMpeg2Mono, 1), 192),
             {.version = 2, .layer = 3, .channels = 1, .sampleRate = 24'000});
    CheckMp3(TwoFrames(WithSampleRate(kMpeg2Mono, 2), 288),
             {.version = 2, .layer = 3, .channels = 1, .sampleRate = 16'000});
}

TEST_CASE("[0007-CA-09] each bitrate of each version and layer gives the size of its frame, and the frame "
          "ends there") {
    // The bytes of a frame of each bitrate index, 1 to 14, at 44100 Hz in MPEG-1 and at 22050 Hz in MPEG-2,
    // without padding, from the account in Python.
    struct Table {
        std::uint8_t version;
        std::uint8_t layer;
        std::array<std::size_t, 14> sizes;
    };
    const std::array<Table, 6> tables{{
        {1, 1, {32, 68, 104, 136, 172, 208, 240, 276, 312, 348, 380, 416, 452, 484}},
        {1, 2, {104, 156, 182, 208, 261, 313, 365, 417, 522, 626, 731, 835, 1044, 1253}},
        {1, 3, {104, 130, 156, 182, 208, 261, 313, 365, 417, 522, 626, 731, 835, 1044}},
        {2, 1, {68, 104, 120, 136, 172, 208, 240, 276, 312, 348, 380, 416, 484, 556}},
        {2, 2, {52, 104, 156, 208, 261, 313, 365, 417, 522, 626, 731, 835, 940, 1044}},
        {2, 3, {26, 52, 78, 104, 130, 156, 182, 208, 261, 313, 365, 417, 470, 522}},
    }};
    for (const Table& table : tables) {
        const Mp3Format format{.version = table.version,
                               .layer = table.layer,
                               .channels = 2,
                               .sampleRate = table.version == 1 ? 44'100U : 22'050U};
        for (std::size_t index = 1; index <= table.sizes.size(); ++index) {
            const MpegHeader header{.version = static_cast<std::uint8_t>(table.version == 1 ? 3 : 2),
                                    .layer = static_cast<std::uint8_t>(4 - table.layer),
                                    .bitrate = static_cast<std::uint8_t>(index),
                                    .sampleRate = 0,
                                    .padding = 0,
                                    .mode = 0};
            const std::size_t size = table.sizes[index - 1];
            CAPTURE(table.version);
            CAPTURE(table.layer);
            CAPTURE(index);
            CheckMp3(TwoFrames(header, size), format);
            // One byte more or less, and the second header is not where the first frame ends.
            CheckNotMp3(TwoFrames(header, size + 1));
            CheckNotMp3(TwoFrames(header, size - 1));
        }
    }
}

TEST_CASE("[0007-CA-09] the padding makes the frame one byte longer, and one slot of 4 bytes in layer I") {
    CheckMp3(TwoFrames(WithPadding(kMpeg1Layer3), 418), kMpeg1Layer3Format);
    CheckNotMp3(TwoFrames(WithPadding(kMpeg1Layer3), kMpeg1Layer3FrameSize));
    // 320 kbit/s, the index 14: 144 × 320,000 ÷ 44,100 + 1.
    CheckMp3(TwoFrames(WithPadding(WithBitrate(kMpeg1Layer3, 14)), 1'045), kMpeg1Layer3Format);
    // The layer I of MPEG-1 at 32 kbit/s, the index 1: (12 × 32,000 ÷ 44,100 + 1) × 4.
    const MpegHeader layer1 = WithBitrate(WithLayer(kMpeg1Layer3, 3), 1);
    const Mp3Format layer1Format{.version = 1, .layer = 1, .channels = 2, .sampleRate = 44'100};
    CheckMp3(TwoFrames(layer1, 32), layer1Format);
    CheckMp3(TwoFrames(WithPadding(layer1), 36), layer1Format);
    CheckNotMp3(TwoFrames(WithPadding(layer1), 33));
    // The layer III of MPEG-2 at 8 kbit/s, the index 1: 72 × 8,000 ÷ 22,050 + 1.
    CheckMp3(TwoFrames(WithPadding(WithBitrate(kMpeg2Mono, 1)), 27), kMpeg2MonoFormat);
}

TEST_CASE(
    "[0007-CA-09] the second header is where the first frame ends, valid by the same rules, and only its "
    "4 bytes are read") {
    // The file ends in the first frame, at its end, or in the second header.
    const Bytes first = MpegFrame(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    CheckNotMp3(first);
    CheckNotMp3(Joined({first, Text("\xFF\xFB\x90"sv)}));
    CheckMp3(Joined({first, HeaderBytes(kMpeg1Layer3)}), kMpeg1Layer3Format);
    // The second header may have other fields, and the numbers are the ones of the first frame.
    CheckMp3(Joined({first, HeaderBytes(kMpeg2Mono)}), kMpeg1Layer3Format);
    // The second header one byte before or after the end of the first frame.
    CheckNotMp3(Joined({MpegFrame(kMpeg1Layer3, 418), MpegFrame(kMpeg1Layer3, kMpeg1Layer3FrameSize)}));
    CheckNotMp3(Joined({MpegFrame(kMpeg1Layer3, 416), MpegFrame(kMpeg1Layer3, kMpeg1Layer3FrameSize)}));
}

TEST_CASE("[0007-CA-09] a header with a field that the norms do not allow is not a frame") {
    // The version 1, the MPEG 2.5 (the version 0, outside the norms), the layer 0, the free bitrate, the
    // bitrate 15 and the sample rate 3, as the second header of a valid first frame, and as a first header.
    const std::vector<MpegHeader> others{
        WithVersion(kMpeg1Layer3, 1), WithVersion(kMpeg1Layer3, 0),  WithLayer(kMpeg1Layer3, 0),
        WithBitrate(kMpeg1Layer3, 0), WithBitrate(kMpeg1Layer3, 15), WithSampleRate(kMpeg1Layer3, 3),
    };
    const Bytes first = MpegFrame(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    for (std::size_t at = 0; at < others.size(); ++at) {
        CAPTURE(at);
        CheckNotMp3(Joined({first, MpegFrame(others[at], kMpeg1Layer3FrameSize)}));
        CheckMp3(Joined({MpegFrame(others[at], kMpeg1Layer3FrameSize),
                         TwoFrames(kMpeg2Mono, kMpeg2MonoFrameSize)}),
                 kMpeg2MonoFormat);
    }
    // The 11 bits of the sync: the byte 0xFE, and the bit 5 of the second byte.
    Bytes noSync = TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    noSync[0] = std::byte{0xFE};
    noSync[kMpeg1Layer3FrameSize] = std::byte{0xFE};
    CheckNotMp3(noSync);
    noSync = TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    noSync[1] = std::byte{0xDB};
    noSync[kMpeg1Layer3FrameSize + 1] = std::byte{0xDB};
    CheckNotMp3(noSync);
}

TEST_CASE(
    "[0007-CA-09] the first frame is searched among the first 65536 bytes, past the headers whose frame "
    "does not end at a second header") {
    CheckMp3(Joined({Samples(1'000), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}), kMpeg1Layer3Format);
    // A header alone, whose frame of 417 bytes ends in the audio of the frames of MPEG-2 after it.
    CheckMp3(Joined({HeaderBytes(kMpeg1Layer3), Samples(10), TwoFrames(kMpeg2Mono, kMpeg2MonoFrameSize)}),
             kMpeg2MonoFormat);
    // The first frame at byte 65535, the last one of the search, and at byte 65536.
    CheckMp3(Joined({Zeros(65'535), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}), kMpeg1Layer3Format);
    CheckNotMp3(Joined({Zeros(65'536), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}));
    CheckNotMp3({});
    CheckNotMp3(Text("RIFF\x24\x00\x00\x00WAVE"sv));
    CheckNotMp3(Samples(70'000));
}

TEST_CASE(
    "[0007-CA-09] the ID3v2 tag at the start is skipped: its 10 bytes, its size in 4 bytes of 7 bits, and "
    "the footer of 10 bytes") {
    // A tag of 16,643 bytes after its header: the bytes 00 01 02 03 of its size.
    const Bytes tag = Id3Tag(Zeros(16'643), false);
    CHECK(Bytes(tag.begin() + 6, tag.begin() + 10) == Text("\x00\x01\x02\x03"sv));
    CheckMp3(Joined({tag, TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}), kMpeg1Layer3Format);
    // The frames in the tag are not read.
    CheckMp3(Joined({Id3Tag(Joined({TwoFrames(kMpeg2Mono, kMpeg2MonoFrameSize), Zeros(100)}), false),
                     TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}),
             kMpeg1Layer3Format);
    CheckMp3(Joined({Id3Tag(TwoFrames(kMpeg2Mono, kMpeg2MonoFrameSize), true),
                     TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}),
             kMpeg1Layer3Format);

    // The 65536 bytes of the search start after the tag, and after its footer: the tag without a footer ends
    // at byte 10, and the one with a footer at byte 20.
    const Bytes frames = TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    CheckMp3(Joined({Id3Tag({}, false), Zeros(65'535), frames}), kMpeg1Layer3Format);
    CheckNotKnown(
        Joined({Id3Tag({}, false), Zeros(65'536), frames}),
        "the kind is not known: no frame of MPEG audio with a second header where it ends starts in the "
        "65536 bytes after the ID3v2 tag, which ends at byte 10");
    CheckMp3(Joined({Id3Tag({}, true), Zeros(65'535), frames}), kMpeg1Layer3Format);
    CheckNotKnown(
        Joined({Id3Tag({}, true), Zeros(65'536), frames}),
        "the kind is not known: no frame of MPEG audio with a second header where it ends starts in the "
        "65536 bytes after the ID3v2 tag, which ends at byte 20");
}

TEST_CASE(
    "[0007-CA-09] a file that is only a tag, or that ends in its header or in its bytes, has a kind that "
    "is not known") {
    CheckNotKnown(
        Id3Tag(Samples(100), false),
        "the kind is not known: no frame of MPEG audio with a second header where it ends starts in the "
        "65536 bytes after the ID3v2 tag, which ends at byte 110");
    CheckNotKnown(Text("ID3"sv),
                  "the header is cut: the file has 3 bytes, and the header of an ID3v2 tag needs "
                  "10, so the kind is not known");
    CheckNotKnown(
        Text("ID3\x04\x00\x00\x00\x00\x01"sv),
        "the header is cut: the file has 9 bytes, and the header of an ID3v2 tag needs 10, so the kind "
        "is not known");
    Bytes cut = Id3Tag(Samples(100), false);
    cut.resize(60);
    CheckNotKnown(cut, "the header is cut: the ID3v2 tag has 110 bytes, and the file ends at byte 60, so the "
                       "kind is not known");
    cut = Id3Tag(Samples(100), true);
    cut.resize(115);
    CheckNotKnown(cut,
                  "the header is cut: the ID3v2 tag has 120 bytes, and the file ends at byte 115, so the "
                  "kind is not known");
    // The largest size, 7F 7F 7F 7F, with and without the footer, compared without asking for memory.
    CheckNotKnown(
        Joined({Text("ID3\x04\x00\x00\x7F\x7F\x7F\x7F"sv), Samples(20)}),
        "the header is cut: the ID3v2 tag has 268435465 bytes, and the file ends at byte 30, so the "
        "kind is not known");
    CheckNotKnown(
        Joined({Text("ID3\x04\x00\x10\x7F\x7F\x7F\x7F"sv), Samples(20)}),
        "the header is cut: the ID3v2 tag has 268435475 bytes, and the file ends at byte 30, so the "
        "kind is not known");
}

TEST_CASE(
    "[0007-CA-09] bytes that break the pattern of the tag are not a tag, and the search starts at byte 0") {
    CheckNotMp3(Text("ID"sv));
    CheckNotMp3(Text("ID3\xFF"sv));
    CheckNotMp3(Text("ID3\x04\x00\x00\x80"sv));
    CheckNotMp3(Text("id3\x04\x00\x00\x00\x00\x00\x00"sv));
    // A size byte of 8 bits: the frames at byte 10 are found from byte 0, and not skipped as a tag of 128
    // bytes.
    CheckMp3(
        Joined({Text("ID3\x04\x00\x00\x00\x00\x00\x80"sv), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}),
        kMpeg1Layer3Format);
    // The first frame at byte 3, whose 0xFF makes the major version, and at byte 4, whose 0xFF makes the
    // minor one: as a tag, the bytes after them would give a tag longer than the file.
    CheckMp3(Joined({Text("ID3"sv), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)}), kMpeg1Layer3Format);
    // 96 kbit/s (the index 7), so the byte 6 of the file, the third of the header, stays below 0x80.
    CheckMp3(Joined({Text("ID3\x04"sv), TwoFrames(WithBitrate(kMpeg1Layer3, 7), 313)}), kMpeg1Layer3Format);
}

} // namespace
