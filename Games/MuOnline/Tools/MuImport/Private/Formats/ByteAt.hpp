#pragma once

// What the readings of the original files share: a byte of a file as a number.

#include <cstddef>
#include <cstdint>
#include <span>

namespace muimport::formats {

// The byte at `at`, which the caller has checked to be in the bytes.
[[nodiscard]] inline std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<std::uint8_t>(bytes[at]);
}

} // namespace muimport::formats
