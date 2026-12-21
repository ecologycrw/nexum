// The conversion of one whole file of the installation (CA-11 and CA-12 of slice 3): each kind of file gives
// the outcome of the index of the cache, the result in the format of the engine and the messages in their
// order. Only the refusals that the original game makes too count as refused; every other is a failure. Since
// slice 7, a data table is checked against the profile of its path and never fails: its entry keeps the
// stored checksum and the records, and each difference as a warning; and a .cws without a profile is another
// content (CA-07). An audio file is only identified by its content and never fails: its entry keeps the code
// of its kind and the numbers of its header, and a content that is not the one of its extension is a warning
// (CA-09).
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "AudioFiles.hpp"
#include "JpegWriter.hpp"
#include "KnowledgeCenterTexture.hpp"
#include "ModelBodyWriter.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Formats/Audio/AudioFile.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Table/TableProfile.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "SyntheticModel.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::CheckedTableFile;
using muimport::convert::ConvertedFile;
using muimport::convert::ConvertFile;
using muimport::convert::SourceKind;
using muimport::formats::CheckTable;
using muimport::formats::TableProfile;
using muimport::tests::KnowledgeCenterTgaTexture;
using muimport::tests::audio::Chunk;
using muimport::tests::audio::Data;
using muimport::tests::audio::FormatFields;
using muimport::tests::audio::kMpeg1Layer3;
using muimport::tests::audio::kMpeg1Layer3FrameSize;
using muimport::tests::audio::kStartOfStream;
using muimport::tests::audio::OggPage;
using muimport::tests::audio::OggVorbis;
using muimport::tests::audio::Pcm;
using muimport::tests::audio::Text;
using muimport::tests::audio::TwoFrames;
using muimport::tests::audio::Wav;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::core::Sha256Of;

[[nodiscard]] ConvertedFile Converted(SourceKind kind, const Bytes& file) {
    return ConvertFile(kind, file, Sha256Of(file));
}

[[nodiscard]] Bytes Joined(Bytes first, const Bytes& second) {
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

// A file without a result, refused or failed, with only its reason.
void CheckEnded(const ConvertedFile& file, CacheOutcome outcome, const std::string& reason) {
    CHECK(file.outcome == outcome);
    CHECK(file.resultKind == CacheResultKind::None);
    CHECK(file.result.empty());
    CHECK(file.messages == std::vector<std::string>{reason});
    CHECK(file.counts.empty());
}

// A .OZJ: 24 bytes of prefix and the JPEG.
[[nodiscard]] Bytes JpegTextureFile(const Bytes& jpeg) {
    return Joined(Bytes(muimport::formats::kJpegTexturePrefixSize, std::byte{0}), jpeg);
}

// A model with a warning of each step: the opening (bytes after the encrypted data), the reading of the body
// (bytes after the last bone), the conversion (a bone whose name is not ASCII) and the approximate normals
// (the three corners have the vertex in the root and the normal in its child, which turns between the keys).
[[nodiscard]] Bytes ModelWithEveryWarning() {
    using muimport::tests::BodyBone;
    using muimport::tests::BodyMesh;
    using muimport::tests::BodyPoint;
    const BodyMesh mesh{.vertices = {BodyPoint{.bone = 0, .values = {0, 0, 0}},
                                     BodyPoint{.bone = 0, .values = {1, 0, 0}},
                                     BodyPoint{.bone = 0, .values = {0, 1, 0}}},
                        .normals = {BodyPoint{.bone = 1, .values = {0, 0, 1}}},
                        .uvs = {{0, 0}, {1, 0}, {0, 1}},
                        .triangles = {muimport::tests::BodyTriangle{.vertices = {0, 1, 2, 0}}},
                        .texture = 0,
                        .textureName = "a.jpg"};
    // The keys of the one action: 2 positions and then 2 rotations of each bone.
    const BodyBone root{.name = "raiz", .parent = -1, .keys = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}};
    const BodyBone child{
        .name = "bra\xC3\xA7o", .parent = 0, .keys = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0.5F}};
    Bytes body = muimport::tests::WriteModelBody(
        muimport::tests::BodyDescription{.name = "warnings",
                                         .meshes = {mesh},
                                         .actions = {{.keyCount = 2, .lock = 0}},
                                         .bones = {root, child}});
    body.push_back(std::byte{0x2A});
    Bytes file = muimport::tests::MapCipherModelFile(body);
    file.push_back(std::byte{0x2A});
    return file;
}

