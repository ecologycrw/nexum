#pragma once

// The conversion of one whole file of the installation, as the commands of the importer run it (the plan of
// slice 3, item 10): a function that takes only the bytes of the file and gives what the cache keeps of it.
// The commands read and convert one file at a time, so the memory they use does not grow with the size of
// the installation. The outcomes are the ones of the index of the cache (Nexum/Assets/CacheIndex.hpp):
// - a model (.bmd) is converted, or is another content when it does not start with "BMD", or fails;
// - a texture (.OZJ or .OZT) is converted, or is refused as the original game refuses it too, or fails (CA-12
//   of slice 3, TextureFile.hpp). Every other refusal is a failure, a model of version 0x0E included;
// - the heights of a map (World{N}/TerrainHeight.OZB) are converted to a height grid, or fail: the report of
//   the heights has only these two outcomes (the plan of slice 7, "O relatório");
// - the attributes of a map (World{N}/EncTerrain{M}.att) are converted to a cell grid, or fail (the plan of
//   slice 8, "Os atributos no muimport");
// - the ground of a map (World{N}/EncTerrain{N}.map) is converted to a tile grid, or fails (the plan of slice
//   10, "O chão no cache");
// - a data table with a profile is only checked, and never fails: a difference from its profile is a warning
//   (the plan of slice 7, "As tabelas no muimport", and decision 3); a .cws without a profile is another
//   content;
// - an audio file (.wav, .mp3 or .ogg) is only identified by its content, and never fails: a kind that is not
//   known, a header that is cut and a content that is not the one of its extension are warnings (the plan of
//   slice 7, "Os áudios no muimport"). Nothing of it is decoded, converted or copied.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Audio/AudioIdentity.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "MuImport/Formats/Table/TableCheck.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The files of the original game that the importer opens, each with its reading. The bytes alone do not say
// how the heights of a map are read: its folder does (HeightFile.hpp). So the heights have one kind for each
// mode, and whoever finds the file by its path gives the kind of its folder (HeightKindOf). Nor do they say
// the profile of a data table, which only its path gives (formats::TableIdentityOf): a table is checked by
// formats::CheckTable, with that profile, and its check gives its entry (CheckedTableFile), and not
// ConvertFile. Nor the two numbers of the path of the attributes of a map, which their reading compares with
// the header and with the files that the original game opens: ConvertAttributeFile takes them, and not
// ConvertFile. Nor the number of the path of the ground of a map, which its reading compares with the header:
// ConvertGroundFile takes it. The kind of an audio file comes from its content, and its extension gives only
// the kind that the content should have: so an audio file has one kind for each extension
// (AudioKindOfExtension).
enum class SourceKind : std::uint8_t {
    // A model (.bmd), which may also hold another content.
    Model,
    // A texture without transparency (.OZJ): a JPEG after its prefix.
    JpegTexture,
    // A texture with transparency (.OZT): a TGA after its prefix.
    TgaTexture,
    // The heights of a map in a folder of 8 bits, times 1.5 (formats::HeightMode::EightBits).
    EightBitHeights,
    // The heights of a map in the folder of 8 bits times 3.0 (formats::HeightMode::EightBitsTimesThree).
    EightBitHeightsTimesThree,
    // The heights of a map in a folder of 24 bits (formats::HeightMode::TwentyFourBits).
    TwentyFourBitHeights,
    // The attributes of the cells of a map, World{N}/EncTerrain{M}.att.
    Attributes,
    // The ground of a map, World{N}/EncTerrain{N}.map.
    Ground,
    // A data table with a profile, a .bmd or the path of the camera at the login, World74/CWScript74.cws.
    Table,
    // A .cws at another path, such as World78/CWScript78.cws, which the game does not read: another content,
    // without a profile.
    ScriptWithoutProfile,
    // An audio file whose extension is .wav, which should hold a WAV.
    WavAudio,
    // An audio file whose extension is .mp3, which should hold an MP3.
    Mp3Audio,
    // An audio file whose extension is .ogg, which should hold an Ogg.
    OggAudio,
};

// The kind of the heights of a map read in `mode`.
[[nodiscard]] SourceKind HeightKindOf(formats::HeightMode mode) noexcept;

// The mode in which a kind of heights is read, and nothing for a kind that is not the heights of a map.
[[nodiscard]] std::optional<formats::HeightMode> HeightModeOf(SourceKind kind) noexcept;

// The kind of an audio file whose extension is `extension`, in small letters and without the dot: wav, mp3 or
// ogg. Nothing for any other extension.
[[nodiscard]] std::optional<SourceKind> AudioKindOfExtension(std::string_view extension) noexcept;

// The extension of an audio file of `kind`, in small letters and without the dot, and nothing for a kind that
// is not an audio file.
[[nodiscard]] std::optional<std::string_view> AudioExtensionOf(SourceKind kind) noexcept;

struct ConvertedFile {
    nexum::assets::CacheOutcome outcome = nexum::assets::CacheOutcome::Failed;
    // The kind of the result, and its bytes in the format of the engine: a model, a texture, a height grid, a
    // cell grid or a tile grid. Only a converted file has one.
    nexum::assets::CacheResultKind resultKind = nexum::assets::CacheResultKind::None;
    std::vector<std::byte> result;
    // The warnings, in the order they came, and then the reason of a refusal or of a failure. For a model:
    // the ones of the opening, of the reading of the body and of the conversion, and the warning of the
    // approximate normals, with the corners of every mesh. When the body is refused, only the warnings of
    // the opening come before the reason: the reading of the body gives its warnings only with the model.
    // For the heights, the attributes and the ground of a map: the warnings of the reading, and a refused
    // reading gives none. For a table: each difference from its profile. For an audio file: the warning of a
    // content that is not the one of its extension, and then the ones of the identification
    // (formats::AudioIdentity).
    std::vector<std::string> messages;
    // The counts of a converted file, as the index keeps them: the ones of a model for the report
    // (ModelCounts.hpp), the bits of converted heights (HeightConversion.hpp, kCountHeightBits), the ones of
    // converted attributes (AttributeConversion.hpp, CountAttributes) and the ones of a converted ground
    // (GroundConversion.hpp, CountGround); the ones of a checked table (kCountTableChecksum and
    // kCountTableRecords); and the ones of an identified audio file (kCountAudioKind and the numbers of its
    // header). None for anything else.
    std::vector<nexum::assets::CacheCount> counts;
};

