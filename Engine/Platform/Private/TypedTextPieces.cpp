#include "TypedTextPieces.hpp"

#include <algorithm>
#include <array>
#include <cstdint>

namespace nexum::platform {

namespace {

// RFC 3629, sections 3 and 4: a character has 1 to 4 bytes. The high bits of its first byte say how many, and
// each byte after the first has the high bits 10 and carries 6 more bits of the number of the character.
struct Lead {
    // The high bits that say the length, and their value.
    std::uint8_t mask;
    std::uint8_t mark;
    std::size_t length;
    // The smallest number written with this length: a smaller one has a shorter form, the only one allowed.
    std::uint32_t lowest;
};

constexpr std::array kLeads{
    Lead{.mask = 0b1000'0000, .mark = 0b0000'0000, .length = 1, .lowest = 0},
    Lead{.mask = 0b1110'0000, .mark = 0b1100'0000, .length = 2, .lowest = 0x80},
    Lead{.mask = 0b1111'0000, .mark = 0b1110'0000, .length = 3, .lowest = 0x800},
    Lead{.mask = 0b1111'1000, .mark = 0b1111'0000, .length = 4, .lowest = 0x10000},
};
constexpr std::uint8_t kNextMask = 0b1100'0000;
constexpr std::uint8_t kNextMark = 0b1000'0000;
constexpr unsigned kBitsOfNext = 6;
// The surrogates of UTF-16 and what is past the last character of Unicode are not characters of UTF-8.
constexpr std::uint32_t kFirstSurrogate = 0xD800;
constexpr std::uint32_t kLastSurrogate = 0xDFFF;
constexpr std::uint32_t kLastCharacter = 0x10FFFF;

[[nodiscard]] std::uint8_t UnitAt(std::string_view text, std::size_t at) noexcept {
    return static_cast<std::uint8_t>(text[at]);
}

// The length of the character that starts at byte `at` of the text, or 0 when no character starts there.
[[nodiscard]] std::size_t CharacterLength(std::string_view text, std::size_t at) noexcept {
    const std::uint8_t first = UnitAt(text, at);
    const auto lead =
        std::ranges::find_if(kLeads, [first](const Lead& one) { return (first & one.mask) == one.mark; });
    if (lead == kLeads.end() || lead->length > text.size() - at) {
        return 0;
    }
    auto number = static_cast<std::uint32_t>(first & ~lead->mask);
    for (std::size_t next = at + 1; next < at + lead->length; ++next) {
        const std::uint8_t unit = UnitAt(text, next);
        if ((unit & kNextMask) != kNextMark) {
            return 0;
        }
        number = (number << kBitsOfNext) | static_cast<std::uint32_t>(unit & ~kNextMask);
    }
    const bool shortest = number >= lead->lowest;
    const bool surrogate = number >= kFirstSurrogate && number <= kLastSurrogate;
    return shortest && !surrogate && number <= kLastCharacter ? lead->length : 0;
}

} // namespace

std::optional<std::size_t> FindNotUtf8(std::string_view text) noexcept {
    for (std::size_t at = 0; at < text.size();) {
        const std::size_t length = CharacterLength(text, at);
        if (length == 0) {
            return at;
        }
        at += length;
    }
    return std::nullopt;
}

TypedText FirstTypedPiece(std::string_view text) noexcept {
    std::size_t size = 0;
    while (size < text.size()) {
        const std::size_t length = CharacterLength(text, size);
        if (length == 0 || size + length > TypedText::kCapacity) {
            break;
        }
        size += length;
    }
    TypedText piece;
    std::ranges::copy(text.substr(0, size), piece.bytes.begin());
    piece.size = static_cast<std::uint8_t>(size);
    return piece;
}

} // namespace nexum::platform
