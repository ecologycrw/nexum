#pragma once

// UTF-8 (RFC 3629), the encoding of every text of the engine: the one check of whether bytes from outside are
// UTF-8, used by the texts of the cache, the typed text and the arrangement of the authoring tools (INV-12).

#include <cstddef>
#include <optional>
#include <string_view>

namespace nexum::core {

// One character of UTF-8 in a text.
struct Utf8Character {
    // Its bytes in the text, 1 to 4, or 0 when no character of UTF-8 starts there.
    std::size_t length = 0;
    // Its number in Unicode, from U+0000 to U+10FFFF and never a surrogate of UTF-16; 0 when there is no
    // character.
    char32_t number = 0;
};

// The character that starts at byte `at` of `text`, which must be before the end of the text. RFC 3629,
// sections 3 and 4: the high bits of the first byte say how many bytes the character has, each byte after the
// first has the high bits 10, and a character is written only in its shortest form. A character cut by the
// end of the text is no character.
[[nodiscard]] Utf8Character Utf8CharacterAt(std::string_view text, std::size_t at) noexcept;

// The first byte of the character at which `text` stops being UTF-8, or nothing when all of it is.
[[nodiscard]] std::optional<std::size_t> FindNotUtf8(std::string_view text) noexcept;

} // namespace nexum::core
