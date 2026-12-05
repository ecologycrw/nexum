// The names of a model as the cache keeps them (CA-07 of slice 3): the cache takes only UTF-8 without
// control characters, and a name of the original files is bytes in an unknown encoding. Each byte outside
// printable ASCII becomes %XX, and so does a % of the name itself, so that nothing is lost.
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include <doctest/doctest.h>

#include "MuImport/Convert/NameEscaping.hpp"

namespace {

using muimport::convert::EscapeName;

// The test's own way back from the text to the bytes, to show that nothing is lost.
[[nodiscard]] std::optional<std::string> Unescape(std::string_view text) {
    constexpr std::string_view kDigits = "0123456789ABCDEF";
    constexpr std::size_t kEscapeLength = 3;
    std::string bytes;
    for (std::size_t at = 0; at < text.size(); ++at) {
        if (text[at] != '%') {
            bytes += text[at];
            continue;
        }
        if (text.size() - at < kEscapeLength) {
            return std::nullopt;
        }
        const std::size_t high = kDigits.find(text[at + 1]);
        const std::size_t low = kDigits.find(text[at + 2]);
        if (high == std::string_view::npos || low == std::string_view::npos) {
            return std::nullopt;
        }
        bytes += static_cast<char>(high * 16 + low);
        at += kEscapeLength - 1;
    }
    return bytes;
}

[[nodiscard]] bool IsPrintableAscii(std::string_view text) {
    for (const char letter : text) {
        if (letter < ' ' || letter > '~') {
            return false;
        }
    }
    return true;
}

TEST_CASE("[0003-CA-07] a name in printable ASCII stays as it is") {
    CHECK(EscapeName("Bip01 Spine") == "Bip01 Spine");
    CHECK(EscapeName("a_DCR.tga") == "a_DCR.tga");
    CHECK(EscapeName("") == "");
}

TEST_CASE("[0003-CA-07] each byte outside ASCII becomes %XX, with the digits in upper case") {
    CHECK(EscapeName(std::string("p") + '\xE9' + ".jpg") == "p%E9.jpg");
    // Two bytes of a letter of another encoding stay two bytes.
    CHECK(EscapeName(std::string("\xB0\xA1_R.tga")) == "%B0%A1_R.tga");
    CHECK(EscapeName(std::string(1, '\xFF')) == "%FF");
    CHECK(EscapeName(std::string(1, '\x80')) == "%80");
}

TEST_CASE("[0003-CA-07] a % of the name itself becomes %25") {
    CHECK(EscapeName("50%.jpg") == "50%25.jpg");
    CHECK(EscapeName("%E9") == "%25E9");
}

TEST_CASE("[0003-CA-07] a control character becomes %XX too, because the cache refuses it") {
    CHECK(EscapeName(std::string{'a', '\x01', 'b'}) == "a%01b");
    CHECK(EscapeName(std::string{'a', '\x1F', 'b'}) == "a%1Fb");
    CHECK(EscapeName(std::string{'a', '\x7F', 'b'}) == "a%7Fb");
}

TEST_CASE("[0003-CA-07] every byte comes back from the text, which is always printable ASCII") {
    std::string everyByte;
    for (int value = 1; value < 256; ++value) {
        everyByte += static_cast<char>(value);
    }
    const std::string text = EscapeName(everyByte);
    CHECK(IsPrintableAscii(text));
    CHECK(Unescape(text) == everyByte);
}

} // namespace