TEST_CASE("[0003-CA-12] the synthetic model is converted to the 414 bytes of the model of the engine") {
    const Bytes file = muimport::tests::MapCipherModelFile(muimport::tests::SyntheticModelBody());
    const ConvertedFile converted = Converted(SourceKind::Model, file);
    CHECK(converted.outcome == CacheOutcome::Converted);
    CHECK(converted.resultKind == CacheResultKind::Model);
    CHECK(converted.result.size() == 414);
    CHECK(converted.messages.empty());

    // The result is the model of the engine that the conversion gives, with the SHA-256 of the whole file.
    const auto body = muimport::formats::ReadModelBody(muimport::tests::SyntheticModelBody());
    REQUIRE(body.has_value());
    const auto expected =
        nexum::assets::WriteModel(muimport::convert::ConvertModel(*body, Sha256Of(file)).model);
    REQUIRE(expected.has_value());
    CHECK(converted.result == *expected);
}

TEST_CASE("[0003-CA-12] the messages of a model come from each step, in order: the opening, the reading, the "
          "conversion and the approximate normals") {
    const Bytes file = ModelWithEveryWarning();
    const ConvertedFile converted = Converted(SourceKind::Model, file);
    REQUIRE(converted.outcome == CacheOutcome::Converted);

    const auto opened = muimport::formats::OpenModelFile(file);
    REQUIRE(opened.has_value());
    const auto model = muimport::formats::ReadModelBody(opened->body);
    REQUIRE(model.has_value());
    const auto conversion = muimport::convert::ConvertModel(*model, Sha256Of(file));
    const auto normals = muimport::output::ApproximateNormalWarning(3);
    REQUIRE(opened->warnings.size() == 1);
    REQUIRE(model->warnings.size() == 1);
    REQUIRE(conversion.warnings.size() == 1);
    REQUIRE(normals.has_value());
    CHECK(converted.messages == std::vector<std::string>{opened->warnings[0], model->warnings[0],
                                                         conversion.warnings[0], *normals});
}

TEST_CASE(
    "[0003-CA-12] a model file without the mark BMD is another content, and the version 0x0E a failure") {
    const ConvertedFile other =
        Converted(SourceKind::Model, Bytes{std::byte{'T'}, std::byte{'A'}, std::byte{'B'}});
    CHECK(other.outcome == CacheOutcome::OtherContent);
    CHECK(other.resultKind == CacheResultKind::None);
    CHECK(other.result.empty());
    CHECK(other.messages.empty());
    CHECK(other.counts.empty());

    CheckEnded(
        Converted(SourceKind::Model, Bytes{std::byte{'B'}, std::byte{'M'}, std::byte{'D'}, std::byte{0x0E}}),
        CacheOutcome::Failed,
        "the model has the version 0x0E, which exists in the original game but the Nexum does not read yet "
        "(ADR 0045)");
}

TEST_CASE("[0003-CA-12] a model whose body is refused fails, with its warnings before the reason") {
    const std::string reason = "in the body, the data is cut in the vertices of mesh 0: 3 items of 16 bytes "
                               "from byte 48, but the data "
                               "ends at byte 90";
    Bytes body = muimport::tests::SyntheticModelBody();
    body.resize(90);
    CheckEnded(Converted(SourceKind::Model, muimport::tests::PlainModelFile(body)), CacheOutcome::Failed,
               reason);

    // The bytes after the encrypted data give a warning of the opening, which comes before the reason.
    Bytes file = muimport::tests::MapCipherModelFile(body);
    file.push_back(std::byte{0x2A});
    const ConvertedFile cut = Converted(SourceKind::Model, file);
    CHECK(cut.outcome == CacheOutcome::Failed);
    const auto opened = muimport::formats::OpenModelFile(file);
    REQUIRE(opened.has_value());
    REQUIRE(opened->warnings.size() == 1);
    CHECK(cut.messages == std::vector<std::string>{opened->warnings[0], reason});
}

