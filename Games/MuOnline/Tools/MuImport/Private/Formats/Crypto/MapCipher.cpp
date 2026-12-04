#include "MuImport/Formats/Crypto/MapCipher.hpp"

#include <array>
#include <cstdint>

namespace muimport::formats {

namespace {

// The fixed key, taken with the index of the byte modulo 16, the first running key and the step that makes
// the next running key from an encrypted byte (docs/specs/formatos/atributos-de-terreno-att.md, section 4.1,
// of the knowledge center).
constexpr std::array<std::uint8_t, 16> kFixedKey{0xD1, 0x73, 0x52, 0xF6, 0xD2, 0x9A, 0xCB, 0x27,
                                                 0x3E, 0xAF, 0x59, 0x31, 0x37, 0xB3, 0xE7, 0xA2};
constexpr std::uint8_t kFirstRunningKey = 0x5E;
constexpr std::uint8_t kRunningKeyStep = 0x3D;

[[nodiscard]] std::uint8_t FixedKeyAt(std::size_t index) noexcept {
    return kFixedKey[index % kFixedKey.size()];
}

[[nodiscard]] std::uint8_t NextRunningKey(std::uint8_t encrypted) noexcept {
    return static_cast<std::uint8_t>(encrypted + kRunningKeyStep);
}

} // namespace

void DecryptMapCipher(std::span<std::byte> bytes) noexcept {
    std::uint8_t runningKey = kFirstRunningKey;
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        const auto encrypted = std::to_integer<std::uint8_t>(bytes[index]);
        bytes[index] = std::byte{static_cast<std::uint8_t>((encrypted ^ FixedKeyAt(index)) - runningKey)};
        runningKey = NextRunningKey(encrypted);
    }
}

void EncryptMapCipher(std::span<std::byte> bytes) noexcept {
    std::uint8_t runningKey = kFirstRunningKey;
    for (std::size_t index = 0; index < bytes.size(); ++index) {
        const auto plain = std::to_integer<std::uint8_t>(bytes[index]);
        const auto encrypted =
            static_cast<std::uint8_t>(static_cast<std::uint8_t>(plain + runningKey) ^ FixedKeyAt(index));
        bytes[index] = std::byte{encrypted};
        runningKey = NextRunningKey(encrypted);
    }
}

} // namespace muimport::formats
