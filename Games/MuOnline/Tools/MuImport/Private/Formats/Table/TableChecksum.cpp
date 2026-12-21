#include "MuImport/Formats/Table/TableChecksum.hpp"

#include <cstddef>
#include <cstdint>
#include <span>

namespace muimport::formats {

namespace {

// The start of the checksum is the key times this, and the bytes of a word (docs/specs/formatos/
// tabelas-de-dados.md, "Criptografia e ofuscação", "Checksum", of the knowledge center).
constexpr std::uint32_t kStartFactor = 512;
constexpr std::size_t kWordSize = 4;

[[nodiscard]] std::uint32_t WordAt(std::span<const std::byte> bytes, std::size_t start) noexcept {
    std::uint32_t word = 0;
    for (std::size_t index = kWordSize; index > 0; --index) {
        word = (word << 8U) | std::to_integer<std::uint32_t>(bytes[start + index - 1]);
    }
    return word;
}

} // namespace

std::uint32_t TableChecksum(std::span<const std::byte> bytes, std::uint32_t key) noexcept {
    std::uint32_t checksum = key * kStartFactor;
    const std::size_t wordCount = bytes.size() / kWordSize;
    for (std::size_t index = 0; index < wordCount; ++index) {
        // Only the lowest bits of the index count below (its parity, and the index modulo 4 and 8), so
        // keeping only its 32 lowest bits changes nothing.
        const auto wordIndex = static_cast<std::uint32_t>(index);
        const std::uint32_t word = WordAt(bytes, index * kWordSize);
        if ((wordIndex + key) % 2U == 0U) {
            checksum ^= word;
        } else {
            checksum += word;
        }
        if (wordIndex % 4U == 0U) {
            checksum ^= (key + checksum) >> (wordIndex % 8U + 1U);
        }
    }
    return checksum;
}

} // namespace muimport::formats