TEST_CASE("[0003-CA-12] a texture is converted, refused as the original game refuses it, or fails") {
    SUBCASE("the .OZT of 2 × 2 of the knowledge center becomes the 332 bytes of the texture of the engine") {
        const Bytes file = KnowledgeCenterTgaTexture();
        const ConvertedFile converted = Converted(SourceKind::TgaTexture, file);
        CHECK(converted.outcome == CacheOutcome::Converted);
        CHECK(converted.resultKind == CacheResultKind::Texture);
        CHECK(converted.result.size() == 332);
        CHECK(converted.messages.empty());
        CHECK(converted.counts.empty());
        const auto texture = nexum::assets::ParseTexture(converted.result);
        REQUIRE(texture.has_value());
        CHECK(texture->hasAlpha);
        CHECK(texture->source == Sha256Of(file));
    }
    SUBCASE("a .OZJ becomes a texture without an alpha channel") {
        const Bytes file = JpegTextureFile(muimport::tests::FlatJpeg(muimport::tests::JpegImage{}));
        const ConvertedFile converted = Converted(SourceKind::JpegTexture, file);
        CHECK(converted.outcome == CacheOutcome::Converted);
        CHECK(converted.resultKind == CacheResultKind::Texture);
        const auto texture = nexum::assets::ParseTexture(converted.result);
        REQUIRE(texture.has_value());
        CHECK_FALSE(texture->hasAlpha);
        CHECK(texture->source == Sha256Of(file));
    }
    SUBCASE("the refusals of the original game") {
        Bytes bits24 = KnowledgeCenterTgaTexture();
        bits24[20] = std::byte{24};
        CheckEnded(Converted(SourceKind::TgaTexture, bits24), CacheOutcome::Refused,
                   "the TGA has 24 bits per pixel, and the original game reads only 32");
        const Bytes tga = JpegTextureFile(KnowledgeCenterTgaTexture());
        CheckEnded(
            Converted(SourceKind::JpegTexture, tga), CacheOutcome::Refused,
            "the bytes after the prefix are not a JPEG: they start with 00 00, and a JPEG starts with FF D8");
    }
    SUBCASE("the refusals of the Nexum's own") {
        Bytes identification = KnowledgeCenterTgaTexture();
        identification[4] = std::byte{1};
        CheckEnded(
            Converted(SourceKind::TgaTexture, identification), CacheOutcome::Failed,
            "the TGA has an identification of 1 byte, which the files of the original game do not have");
        const Bytes cmyk = JpegTextureFile(muimport::tests::FlatJpeg(
            muimport::tests::JpegImage{.colors = muimport::tests::JpegColors::Cmyk}));
        CheckEnded(Converted(SourceKind::JpegTexture, cmyk), CacheOutcome::Failed,
                   "the JPEG has its colors in CMYK, which the decoder does not turn into RGB");
    }
}

// The entry of a table after the check of its bytes against `profile`, as the reading of an installation
// gives it.
[[nodiscard]] ConvertedFile CheckTableFile(TableProfile profile, const Bytes& file) {
    return CheckedTableFile(CheckTable(file, profile));
}

// A checked table: no result, and the messages and the counts given.
void CheckChecked(const ConvertedFile& file, const std::vector<std::string>& messages,
                  const std::vector<CacheCount>& counts) {
    CHECK(file.outcome == CacheOutcome::Checked);
    CHECK(file.resultKind == CacheResultKind::None);
    CHECK(file.result.empty());
    CHECK(file.messages == messages);
    CHECK(file.counts == counts);
}

