#pragma once

// The conversion of one whole file of the installation, as the commands of the importer run it (the plan of
// slice 3, item 10): a function that takes only the bytes of the file and gives what the cache keeps of it.
// The commands read and convert one file at a time, so the memory they use does not grow with the size of
// the installation. The outcomes are the ones of the index of the cache (Nexum/Assets/CacheIndex.hpp):
// - a model (.bmd) is converted, or is another content when it does not start with "BMD", or fails;
// - a texture (.OZJ or .OZT) is converted, or is refused as the original game refuses it too, or fails (CA-12
//   of slice 3, TextureFile.hpp). Every other refusal is a failure, a model of version 0x0E included.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The files of the original game that the importer opens, each with its reading.
enum class SourceKind : std::uint8_t {
    // A model (.bmd), which may also hold another content.
    Model,
    // A texture without transparency (.OZJ): a JPEG after its prefix.
    JpegTexture,
    // A texture with transparency (.OZT): a TGA after its prefix.
    TgaTexture,
};

struct ConvertedFile {
    nexum::assets::CacheOutcome outcome = nexum::assets::CacheOutcome::Failed;
    // The kind of the result, and its bytes in the format of the engine: a model or a texture. Only a
    // converted file has one.
    nexum::assets::CacheResultKind resultKind = nexum::assets::CacheResultKind::None;
    std::vector<std::byte> result;
    // The warnings, in the order they came, and then the reason of a refusal or of a failure. For a model:
    // the ones of the opening, of the reading of the body and of the conversion, and the warning of the
    // approximate normals, with the corners of every mesh. When the body is refused, only the warnings of
    // the opening come before the reason: the reading of the body gives its warnings only with the model.
    std::vector<std::string> messages;
    // The counts of a converted model for the report (ModelCounts.hpp), as the index keeps them. None for
    // anything else.
    std::vector<nexum::assets::CacheCount> counts;
};

// Converts the bytes of a whole file of the kind given. `source` is their SHA-256, which the result keeps.
[[nodiscard]] ConvertedFile ConvertFile(SourceKind kind, std::span<const std::byte> file,
                                        const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
