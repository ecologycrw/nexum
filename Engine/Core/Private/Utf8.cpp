#include "Nexum/Core/Utf8.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

#include "Nexum/Core/Assert.hpp"

namespace nexum::core {

namespace {

// RFC 3629, sections 3 and 4: the high bits of the first byte of a character say how many bytes it has.
struct Lead {
    // The high bits that say the length, and their value.
    std::uint8_t mask;
    std::uint8_t mark;
    std::size_t length;
    // The smallest number written with this length: a smaller one has a shorter form, the only one allowed.
    char32_t lowest;
};

constexpr std::array kLeads{
    Lead{.mask = 0b1000'0000, .mark = 0b0000'0000, .length = 1, .lowest = 0},
    Lead{.mask = 0b1110'0000, .mark = 0b1100'0000, .length = 2, .lowest = 0x80},
    Lead{.mask = 0b1111'0000, .mark = 0b1110'0000, .length = 3, .lowest = 0x800},
    Lead{.mask = 0b1111'1000, .mark = 0b1111'0000, .length = 4, .lowest = 0x10000},
};
// Each byte after the first has the high bits 10 and carries 6 more bits of the number of the character.
constexpr std::uint8_t kNextMask = 0b1100'0000;
constexpr std::uint8_t kNextMark = 0b1000'0000;
constexpr unsigned kBitsOfNext = 6;
// The surrogates of UTF-16 and what is past the last character of Unicode are not characters of UTF-8.
constexpr char32_t kFirstSurrogate = 0xD800;
constexpr char32_t kLastSurrogate = 0xDFFF;
constexpr char32_t kLastCharacter = 0x10FFFF;

[[nodiscard]] std::uint8_t UnitAt(std::string_view text, std::size_t at) noexcept {
    return static_cast<std::uint8_t>(text[at]);
}

} // namespace

Utf8Character Utf8CharacterAt(std::string_view text, std::size_t at) noexcept {
    NEXUM_ASSERT(at < text.size());
    const std::uint8_t first = UnitAt(text, at);
    const auto lead =
        std::ranges::find_if(kLeads, [first](const Lead& one) { return (first & one.mask) == one.mark; });
    if (lead == kLeads.end() || lead->length > text.size() - at) {
        return {};
    }
    auto number = static_cast<char32_t>(first & ~lead->mask);
    for (std::size_t next = at + 1; next < at + lead->length; ++next) {
        const std::uint8_t unit = UnitAt(text, next);
        if ((unit & kNextMask) != kNextMark) {
            return {};
        }
        number = (number << kBitsOfNext) | static_cast<char32_t>(unit & ~kNextMask);
    }
    const bool shortest = number >= lead->lowest;
    const bool surrogate = number >= kFirstSurrogate && number <= kLastSurrogate;
    if (!shortest || surrogate || number > kLastCharacter) {
        return {};
    }
    return Utf8Character{.length = lead->length, .number = number};
}

std::optional<std::size_t> FindNotUtf8(std::string_view text) noexcept {
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t length = Utf8CharacterAt(text, at).length;
        if (length == 0) {
            return at;
        }
        at += length;
    }
    return std::nullopt;
}

} // namespace nexum::core
