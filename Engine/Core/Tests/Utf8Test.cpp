// The one check of UTF-8 of the engine (RFC 3629), for the texts of the cache, the typed text and the
// arrangement of the authoring tools: the characters of 1 to 4 bytes at the edges of each length, and each
// way a text stops being UTF-8.
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <doctest/doctest.h>

#include "Nexum/Core/Utf8.hpp"

using nexum::core::FindNotUtf8;
using nexum::core::Utf8CharacterAt;

namespace {

struct Expected {
    std::string_view text;
    std::size_t length;
    char32_t number;
};

struct Fault {
    std::string_view text;
    std::size_t at;
    std::string_view why;
};

} // namespace

TEST_CASE("a character of UTF-8 is read with its length and its number, at the edges of each length") {
    for (const Expected& expected : {
             // The null character, which a literal alone would end at.
             Expected{.text = std::string_view{"\0", 1}, .length = 1, .number = 0x0},
             Expected{.text = "A", .length = 1, .number = 0x41},
             Expected{.text = "\x7F", .length = 1, .number = 0x7F},
             Expected{.text = "\xC2\x80", .length = 2, .number = 0x80},
             Expected{.text = "\xC3\xA9", .length = 2, .number = 0xE9},
             Expected{.text = "\xDF\xBF", .length = 2, .number = 0x7FF},
             Expected{.text = "\xE0\xA0\x80", .length = 3, .number = 0x800},
             Expected{.text = "\xE2\x82\xAC", .length = 3, .number = 0x20AC},
             Expected{.text = "\xED\x9F\xBF", .length = 3, .number = 0xD7FF},
             Expected{.text = "\xEE\x80\x80", .length = 3, .number = 0xE000},
             Expected{.text = "\xEF\xBF\xBF", .length = 3, .number = 0xFFFF},
             Expected{.text = "\xF0\x90\x80\x80", .length = 4, .number = 0x10000},
             Expected{.text = "\xF0\x9F\x98\x80", .length = 4, .number = 0x1F600},
             Expected{.text = "\xF4\x8F\xBF\xBF", .length = 4, .number = 0x10FFFF},
         }) {
        INFO("the number: ", static_cast<unsigned>(expected.number));
        const auto character = Utf8CharacterAt(expected.text, 0);
        CHECK(character.length == expected.length);
        CHECK(character.number == expected.number);
        CHECK_FALSE(FindNotUtf8(expected.text).has_value());
    }
    // In the middle of a text, the character starts at the byte asked for.
    const auto euro = Utf8CharacterAt("a\xE2\x82\xAC!", 1);
    CHECK(euro.length == 3);
    CHECK(euro.number == 0x20AC);
    CHECK_FALSE(FindNotUtf8("").has_value());
    CHECK_FALSE(FindNotUtf8("A layout: \xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80\n").has_value());
}

TEST_CASE("a text stops being UTF-8 at the first byte where no character starts, for each reason") {
    for (const Fault& fault : {
             Fault{.text = "\x80", .at = 0, .why = "a byte after the first, alone"},
             Fault{.text = "ab\xBF", .at = 2, .why = "a byte after the first, alone"},
             Fault{.text = "\xF8\x88\x80\x80\x80", .at = 0, .why = "a first byte of 5 bytes"},
             Fault{.text = "\xFF", .at = 0, .why = "a byte that is never in UTF-8"},
             Fault{.text = "a\xC3(", .at = 1, .why = "a second byte without the high bits 10"},
             Fault{.text = "\xE2\x82(", .at = 0, .why = "a third byte without the high bits 10"},
             Fault{.text = "\xC0\xAF", .at = 0, .why = "a longer form of U+002F"},
             Fault{.text = "\xC1\xBF", .at = 0, .why = "a longer form of U+007F"},
             Fault{.text = "\xE0\x9F\xBF", .at = 0, .why = "a longer form of U+07FF"},
             Fault{.text = "\xF0\x8F\xBF\xBF", .at = 0, .why = "a longer form of U+FFFF"},
             Fault{.text = "\xED\xA0\x80", .at = 0, .why = "the first surrogate"},
             Fault{.text = "\xED\xBF\xBF", .at = 0, .why = "the last surrogate"},
             Fault{.text = "\xF4\x90\x80\x80", .at = 0, .why = "past U+10FFFF"},
             Fault{.text = "\xF5\x80\x80\x80", .at = 0, .why = "past U+10FFFF"},
             Fault{.text = "abc\xE2\x82", .at = 3, .why = "a character cut by the end of the text"},
             Fault{.text = "\xC3\xA9\xF0\x9F\x98", .at = 2, .why = "a character cut by the end of the text"},
         }) {
        INFO("the fault: ", std::string(fault.why));
        const std::optional<std::size_t> found = FindNotUtf8(fault.text);
        REQUIRE(found.has_value());
        CHECK(*found == fault.at);
        const auto character = Utf8CharacterAt(fault.text, fault.at);
        CHECK(character.length == 0);
        CHECK(character.number == 0);
    }
}
