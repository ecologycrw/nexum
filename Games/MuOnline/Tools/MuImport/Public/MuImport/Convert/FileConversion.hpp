#pragma once

// The conversion of one whole file of the installation, as the commands of the importer run it (the plan of
// slice 3, item 10): a function that takes only the bytes of the file and gives what the cache keeps of it.
// The commands read and convert one file at a time, so the memory they use does not grow with the size of
// the installation. The outcomes are the ones of the index of the cache (Nexum/Assets/CacheIndex.hpp):
// - a model (.bmd) is converted, or is another content when it does not start with "BMD", or fails;
// - a texture (.OZJ or .OZT) is converted, or is refused as the original game refuses it too, or fails (CA-12
//   of slice 3, TextureFile.hpp). Every other refusal is a failure, a model of version 0x0E included;
// - the heights of a map (World{N}/TerrainHeight.OZB) are converted to a height grid, or fail: the report of
//   the heights has only these two outcomes (the plan of slice 7, "O relatório").

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/Formats/Height/HeightFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The files of the original game that the importer opens, each with its reading. The bytes alone do not say
// how the heights of a map are read: its folder does (HeightFile.hpp). So the heights have one kind for each
// mode, and whoever finds the file by its path gives the kind of its folder (HeightKindOf).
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
    // For the heights of a map: the warnings of the reading, and a refused reading gives none.
    std::vector<std::string> messages;
    // The counts of a converted file, as the index keeps them: the ones of a model for the report
    // (ModelCounts.hpp), and the bits of converted heights (HeightConversion.hpp, kCountHeightBits). None for
    // anything else.
    std::vector<nexum::assets::CacheCount> counts;
};

// Converts the bytes of a whole file of the kind given. `source` is their SHA-256, which the result keeps.
[[nodiscard]] ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file,
                                        const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
