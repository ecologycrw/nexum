#pragma once

// The opening of a model file of the original game (.bmd), as the knowledge center describes it
// (docs/specs/formatos/modelos-bmd.md, "Começo do arquivo" and "Leitura passo a passo"): it checks the mark
// and the version and gives the body in clear text, without reading it. The body is read by the reading of
// the model.
//
// The start of the file, in little-endian: the mark "BMD" (3 bytes) and the version (1 byte). In version 0x0A
// the body follows, without a cipher, to the end of the file. In version 0x0C come the size of the encrypted
// data (a signed 32-bit integer) and the data, which the map cipher turns into the body (MapCipher.hpp).

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// The versions of the model files. The Nexum reads the first two and refuses the third (ADR 0045): it exists
// in the original game, but no model measured by the knowledge center uses it, and most of its ciphers are
// not described.
inline constexpr std::uint8_t kPlainModelVersion = 0x0A;
inline constexpr std::uint8_t kMapCipherModelVersion = 0x0C;
inline constexpr std::uint8_t kTwoStageModelVersion = 0x0E;

// The header of the body has 38 bytes, so the encrypted data of a version 0x0C has at least as many.
inline constexpr std::size_t kModelBodyHeaderSize = 38;

// What a file with the extension of the models holds.
enum class ModelFileKind : std::uint8_t {
    // It starts with "BMD": a model, whose body follows.
    Model,
    // It does not start with "BMD". The original game also keeps tables under that extension: it is another
    // content, not a failure.
    OtherContent,
};

struct ModelFile {
    ModelFileKind kind = ModelFileKind::OtherContent;
    // The version of a model (kPlainModelVersion or kMapCipherModelVersion), and 0 for another content.
    std::uint8_t version = 0;
    // The body of a model in clear text, from its first byte: the header of 38 bytes, the meshes, the actions
    // and the bones. Empty for another content.
    std::vector<std::byte> body;
    // What the opening noticed but did not refuse, in the order it came.
    std::vector<std::string> warnings;
};

// Opens the bytes of a whole file. Refuses, with the reason: a model cut before its version or before the
// size of its encrypted data; the version 0x0E, with a message of its own (ADR 0045); any other version that
// is not 0x0A or 0x0C; and, in version 0x0C, a size of the encrypted data smaller than the header of the body
// or larger than the bytes after it. Nothing is reserved for the body before its size is checked against the
// file.
//
// The bytes of a version 0x0C after its encrypted data are not part of the body, as the knowledge center
// describes: they stay out of it, with a warning, a rule of the Nexum's own (no model measured has them).
[[nodiscard]] nexum::core::Result<ModelFile> OpenModelFile(std::span<const std::byte> file);

} // namespace muimport::formats
