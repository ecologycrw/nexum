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
// - a data table with a profile is only checked, and never fails: a difference from its profile is a warning
//   (the plan of slice 7, "As tabelas no muimport", and decision 3); a .cws without a profile is another
//   content.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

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
// ConvertFile.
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
    // A data table with a profile, a .bmd or the path of the camera at the login, World74/CWScript74.cws.
    Table,
    // A .cws at another path, such as World78/CWScript78.cws, which the game does not read: another content,
    // without a profile.
    ScriptWithoutProfile,
};

// The kind of the heights of a map read in `mode`.
[[nodiscard]] SourceKind HeightKindOf(formats::HeightMode mode) noexcept;

// The mode in which a kind of heights is read, and nothing for a kind that is not the heights of a map.
[[nodiscard]] std::optional<formats::HeightMode> HeightModeOf(SourceKind kind) noexcept;

struct ConvertedFile {
    nexum::assets::CacheOutcome outcome = nexum::assets::CacheOutcome::Failed;
    // The kind of the result, and its bytes in the format of the engine: a model, a texture or a height grid.
    // Only a converted file has one.
    nexum::assets::CacheResultKind resultKind = nexum::assets::CacheResultKind::None;
    std::vector<std::byte> result;
    // The warnings, in the order they came, and then the reason of a refusal or of a failure. For a model:
    // the ones of the opening, of the reading of the body and of the conversion, and the warning of the
    // approximate normals, with the corners of every mesh. When the body is refused, only the warnings of
    // the opening come before the reason: the reading of the body gives its warnings only with the model.
    // For the heights of a map: the warnings of the reading, and a refused reading gives none. For a table:
    // each difference from its profile.
    std::vector<std::string> messages;
    // The counts of a converted file, as the index keeps them: the ones of a model for the report
    // (ModelCounts.hpp), and the bits of converted heights (HeightConversion.hpp, kCountHeightBits); and the
    // ones of a checked table (kCountTableChecksum and kCountTableRecords). None for anything else.
    std::vector<nexum::assets::CacheCount> counts;
};

// The counts that the entry of a checked table keeps in the index (the plan of slice 7, "A entrada no
// índice"): the checksum stored in the file, where the check gives it, and the records or the texts of the
// file, where its profile tells them (formats::TableCheck). In the order of the bytes of their names, as the
// index keeps the counts of an entry.
inline constexpr std::string_view kCountTableChecksum = "checksum";
inline constexpr std::string_view kCountTableRecords = "records";
static_assert(kCountTableChecksum < kCountTableRecords);

// Converts the bytes of a whole file of the kind given. `source` is their SHA-256, which the result keeps.
// `kind` is not SourceKind::Table, whose entry CheckedTableFile gives.
[[nodiscard]] ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file,
                                        const nexum::core::Sha256Digest& source);

// A whole data table after the check of its bytes against the profile that its path gave (formats::
// CheckTable), without converting them: the file is checked, without a result, with the warnings of the
// check as its messages and the counts kCountTableChecksum (the stored checksum) and kCountTableRecords, each
// when the check gives it.
[[nodiscard]] ConvertedFile CheckedTableFile(const formats::TableCheck& check);

} // namespace muimport::convert
