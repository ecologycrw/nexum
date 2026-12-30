#pragma once

// The synthetic ground file of the map 1 of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md, sections 1 and 11.1). It is written here, by the rules of the
// knowledge center, with the offsets written out and not taken from the reader. The encryption is the one of
// Formats/Crypto, which has the vectors of the knowledge center in its own tests, and the SHA-256 of the
// whole file, before and after it, is checked in GroundFileTest.cpp.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "MuImport/Formats/Crypto/MapCipher.hpp"

namespace muimport::tests {

inline constexpr std::size_t kGroundSide = 256;
inline constexpr std::size_t kGroundCells = kGroundSide * kGroundSide;
inline constexpr std::size_t kGroundSize = 196'610;
// The first byte of each layer: the texture below, the texture above and how much the one above covers.
inline constexpr std::size_t kLowerLayerStart = 2;
inline constexpr std::size_t kUpperLayerStart = 65'538;
inline constexpr std::size_t kBlendLayerStart = 131'074;

// The three values of the cell y × 256 + x of the file of the knowledge center.
[[nodiscard]] inline std::uint8_t VectorLower(std::size_t cell) {
    const std::size_t x = cell % kGroundSide;
    const std::size_t y = cell / kGroundSide;
    return static_cast<std::uint8_t>(((x / 8) + (y / 16)) % 14);
}

[[nodiscard]] inline std::uint8_t VectorUpper(std::size_t cell) {
    const std::size_t x = cell % kGroundSide;
    const std::size_t y = cell / kGroundSide;
    return static_cast<std::uint8_t>((x + y) % 4 == 0 ? 255 : (x + (2 * y)) % 14);
}

[[nodiscard]] inline std::uint8_t VectorBlend(std::size_t cell) {
    const std::size_t x = cell % kGroundSide;
    const std::size_t y = cell / kGroundSide;
    return static_cast<std::uint8_t>((x * y) % 256);
}

// The file before the encryption: the version 0, the map number 1 and the three layers.
[[nodiscard]] inline std::vector<std::byte> PlainVectorGround() {
    std::vector<std::byte> plain(kGroundSize);
    plain[1] = std::byte{1};
    for (std::size_t cell = 0; cell < kGroundCells; ++cell) {
        plain[kLowerLayerStart + cell] = std::byte{VectorLower(cell)};
        plain[kUpperLayerStart + cell] = std::byte{VectorUpper(cell)};
        plain[kBlendLayerStart + cell] = std::byte{VectorBlend(cell)};
    }
    return plain;
}

// The bytes of a ground file as the installation has them: the map cipher alone.
[[nodiscard]] inline std::vector<std::byte> EncryptedGround(std::vector<std::byte> plain) {
    formats::EncryptMapCipher(plain);
    return plain;
}

} // namespace muimport::tests
