#pragma once

// What the readings of the original files share: a byte of a file as a number, and how the reasons and the
// warnings write a count of bytes and a number or some bytes in hexadecimal digits.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace muimport::formats {

// The byte at `at`, which the caller has checked to be in the bytes.
[[nodiscard]] inline std::uint8_t ByteAt(std::span<const std::byte> bytes, std::size_t at) noexcept {
    return std::to_integer<std::uint8_t>(bytes[at]);
}

// "1 byte" or "N bytes".
[[nodiscard]] inline std::string BytesText(std::uint64_t count) {
    return std::to_string(count) + (count == 1 ? " byte" : " bytes");
}

// "0x" and the `digits` lowest hexadecimal digits of `value`, in capital letters: "0x0A".
[[nodiscard]] inline std::string HexText(std::uint32_t value, std::size_t digits) {
    constexpr std::string_view kHexDigits = "0123456789ABCDEF";
    std::string text(digits, '0');
    for (std::size_t index = digits; index > 0; --index) {
        text[index - 1] = kHexDigits[value % 16U];
        value /= 16U;
    }
    return "0x" + text;
}

// Each byte as two hexadecimal digits, in capital letters, with a space between two bytes: "43 57 53 00".
[[nodiscard]] inline std::string BytesHexText(std::span<const std::byte> bytes) {
    std::string text;
    for (const std::byte byte : bytes) {
        if (!text.empty()) {
            text += ' ';
        }
        text += HexText(std::to_integer<std::uint32_t>(byte), 2).substr(2);
    }
    return text;
}

} // namespace muimport::formats
