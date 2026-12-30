#include "MuImport/Convert/FileConversion.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numeric>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Convert/GroundConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Convert/ModelConversion.hpp"
#include "MuImport/Convert/ModelCounts.hpp"
#include "MuImport/Convert/TextureConversion.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Audio/AudioFile.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Ground/GroundFile.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::convert {

namespace {

using formats::AudioKind;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::core::Sha256Digest;

// An audio file: its kind, its extension and the content that its extension says, as a message writes it.
struct AudioExtension {
    SourceKind kind;
    std::string_view extension;
    std::string_view content;
};

constexpr std::array<AudioExtension, 3> kAudioExtensions{{
    {.kind = SourceKind::WavAudio, .extension = "wav", .content = "a WAV"},
    {.kind = SourceKind::Mp3Audio, .extension = "mp3", .content = "an MP3"},
    {.kind = SourceKind::OggAudio, .extension = "ogg", .content = "an Ogg"},
}};

// The kinds of audio, each at the place of its code less 1 (AudioKindCode).
constexpr std::array<AudioKind, 7> kAudioKindCodes{
    AudioKind::WavPcm,    AudioKind::WavAdpcm, AudioKind::OtherWav, AudioKind::Mp3,
    AudioKind::OggVorbis, AudioKind::OtherOgg, AudioKind::Unknown};

void Append(std::vector<std::string>& messages, std::vector<std::string> more) {
    messages.insert(messages.end(), std::make_move_iterator(more.begin()),
                    std::make_move_iterator(more.end()));
}

// The file ends without a result: refused or failed, with the reason after its warnings.
[[nodiscard]] ConvertedFile Ended(ConvertedFile file, CacheOutcome outcome, std::string reason) {
    file.outcome = outcome;
    file.messages.push_back(std::move(reason));
    return file;
}

// The writing of the engine refuses only what breaks its rules, and the conversions promise to keep them: a
// refusal here would be a fault of the importer, which the file shows as a failure, with the reason.
[[nodiscard]] ConvertedFile WithResult(ConvertedFile file, CacheResultKind kind,
                                       nexum::core::Result<std::vector<std::byte>> written,
                                       std::string_view what) {
    if (!written) {
        return Ended(std::move(file), CacheOutcome::Failed,
                     "could not write the " + std::string(what) +
                         " of the engine: " + written.error().message);
    }
    file.outcome = CacheOutcome::Converted;
    file.resultKind = kind;
    file.result = std::move(*written);
    return file;
}

[[nodiscard]] ConvertedFile ConvertModelFile(std::span<const std::byte> bytes, const Sha256Digest& source) {
    ConvertedFile file;
    auto opened = formats::OpenModelFile(bytes);
    if (!opened) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(opened.error().message));
    }
    file.messages = std::move(opened->warnings);
    if (opened->kind == formats::ModelFileKind::OtherContent) {
        file.outcome = CacheOutcome::OtherContent;
        return file;
    }
    auto model = formats::ReadModelBody(opened->body);
    if (!model) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(model.error().message));
    }

    ConvertedModel converted = ConvertModel(*model, source);
    Append(file.messages, std::move(model->warnings));
    Append(file.messages, std::move(converted.warnings));
    const std::vector<std::size_t> perMesh = output::CountApproximateNormals(converted.model);
    const std::size_t corners = std::accumulate(perMesh.begin(), perMesh.end(), std::size_t{0});
    if (auto warning = output::ApproximateNormalWarning(corners)) {
        file.messages.push_back(std::move(*warning));
    }
    file = WithResult(std::move(file), CacheResultKind::Model, nexum::assets::WriteModel(converted.model),
                      "model");
    if (file.outcome == CacheOutcome::Converted) {
        file.counts = CountModel(opened->version, *model, converted.model, corners);
    }
    return file;
}

[[nodiscard]] ConvertedFile ConvertTextureFile(formats::TextureResult<formats::SourceTexture> opened,
                                               const Sha256Digest& source) {
    ConvertedFile file;
    if (!opened) {
        const CacheOutcome outcome =
            opened.error().originalRefusesToo ? CacheOutcome::Refused : CacheOutcome::Failed;
        return Ended(std::move(file), outcome, std::move(opened.error().message));
    }
    const nexum::assets::Texture texture = ConvertTexture(std::move(*opened), source);
    return WithResult(std::move(file), CacheResultKind::Texture, nexum::assets::WriteTexture(texture),
                      "texture");
}

