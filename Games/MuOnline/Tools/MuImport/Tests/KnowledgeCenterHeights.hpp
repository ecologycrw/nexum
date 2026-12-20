#pragma once

// The two synthetic height files of the knowledge center (docs/specs/formatos/heightmap-ozb.md, "Visão
// geral", "Estrutura" and "Vetores"), which the tests of the reading, of the conversion and of the commands
// share. They are written here, by the rules of the knowledge center, with the offsets written out and not
// taken from the reader.

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace muimport::tests {

// The sizes of the two kinds of file, the first byte of their heights and their cells ("Visão geral" and
// "Estrutura").
inline constexpr std::size_t kEightBitSize = 66'620;
inline constexpr std::size_t kEightBitStart = 1'084;
inline constexpr std::size_t kTwentyFourBitSize = 196'666;
inline constexpr std::size_t kTwentyFourBitStart = 58;
inline constexpr std::size_t kSide = 256;
inline constexpr std::size_t kCells = kSide * kSide;

// The first 4 bytes of the two files of the knowledge center ("Vetores").
inline constexpr std::array<std::uint8_t, 4> kVectorPrefix{0x42, 0x4D, 0x38, 0x04};

// The value of the cell (x, y) of the file of 8 bits of the knowledge center: (x + 3 × y) mod 256.
[[nodiscard]] inline std::uint8_t EightBitVectorValue(std::size_t cell) {
    const std::size_t x = cell % kSide;
    const std::size_t y = cell / kSide;
    return static_cast<std::uint8_t>((x + (3 * y)) % 256);
}

// The value of the cell k of the file of 24 bits of the knowledge center: k mod 2,048.
[[nodiscard]] inline std::uint32_t TwentyFourBitVectorValue(std::size_t cell) {
    return static_cast<std::uint32_t>(cell % 2'048);
}

// A file of `size` bytes, all 0 but the prefix of the files of the knowledge center.
[[nodiscard]] inline std::vector<std::byte> PrefixedFile(std::size_t size) {
    std::vector<std::byte> file(size);
    for (std::size_t at = 0; at < kVectorPrefix.size(); ++at) {
        file[at] = std::byte{kVectorPrefix[at]};
    }
    return file;
}

// The file of 8 bits of the knowledge center ("Vetores"): 66,620 bytes, and from byte 1,084 one byte for each
// cell. Every byte not given is 0. Its SHA-256 is 3a018726…aa6883.
[[nodiscard]] inline std::vector<std::byte> EightBitVectorFile() {
    std::vector<std::byte> file = PrefixedFile(kEightBitSize);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        file[kEightBitStart + cell] = std::byte{EightBitVectorValue(cell)};
    }
    return file;
}

// The file of 24 bits of the knowledge center ("Vetores"): 196,666 bytes, and from byte 58 three bytes for
// each cell, the highest first. Every byte not given is 0. Its SHA-256 is 0af2dbce…cb741c0.
[[nodiscard]] inline std::vector<std::byte> TwentyFourBitVectorFile() {
    std::vector<std::byte> file = PrefixedFile(kTwentyFourBitSize);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        const std::uint32_t value = TwentyFourBitVectorValue(cell);
        const std::size_t at = kTwentyFourBitStart + (3 * cell);
        file[at] = std::byte{static_cast<std::uint8_t>(value >> 16U)};
        file[at + 1] = std::byte{static_cast<std::uint8_t>((value >> 8U) & 0xFFU)};
        file[at + 2] = std::byte{static_cast<std::uint8_t>(value & 0xFFU)};
    }
    return file;
}

} // namespace muimport::tests
