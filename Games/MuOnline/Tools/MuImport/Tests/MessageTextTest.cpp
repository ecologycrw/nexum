// The text that the messages of every area of muimport share (CA-01 of slice 8): a count with its name, a
// count of bytes, and a number and some bytes in hexadecimal digits.
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>

#include <doctest/doctest.h>

#include "MuImport/Text/MessageText.hpp"

namespace {

TEST_CASE("[0008-CA-01] a count goes with the name of one only when it is 1") {
    CHECK(muimport::Counted(0, "vertex", "vertices") == "0 vertices");
    CHECK(muimport::Counted(1, "vertex", "vertices") == "1 vertex");
    CHECK(muimport::Counted(2, "vertex", "vertices") == "2 vertices");
    CHECK(muimport::Counted(std::numeric_limits<std::uint64_t>::max(), "file", "files") ==
          "18446744073709551615 files");
    CHECK(muimport::BytesText(0) == "0 bytes");
    CHECK(muimport::BytesText(1) == "1 byte");
    CHECK(muimport::BytesText(2) == "2 bytes");
}

TEST_CASE("[0008-CA-01] a number and some bytes are written in hexadecimal digits, in capital letters") {
    CHECK(muimport::HexText(0x0A, 2) == "0x0A");
    CHECK(muimport::HexText(0x0BADF00DU, 8) == "0x0BADF00D");
    CHECK(muimport::HexText(0, 8) == "0x00000000");
    constexpr std::array kBytes{std::byte{0x43}, std::byte{0x00}, std::byte{0xAF}};
    CHECK(muimport::BytesHexText(kBytes) == "43 00 AF");
    CHECK(muimport::BytesHexText({}).empty());
}

} // namespace