// Every refusal of the reading is a failure.
[[nodiscard]] ConvertedFile ConvertHeightFile(std::span<const std::byte> bytes, formats::HeightMode mode,
                                              const Sha256Digest& source) {
    ConvertedFile file;
    auto read = formats::ReadHeightFile(bytes, mode);
    if (!read) {
        return Ended(std::move(file), CacheOutcome::Failed, std::move(read.error().message));
    }
    file.messages = std::move(read->warnings);
    const nexum::assets::HeightField grid = ConvertHeights(std::move(*read), source);
    file = WithResult(std::move(file), CacheResultKind::HeightField, nexum::assets::WriteHeightField(grid),
                      "height grid");
    if (file.outcome == CacheOutcome::Converted) {
        file.counts.push_back(nexum::assets::CacheCount{.name = std::string(kCountHeightBits),
                                                        .value = formats::HeightBitsOf(mode)});
    }
    return file;
}

[[nodiscard]] const AudioExtension& AudioExtensionEntryOf(SourceKind kind) noexcept {
    const auto found = std::ranges::find(kAudioExtensions, kind, &AudioExtension::kind);
    NEXUM_ASSERT(found != kAudioExtensions.end());
    return *found;
}

// The kind of the audio files whose extension says a content of `kind`, and nothing for a kind that is not
// known.
[[nodiscard]] std::optional<SourceKind> ExtensionKindOf(AudioKind kind) noexcept {
    switch (kind) {
    case AudioKind::WavPcm:
    case AudioKind::WavAdpcm:
    case AudioKind::OtherWav:
        return SourceKind::WavAudio;
    case AudioKind::Mp3:
        return SourceKind::Mp3Audio;
    case AudioKind::OggVorbis:
    case AudioKind::OtherOgg:
        return SourceKind::OggAudio;
    case AudioKind::Unknown:
        break;
    }
    return std::nullopt;
}

// The counts of an identified audio file: its kind, and each number of its header that it has, in the order
// of the bytes of their names.
[[nodiscard]] std::vector<CacheCount> AudioCounts(const formats::AudioIdentity& identity) {
    std::optional<std::uint64_t> channels;
    std::optional<std::uint64_t> sampleRate;
    std::optional<std::uint64_t> bitsPerSample;
    std::optional<std::uint64_t> wavFormat;
    std::optional<std::uint64_t> mpegLayer;
    std::optional<std::uint64_t> mpegVersion;
    if (identity.wav) {
        channels = identity.wav->channels;
        sampleRate = identity.wav->sampleRate;
        bitsPerSample = identity.wav->bitsPerSample;
        wavFormat = identity.wav->format;
    }
    if (identity.mp3) {
        channels = identity.mp3->channels;
        sampleRate = identity.mp3->sampleRate;
        mpegLayer = identity.mp3->layer;
        mpegVersion = identity.mp3->version;
    }
    if (identity.vorbis) {
        channels = identity.vorbis->channels;
        sampleRate = identity.vorbis->sampleRate;
    }
    const std::array<std::pair<std::string_view, std::optional<std::uint64_t>>, 7> numbers{{
        {kCountAudioKind, AudioKindCode(identity.kind)},
        {kCountAudioBitsPerSample, bitsPerSample},
        {kCountAudioChannels, channels},
        {kCountAudioWavFormat, wavFormat},
        {kCountAudioMpegLayer, mpegLayer},
        {kCountAudioSampleRate, sampleRate},
        {kCountAudioMpegVersion, mpegVersion},
    }};
    std::vector<CacheCount> counts;
    for (const auto& [name, value] : numbers) {
        if (value) {
            counts.push_back(CacheCount{.name = std::string(name), .value = *value});
        }
    }
    return counts;
}

// An audio file of `kind` after the identification of its bytes: always checked.
[[nodiscard]] ConvertedFile IdentifiedAudioFile(SourceKind kind, std::span<const std::byte> bytes) {
    formats::AudioIdentity identity = formats::IdentifyAudio(bytes);
    ConvertedFile file;
    file.outcome = CacheOutcome::Checked;
    if (const std::optional<SourceKind> content = ExtensionKindOf(identity.kind);
        content && *content != kind) {
        const AudioExtension& found = AudioExtensionEntryOf(*content);
        const AudioExtension& expected = AudioExtensionEntryOf(kind);
        file.messages.push_back("the content is " + std::string(found.content) + ", and not " +
                                std::string(expected.content) + ", as its extension ." +
                                std::string(expected.extension) + " says");
    }
    Append(file.messages, std::move(identity.warnings));
    file.counts = AudioCounts(identity);
    return file;
}

} // namespace

SourceKind HeightKindOf(formats::HeightMode mode) noexcept {
    switch (mode) {
    case formats::HeightMode::EightBitsTimesThree:
        return SourceKind::EightBitHeightsTimesThree;
    case formats::HeightMode::TwentyFourBits:
        return SourceKind::TwentyFourBitHeights;
    case formats::HeightMode::EightBits:
        break;
    }
    return SourceKind::EightBitHeights;
}

