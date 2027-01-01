#pragma once

// The map cipher of the original files: the attributes of the maps use it on their whole file, before the BUX
// (Bux.hpp), and the ground of the maps on its whole file and the models of version 0x0C on their whole body,
// both without a second step. It is described in the spec of the terrain attributes of the knowledge center
// (docs/specs/formatos/atributos-de-terreno-att.md, section 4.1), and the specs of the ground and of the
// models point there.
//
// Each byte is mixed with a fixed key of 16 bytes, taken in turn, and with a running key, which starts at
// 0x5E and becomes the last encrypted byte plus 0x3D. The size never changes.

#include <cstddef>
#include <span>

namespace muimport::formats {

// Decrypts the bytes in place. The running key always comes from the encrypted byte, read before it is
// replaced.
void DecryptMapCipher(std::span<std::byte> bytes) noexcept;

// Encrypts the bytes in place, so that DecryptMapCipher gives them back. The tests and the fuzzing seeds
// build the attributes, the ground and the models of version 0x0C with it.
void EncryptMapCipher(std::span<std::byte> bytes) noexcept;

} // namespace muimport::formats
