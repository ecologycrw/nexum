// The identification of an audio file by its content (CA-09 of slice 7), as the plan of slice 7 writes it
// ("Os áudios no muimport"): the WAV, the Ogg and the MP3, the search of the frames of an MP3 after the other
// two, and the content whose kind is not known, with the exact warning. Every file is written here
// (AudioFiles.hpp).
#include <cstddef>
#include <initializer_list>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "AudioFiles.hpp"
#include "MuImport/Formats/Audio/AudioFile.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"

namespace {

using namespace std::string_view_literals;

using muimport::formats::AudioIdentity;
using muimport::formats::AudioKind;
using muimport::formats::IdentifyAudio;
using muimport::formats::Mp3Format;
using muimport::formats::VorbisFormat;
using muimport::formats::WavFormat;
using muimport::tests::audio::AppendBytes;
using muimport::tests::audio::Bytes;
using muimport::tests::audio::Chunk;
using muimport::tests::audio::Data;
using muimport::tests::audio::FormatFields;
using muimport::tests::audio::Id3Tag;
using muimport::tests::audio::kMpeg1Layer3;
using muimport::tests::audio::kMpeg1Layer3FrameSize;
using muimport::tests::audio::kStartOfStream;
using muimport::tests::audio::OggPage;
using muimport::tests::audio::OggVorbis;
using muimport::tests::audio::Pcm;
using muimport::tests::audio::Samples;
using muimport::tests::audio::Text;
using muimport::tests::audio::TwoFrames;
using muimport::tests::audio::VorbisIdentification;
using muimport::tests::audio::Wav;

constexpr std::string_view kNotKnown =
    "the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a WAV) nor with \"OggS\" (an "
    "Ogg), and no frame of MPEG audio with a second header where it ends starts in its first 65536 bytes (an "
    "MP3)";

[[nodiscard]] Bytes Joined(std::initializer_list<Bytes> parts) {
    Bytes joined;
    for (const Bytes& part : parts) {
        AppendBytes(joined, part);
    }
    return joined;
}

[[nodiscard]] std::vector<std::string_view> Warnings(const AudioIdentity& identity) {
    return {identity.warnings.begin(), identity.warnings.end()};
}

TEST_CASE("[0007-CA-09] the kind of an audio file comes from its content: a WAV, an Ogg or an MP3") {
    const AudioIdentity wav = IdentifyAudio(Wav({Pcm(2, 44'100, 16), Data(4)}));
    CHECK(wav.kind == AudioKind::WavPcm);
    CHECK(wav.wav ==
          std::optional<WavFormat>({.format = 1, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 16}));
    CHECK_FALSE(wav.mp3.has_value());
    CHECK_FALSE(wav.vorbis.has_value());
    CHECK(wav.warnings.empty());

    const AudioIdentity cutWav = IdentifyAudio(Text("RIFF"sv));
    CHECK(cutWav.kind == AudioKind::OtherWav);
    CHECK(Warnings(cutWav) ==
          std::vector<std::string_view>{"the header is cut: the file has 4 bytes, and the "
                                        "header of a RIFF needs 12: \"RIFF\", its size and "
                                        "\"WAVE\""});

    const AudioIdentity ogg = IdentifyAudio(OggVorbis(2, 44'100));
    CHECK(ogg.kind == AudioKind::OggVorbis);
    CHECK(ogg.vorbis == std::optional<VorbisFormat>({.channels = 2, .sampleRate = 44'100}));
    CHECK_FALSE(ogg.wav.has_value());
    CHECK(ogg.warnings.empty());

    const AudioIdentity otherOgg =
        IdentifyAudio(OggPage(1, kStartOfStream, {30}, VorbisIdentification(0, 2, 44'100)));
    CHECK(otherOgg.kind == AudioKind::OtherOgg);
    CHECK(Warnings(otherOgg) ==
          std::vector<std::string_view>{"the version 1 of the first page is not 0, the one "
                                        "of the Ogg of RFC 3533, so the file is another Ogg"});

    const Mp3Format mp3Format{.version = 1, .layer = 3, .channels = 2, .sampleRate = 44'100};
    for (const Bytes& file :
         {TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize),
          Joined({Id3Tag(Samples(50), false), TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize)})}) {
        const AudioIdentity mp3 = IdentifyAudio(file);
        CHECK(mp3.kind == AudioKind::Mp3);
        CHECK(mp3.mp3 == std::optional<Mp3Format>(mp3Format));
        CHECK_FALSE(mp3.wav.has_value());
        CHECK(mp3.warnings.empty());
    }

    const AudioIdentity tagAlone = IdentifyAudio(Id3Tag(Samples(50), false));
    CHECK(tagAlone.kind == AudioKind::Unknown);
    CHECK(Warnings(tagAlone) ==
          std::vector<std::string_view>{
              "the kind is not known: no frame of MPEG audio with a second header where "
              "it ends starts in the 65536 bytes after the ID3v2 tag, which ends at "
              "byte 60"});
}

TEST_CASE("[0007-CA-09] a content that is not a WAV, an Ogg or an MP3 has a kind that is not known, with a "
          "warning") {
    Bytes avi = Wav({Pcm(2, 44'100, 16), Data(4)});
    avi[8] = std::byte{'A'};
    avi[9] = std::byte{'V'};
    avi[10] = std::byte{'I'};
    avi[11] = std::byte{' '};
    const std::vector<Bytes> others{
        Bytes{}, Text("hello"sv), Text("fLaC\x00\x00\x00\x22"sv), Text("Ogg"sv), Text("ID"sv),
        avi,     Samples(70'000),
    };
    for (std::size_t at = 0; at < others.size(); ++at) {
        CAPTURE(at);
        const AudioIdentity identity = IdentifyAudio(others[at]);
        CHECK(identity.kind == AudioKind::Unknown);
        CHECK_FALSE(identity.wav.has_value());
        CHECK_FALSE(identity.mp3.has_value());
        CHECK_FALSE(identity.vorbis.has_value());
        CHECK(Warnings(identity) == std::vector<std::string_view>{kNotKnown});
    }
}

TEST_CASE(
    "[0007-CA-09] the frames of an MP3 are searched after the WAV and the Ogg, since they may be in the "
    "bytes of any file") {
    // A WAV of the format 0x55, whose chunk "data" holds frames of MPEG audio.
    const Bytes frames = TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize);
    const AudioIdentity wav =
        IdentifyAudio(Wav({Chunk("fmt ", FormatFields(0x55, 2, 44'100, 0)), Chunk("data", frames)}));
    CHECK(wav.kind == AudioKind::OtherWav);
    CHECK(wav.wav == std::optional<WavFormat>(
                         {.format = 0x55, .channels = 2, .sampleRate = 44'100, .bitsPerSample = 0}));
    CHECK_FALSE(wav.mp3.has_value());
    REQUIRE(wav.warnings.size() == 1);
    CHECK(wav.warnings.front().starts_with("the format 0x0055 is not one that the identification knows"));

    // An Ogg whose first packet holds them.
    const AudioIdentity ogg = IdentifyAudio(OggPage(0, kStartOfStream, {255, 255, 255, 255}, frames));
    CHECK(ogg.kind == AudioKind::OtherOgg);
    CHECK_FALSE(ogg.mp3.has_value());
    CHECK(Warnings(ogg) ==
          std::vector<std::string_view>{"the first packet, from byte 31, does not start with the "
                                        "type 1 and \"vorbis\" of the identification of a Vorbis, "
                                        "so the file is another Ogg"});
}

} // namespace