std::optional<formats::HeightMode> HeightModeOf(SourceKind kind) noexcept {
    switch (kind) {
    case SourceKind::EightBitHeights:
        return formats::HeightMode::EightBits;
    case SourceKind::EightBitHeightsTimesThree:
        return formats::HeightMode::EightBitsTimesThree;
    case SourceKind::TwentyFourBitHeights:
        return formats::HeightMode::TwentyFourBits;
    case SourceKind::Model:
    case SourceKind::JpegTexture:
    case SourceKind::TgaTexture:
    case SourceKind::Attributes:
    case SourceKind::Ground:
    case SourceKind::Table:
    case SourceKind::ScriptWithoutProfile:
    case SourceKind::WavAudio:
    case SourceKind::Mp3Audio:
    case SourceKind::OggAudio:
        break;
    }
    return std::nullopt;
}

std::optional<SourceKind> AudioKindOfExtension(std::string_view extension) noexcept {
    const auto found = std::ranges::find(kAudioExtensions, extension, &AudioExtension::extension);
    if (found == kAudioExtensions.end()) {
        return std::nullopt;
    }
    return found->kind;
}

std::optional<std::string_view> AudioExtensionOf(SourceKind kind) noexcept {
    const auto found = std::ranges::find(kAudioExtensions, kind, &AudioExtension::kind);
    if (found == kAudioExtensions.end()) {
        return std::nullopt;
    }
    return found->extension;
}

std::uint64_t AudioKindCode(AudioKind kind) noexcept {
    const auto found = std::ranges::find(kAudioKindCodes, kind);
    NEXUM_ASSERT(found != kAudioKindCodes.end());
    return static_cast<std::uint64_t>(found - kAudioKindCodes.begin()) + 1;
}

std::optional<AudioKind> AudioKindOfCode(std::uint64_t code) noexcept {
    if (code == 0 || code > kAudioKindCodes.size()) {
        return std::nullopt;
    }
    return kAudioKindCodes.at(code - 1);
}

ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file, const Sha256Digest& source) {
    NEXUM_ASSERT(kind != SourceKind::Table && kind != SourceKind::Attributes && kind != SourceKind::Ground);
    if (const std::optional<formats::HeightMode> mode = HeightModeOf(kind)) {
        return ConvertHeightFile(file, *mode, source);
    }
    if (kind == SourceKind::Model) {
        return ConvertModelFile(file, source);
    }
    if (AudioExtensionOf(kind)) {
        return IdentifiedAudioFile(kind, file);
    }
    if (kind == SourceKind::JpegTexture) {
        return ConvertTextureFile(formats::OpenJpegTexture(file), source);
    }
    if (kind == SourceKind::ScriptWithoutProfile) {
        ConvertedFile other;
        other.outcome = CacheOutcome::OtherContent;
        return other;
    }
    NEXUM_ASSERT(kind == SourceKind::TgaTexture);
    return ConvertTextureFile(formats::OpenTgaTexture(file), source);
}

ConvertedFile ConvertAttributeFile(std::span<const std::byte> file,
                                   const formats::AttributeFileNumbers& numbers, const Sha256Digest& source) {
    ConvertedFile converted;
    auto read = formats::ReadAttributeFile(file, numbers);
    if (!read) {
        return Ended(std::move(converted), CacheOutcome::Failed, std::move(read.error().message));
    }
    converted.messages = std::move(read->warnings);
    const std::uint8_t bytesPerCell = read->bytesPerCell;
    nexum::assets::CellField grid = ConvertAttributes(std::move(*read), source);
    converted = WithResult(std::move(converted), CacheResultKind::CellField,
                           nexum::assets::WriteCellField(grid), "cell grid");
    if (converted.outcome == CacheOutcome::Converted) {
        converted.counts = CountAttributes(std::move(grid), bytesPerCell);
    }
    return converted;
}

ConvertedFile ConvertGroundFile(std::span<const std::byte> file, std::uint32_t folderNumber,
                                const Sha256Digest& source) {
    ConvertedFile converted;
    auto read = formats::ReadGroundFile(file, folderNumber);
    if (!read) {
        return Ended(std::move(converted), CacheOutcome::Failed, std::move(read.error().message));
    }
    converted.messages = std::move(read->warnings);
    const nexum::assets::TileField grid = ConvertGround(std::move(*read), source);
    converted = WithResult(std::move(converted), CacheResultKind::TileField,
                           nexum::assets::WriteTileField(grid), "tile grid");
    if (converted.outcome == CacheOutcome::Converted) {
        converted.counts = CountGround(grid);
    }
    return converted;
}

ConvertedFile CheckedTableFile(const formats::TableCheck& check) {
    ConvertedFile checked;
    checked.outcome = CacheOutcome::Checked;
    checked.messages = check.warnings;
    if (check.storedChecksum) {
        checked.counts.push_back(nexum::assets::CacheCount{.name = std::string(kCountTableChecksum),
                                                           .value = *check.storedChecksum});
    }
    if (check.records) {
        checked.counts.push_back(
            nexum::assets::CacheCount{.name = std::string(kCountTableRecords), .value = *check.records});
    }
    return checked;
}

} // namespace muimport::convert
