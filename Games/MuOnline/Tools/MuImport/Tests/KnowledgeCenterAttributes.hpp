#pragma once

// The synthetic attribute file of the map 1 of the knowledge center
// (docs/specs/formatos/atributos-de-terreno-att.md, "Estrutura", "Criptografia e ofuscação" and section 4.3),
// with 1 and with 2 bytes for each cell. It is written here, by the rules of the knowledge center, with the
// offsets written out and not taken from the reader. The two steps of the encryption are the ones of
// Formats/Crypto, which have the vectors of the knowledge center in their own tests, and the SHA-256 of each
// whole file is checked in AttributeFileTest.cpp.

#include <cstddef>
#include <cstdint>
#include <vector>

#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"

namespace muimport::tests {

inline constexpr std::size_t kAttributeSide = 256;
inline constexpr std::size_t kAttributeCells = kAttributeSide * kAttributeSide;
// The first byte of the cells, after the header.
inline constexpr std::size_t kAttributesStart = 4;

// The attribute of the cell y × 256 + x of the file of the knowledge center: 4 at the border, 1 from
// (130, 118) to (140, 128), 5 at (135, 123), the control cell of the map 1, and 0 in the others.
[[nodiscard]] inline std::uint8_t VectorAttribute(std::size_t cell) {
    const std::size_t x = cell % kAttributeSide;
    const std::size_t y = cell / kAttributeSide;
    if (x == 135 && y == 123) {
        return 5;
    }
    if (x == 0 || x == 255 || y == 0 || y == 255) {
        return 4;
    }
    return x >= 130 && x <= 140 && y >= 118 && y <= 128 ? 1 : 0;
}

// The same file before the encryption, with `bytesPerCell` bytes for each cell, 1 or 2: the header 00 01 FF
// FF and the cells. The high byte of a cell of 2 is 0.
[[nodiscard]] inline std::vector<std::byte> PlainVectorAttributes(std::size_t bytesPerCell) {
    std::vector<std::byte> plain(kAttributesStart + (bytesPerCell * kAttributeCells));
    plain[1] = std::byte{1};
    plain[2] = std::byte{0xFF};
    plain[3] = std::byte{0xFF};
    for (std::size_t cell = 0; cell < kAttributeCells; ++cell) {
        plain[kAttributesStart + (bytesPerCell * cell)] = std::byte{VectorAttribute(cell)};
    }
    return plain;
}

// The bytes of an attribute file as the installation has them: first the BUX, and then the map cipher.
[[nodiscard]] inline std::vector<std::byte> EncryptedAttributes(std::vector<std::byte> plain) {
    formats::ApplyBuxContinuous(plain);
    formats::EncryptMapCipher(plain);
    return plain;
}

} // namespace muimport::tests
