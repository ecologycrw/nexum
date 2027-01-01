#pragma once

// What the readings of the original files share: a byte and an integer at a place of a file, as numbers.

#include <cstddef>
#include <cstdint>
#include <span>

#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/ByteReader.hpp"

namespace muimport::formats {

// The byte at `at`, which the caller has checked to be in the bytes.
[[nodiscard]] inline std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<std::uint8_t>(bytes[at]);
}

// The integer that starts at `at`, the lowest byte first, whose bytes the caller has checked to be there. A
// signed one is read as its two's complement.
template <typename Value>
[[nodiscard]] Value IntegerAt(std::span<const std::byte> bytes, std::size_t at) {
    nexum::core::ByteReader reader(bytes.subspan(at, sizeof(Value)));
    const auto value = reader.Read<Value>("an integer");
    NEXUM_ASSERT(value.has_value());
    return *value;
}

} // namespace muimport::formats