// The counts that the entry of a checked table keeps in the index (the plan of slice 7, "A entrada no
// índice"): the checksum stored in the file, where the check gives it, and the records or the texts of the
// file, where its profile tells them (formats::TableCheck). In the order of the bytes of their names, as the
// index keeps the counts of an entry.
inline constexpr std::string_view kCountTableChecksum = "checksum";
inline constexpr std::string_view kCountTableRecords = "records";
static_assert(kCountTableChecksum < kCountTableRecords);

// The counts that the entry of an identified audio file keeps in the index (the plan of slice 7, "A entrada
// no índice"): its kind, as the code of AudioKindCode, and the numbers of its header (formats::AudioIdentity)
// that it has: the channels and the samples per second; in a WAV, also its format and its bits per sample;
// in an MP3, also the version and the layer of the MPEG audio. In the order of the bytes of their names, as
// the index keeps the counts of an entry.
inline constexpr std::string_view kCountAudioKind = "audio kind";
inline constexpr std::string_view kCountAudioBitsPerSample = "bits per sample";
inline constexpr std::string_view kCountAudioChannels = "channels";
inline constexpr std::string_view kCountAudioWavFormat = "format of the WAV";
inline constexpr std::string_view kCountAudioMpegLayer = "layer of the MPEG audio";
inline constexpr std::string_view kCountAudioSampleRate = "samples per second";
inline constexpr std::string_view kCountAudioMpegVersion = "version of the MPEG audio";
static_assert(kCountAudioKind < kCountAudioBitsPerSample && kCountAudioBitsPerSample < kCountAudioChannels &&
              kCountAudioChannels < kCountAudioWavFormat && kCountAudioWavFormat < kCountAudioMpegLayer &&
              kCountAudioMpegLayer < kCountAudioSampleRate && kCountAudioSampleRate < kCountAudioMpegVersion);

// The value of the count kCountAudioKind for each kind of audio: 1 a WAV of PCM, 2 a WAV of ADPCM, 3 another
// WAV, 4 an MP3, 5 an Ogg Vorbis, 6 another Ogg and 7 a kind that is not known. The index keeps it from one
// import to the next, so a code that changes its kind changes the conversion version too
// (ConversionVersion.hpp).
[[nodiscard]] std::uint64_t AudioKindCode(formats::AudioKind kind) noexcept;

// The kind of a value of the count kCountAudioKind, and nothing for a number that is not the code of a kind.
[[nodiscard]] std::optional<formats::AudioKind> AudioKindOfCode(std::uint64_t code) noexcept;

// Converts the bytes of a whole file of the kind given. `source` is their SHA-256, which the result keeps.
// `kind` is not SourceKind::Table, whose entry CheckedTableFile gives, nor SourceKind::Attributes, which
// ConvertAttributeFile converts, nor SourceKind::Ground, which ConvertGroundFile converts. An audio file is
// only identified (formats::IdentifyAudio), without a result: it is checked, with the counts of its kind and
// of the numbers of its header. When its content is a WAV, an MP3 or an Ogg, but not the one of its
// extension, the first message says so; a kind that is not known has only the warning of the identification,
// which already says that the content is none of the three.
[[nodiscard]] ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file,
                                        const nexum::core::Sha256Digest& source);

// Converts the bytes of a whole attribute file, whose path has `numbers`, a file of the kind
// SourceKind::Attributes, to the cell grid of the engine (AttributeConversion.hpp), with the warnings of its
// reading (formats::ReadAttributeFile) as its messages and its three counts: the bytes per cell and the cells
// that the client and the server let be walked on (CountAttributes). Every refusal of the reading is a
// failure, with the reason. `source` is the SHA-256 of the bytes.
[[nodiscard]] ConvertedFile ConvertAttributeFile(std::span<const std::byte> file,
                                                 const formats::AttributeFileNumbers& numbers,
                                                 const nexum::core::Sha256Digest& source);

// Converts the bytes of a whole ground file of the folder World{folderNumber}, a file of the kind
// SourceKind::Ground, to the tile grid of the engine (GroundConversion.hpp), with the warnings of its reading
// (formats::ReadGroundFile) as its messages and its counts, the cells of each texture in the two layers and
// the ones where the two mix (CountGround). Every refusal of the reading is a failure, with the reason.
// `source` is the SHA-256 of the bytes.
[[nodiscard]] ConvertedFile ConvertGroundFile(std::span<const std::byte> file, std::uint32_t folderNumber,
                                              const nexum::core::Sha256Digest& source);

// A whole data table after the check of its bytes against the profile that its path gave (formats::
// CheckTable), without converting them: the file is checked, without a result, with the warnings of the
// check as its messages and the counts kCountTableChecksum (the stored checksum) and kCountTableRecords, each
// when the check gives it.
[[nodiscard]] ConvertedFile CheckedTableFile(const formats::TableCheck& check);

} // namespace muimport::convert
