#include "MuImport/Formats/Crypto/Bux.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "Nexum/Core/Assert.hpp"

namespace muimport::formats {

namespace {

// The key of the BUX, taken with the index of the byte modulo 3 (docs/specs/formatos/tabelas-de-dados.md,
// "Criptografia e ofuscação", "BUX", of the knowledge center).
constexpr std::array<std::uint8_t, 3> kBuxKey{0xFC, 0xCF, 0xAB};

} // namespace

void ApplyBuxContinuous(std::span<std::byte> bytes) noexcept {
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        bytes[index] ^= std::byte{kBuxKey[index % kBuxKey.size()]};
    }
}

void ApplyBuxPerRecord(std::span<std::byte> bytes, std::size_t recordSize) noexcept {
    NEXUM_ASSERT(recordSize > 0);
    for (std::size_t start = 0; start < bytes.size(); start += recordSize) {
        ApplyBuxContinuous(bytes.subspan(start, std::min(recordSize, bytes.size() - start)));
    }
}

} // namespace muimport::formats