TEST_CASE("[0007-CA-07] a table the same as its profile is checked, without a result, with its stored "
          "checksum and its records") {
    using muimport::tests::kBuffEffectChecksum;
    using muimport::tests::kFilterNameChecksum;
    CheckChecked(CheckTableFile(TableProfile::BuffEffect, muimport::tests::BuffEffectFile()), {},
                 {{.name = "checksum", .value = kBuffEffectChecksum}, {.name = "records", .value = 158}});
    CheckChecked(CheckTableFile(TableProfile::FilterName, muimport::tests::FilterNameFile()), {},
                 {{.name = "checksum", .value = kFilterNameChecksum}});
    CheckChecked(CheckTableFile(TableProfile::CwScript, muimport::tests::CameraPathFile()), {},
                 {{.name = "records", .value = 10}});
    CheckChecked(CheckTableFile(TableProfile::Gate, muimport::tests::GateFile(7'168)), {}, {});
}

TEST_CASE("[0007-CA-07] a difference from the profile is a warning of the checked table, and never a "
          "failure") {
    // The checksum stored is kept, also when it is not the one computed.
    CheckChecked(CheckTableFile(TableProfile::ItemSetOption, muimport::tests::ItemSetOptionFile(0)),
                 {"the checksum stored in the 4 last bytes is 0x00000000, and the one computed with the key "
                  "0xA2F1 is 0x659DDA96"},
                 {{.name = "checksum", .value = 0}});
    // After a size that is not the one of the profile, no checksum; the records of the header stay.
    Bytes buffEffect = muimport::tests::BuffEffectFile();
    buffEffect.pop_back();
    CheckChecked(CheckTableFile(TableProfile::BuffEffect, buffEffect),
                 {"the file has 24971 bytes, and the profile BuffEffect, with the counts of its header, has "
                  "24972, so its checksum is not checked"},
                 {{.name = "records", .value = 158}});
    CheckChecked(CheckTableFile(TableProfile::Gate, muimport::tests::GateFile(7'167)),
                 {"the file has 7167 bytes, and the profile Gate has 7168"}, {});
    CheckChecked(CheckTableFile(TableProfile::Credit, {}),
                 {"the file has 0 bytes, and the profile credit has 13200"}, {});
}

TEST_CASE("[0007-CA-07] a .cws without a profile is another content, whatever its bytes") {
    for (const Bytes& file : {muimport::tests::CameraPathFile(), Bytes{}}) {
        const ConvertedFile other = Converted(SourceKind::ScriptWithoutProfile, file);
        CHECK(other.outcome == CacheOutcome::OtherContent);
        CHECK(other.resultKind == CacheResultKind::None);
        CHECK(other.result.empty());
        CHECK(other.messages.empty());
        CHECK(other.counts.empty());
    }
}

// The audio files of the cases below, written by the test (AudioFiles.hpp).

// A WAV of PCM, stereo, of 44,100 samples per second and 16 bits.
[[nodiscard]] Bytes PcmWav() {
    return Wav({Pcm(2, 44'100, 16), Data(8)});
}

// An MP3: two frames of MPEG-1, layer III, stereo, of 44,100 samples per second.
[[nodiscard]] Bytes Mp3() {
    return TwoFrames(kMpeg1Layer3, kMpeg1Layer3FrameSize);
}

// The counts of the three files above.
[[nodiscard]] std::vector<CacheCount> PcmWavCounts() {
    return {{.name = "audio kind", .value = 1},
            {.name = "bits per sample", .value = 16},
            {.name = "channels", .value = 2},
            {.name = "format of the WAV", .value = 1},
            {.name = "samples per second", .value = 44'100}};
}

[[nodiscard]] std::vector<CacheCount> Mp3Counts() {
    return {{.name = "audio kind", .value = 4},
            {.name = "channels", .value = 2},
            {.name = "layer of the MPEG audio", .value = 3},
            {.name = "samples per second", .value = 44'100},
            {.name = "version of the MPEG audio", .value = 1}};
}

[[nodiscard]] std::vector<CacheCount> StereoVorbisCounts() {
    return {{.name = "audio kind", .value = 5},
            {.name = "channels", .value = 2},
            {.name = "samples per second", .value = 44'100}};
}

// The warning of a content that is not the one of the extension, and then the warnings of the identification
// of the same bytes, which its own tests check.
[[nodiscard]] std::vector<std::string> WithWarningsOf(std::vector<std::string> messages, const Bytes& file) {
    const muimport::formats::AudioIdentity identity = muimport::formats::IdentifyAudio(file);
    messages.insert(messages.end(), identity.warnings.begin(), identity.warnings.end());
    return messages;
}

TEST_CASE("[0007-CA-09] an audio file is checked, without a result, with the code of its kind and the "
          "numbers of its header as counts") {
    CheckChecked(Converted(SourceKind::WavAudio, PcmWav()), {}, PcmWavCounts());
    // A WAV of the IMA ADPCM (0x11), mono, of 22,050 samples per second and 4 bits.
    CheckChecked(
        Converted(SourceKind::WavAudio, Wav({Chunk("fmt ", FormatFields(0x11, 1, 22'050, 4)), Data(8)})), {},
        {{.name = "audio kind", .value = 2},
         {.name = "bits per sample", .value = 4},
         {.name = "channels", .value = 1},
         {.name = "format of the WAV", .value = 0x11},
         {.name = "samples per second", .value = 22'050}});
    CheckChecked(Converted(SourceKind::Mp3Audio, Mp3()), {}, Mp3Counts());
    CheckChecked(Converted(SourceKind::OggAudio, OggVorbis(2, 44'100)), {}, StereoVorbisCounts());
    // Another WAV keeps the numbers of its "fmt ", with the warning of its format: the IEEE float (3).
    const Bytes otherWav = Wav({Chunk("fmt ", FormatFields(3, 2, 48'000, 32)), Data(8)});
    CheckChecked(Converted(SourceKind::WavAudio, otherWav), WithWarningsOf({}, otherWav),
                 {{.name = "audio kind", .value = 3},
                  {.name = "bits per sample", .value = 32},
                  {.name = "channels", .value = 2},
                  {.name = "format of the WAV", .value = 3},
                  {.name = "samples per second", .value = 48'000}});
    // Another Ogg has only its kind, with the warning of its first packet.
    const Bytes otherOgg = OggPage(0, kStartOfStream, {7}, Text("\x01theora"));
    CheckChecked(Converted(SourceKind::OggAudio, otherOgg), WithWarningsOf({}, otherOgg),
                 {{.name = "audio kind", .value = 6}});
    CHECK(Converted(SourceKind::WavAudio, otherWav).messages.size() == 1);
    CHECK(Converted(SourceKind::OggAudio, otherOgg).messages.size() == 1);
}

TEST_CASE("[0007-CA-09] a content of another kind than its extension is a warning that comes first, and the "
          "kind and the numbers still come from the content") {
    CheckChecked(Converted(SourceKind::WavAudio, Mp3()),
                 {"the content is an MP3, and not a WAV, as its extension .wav says"}, Mp3Counts());
    CheckChecked(Converted(SourceKind::OggAudio, Mp3()),
                 {"the content is an MP3, and not an Ogg, as its extension .ogg says"}, Mp3Counts());
    CheckChecked(Converted(SourceKind::Mp3Audio, PcmWav()),
                 {"the content is a WAV, and not an MP3, as its extension .mp3 says"}, PcmWavCounts());
    CheckChecked(Converted(SourceKind::OggAudio, PcmWav()),
                 {"the content is a WAV, and not an Ogg, as its extension .ogg says"}, PcmWavCounts());
    CheckChecked(Converted(SourceKind::WavAudio, OggVorbis(2, 44'100)),
                 {"the content is an Ogg, and not a WAV, as its extension .wav says"}, StereoVorbisCounts());
    CheckChecked(Converted(SourceKind::Mp3Audio, OggVorbis(2, 44'100)),
                 {"the content is an Ogg, and not an MP3, as its extension .mp3 says"}, StereoVorbisCounts());
    // The warnings of the identification come after it: another Ogg in a .wav, and a WAV cut before its "fmt
    // " in a .mp3, which has only its kind.
    const Bytes otherOgg = OggPage(0, kStartOfStream, {7}, Text("\x01theora"));
    CheckChecked(
        Converted(SourceKind::WavAudio, otherOgg),
        WithWarningsOf({"the content is an Ogg, and not a WAV, as its extension .wav says"}, otherOgg),
        {{.name = "audio kind", .value = 6}});
    const Bytes cutWav = Wav({});
    CheckChecked(Converted(SourceKind::Mp3Audio, cutWav),
                 WithWarningsOf({"the content is a WAV, and not an MP3, as its extension .mp3 says"}, cutWav),
                 {{.name = "audio kind", .value = 3}});
    CHECK(Converted(SourceKind::WavAudio, otherOgg).messages.size() == 2);
    CHECK(Converted(SourceKind::Mp3Audio, cutWav).messages.size() == 2);
}

TEST_CASE("[0007-CA-09] a content whose kind is not known has only the warning of the identification, in "
          "every extension, and only the count of its kind") {
    using namespace std::string_view_literals;
    const std::string notKnown =
        "the kind is not known: the file starts neither with \"RIFF\" and \"WAVE\" (a WAV) nor with \"OggS\" "
        "(an Ogg), and no frame of MPEG audio with a second header where it ends starts in its first 65536 "
        "bytes "
        "(an MP3)";
    for (const SourceKind kind : {SourceKind::WavAudio, SourceKind::Mp3Audio, SourceKind::OggAudio}) {
        for (const Bytes& file : {Bytes{}, Text("a"sv), Text("ID"sv)}) {
            CAPTURE(file.size());
            CheckChecked(Converted(kind, file), {notKnown}, {{.name = "audio kind", .value = 7}});
        }
    }
}

TEST_CASE("[0007-CA-09] each kind of audio has its own code in the index, and only these codes give a kind") {
    using muimport::convert::AudioKindCode;
    using muimport::convert::AudioKindOfCode;
    using muimport::formats::AudioKind;
    const std::vector<std::pair<AudioKind, std::uint64_t>> codes{
        {AudioKind::WavPcm, 1},    {AudioKind::WavAdpcm, 2}, {AudioKind::OtherWav, 3}, {AudioKind::Mp3, 4},
        {AudioKind::OggVorbis, 5}, {AudioKind::OtherOgg, 6}, {AudioKind::Unknown, 7},
    };
    for (const auto& [kind, code] : codes) {
        CAPTURE(code);
        CHECK(AudioKindCode(kind) == code);
        CHECK(AudioKindOfCode(code) == kind);
    }
    for (const std::uint64_t code :
         {std::uint64_t{0}, std::uint64_t{8}, std::numeric_limits<std::uint64_t>::max()}) {
        CAPTURE(code);
        CHECK(AudioKindOfCode(code) == std::nullopt);
    }
}

} // namespace
