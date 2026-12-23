#pragma once

// What the messages of every area of muimport share, the reasons, the warnings, the report and the output of
// the commands: how they write a count with its name, a count of bytes, and a number or some bytes in
// hexadecimal digits. It is header-only and uses nothing of the areas, so each one of them can include it,
// and it is in the namespace that they all share, so each one calls it without a prefix.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>

namespace muimport {

// "1 vertex" or "2 vertices": the count and the name that goes with it.
[[nodiscard]] inline std::string Counted(std::uint64_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

// "1 byte" or "N bytes".
[[nodiscard]] inline std::string BytesText(std::uint64_t count) {
    return Counted(count, "byte", "bytes");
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

} // namespace muimport
