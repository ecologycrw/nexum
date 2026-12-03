#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <string>

#include <doctest/doctest.h>

#include "Nexum/Core/ByteReader.hpp"

using nexum::core::ByteReader;

namespace {

template <typename... Values>
[[nodiscard]] constexpr std::array<std::byte, sizeof...(Values)> MakeBytes(Values... values) noexcept {
    return {static_cast<std::byte>(values)...};
}

// The message of a read that must fail; empty when it did not fail, so the check shows what happened.
template <typename Value>
[[nodiscard]] std::string ErrorOf(const nexum::core::Result<Value>& result) {
    return result ? std::string{} : result.error().message;
}

} // namespace

TEST_CASE("[0003-CA-08] the byte reader reads each integer and the float in little-endian") {
    constexpr auto kBytes = MakeBytes(0xAB,                                           // uint8 0xAB
                                      0x34, 0x12,                                     // uint16 0x1234
                                      0x78, 0x56, 0x34, 0x12,                         // uint32 0x12345678
                                      0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01, // uint64
                                      0x80,                                           // int8 -128
                                      0xFF, 0xFF,                                     // int16 -1
                                      0xFE, 0xFF, 0xFF, 0xFF,                         // int32 -2
                                      0x00, 0x00, 0xC0, 0xBF);                        // float -1.5
    ByteReader reader{kBytes};

    CHECK(reader.Read<std::uint8_t>("a byte") == std::uint8_t{0xAB});
    CHECK(reader.Read<std::uint16_t>("a word") == std::uint16_t{0x1234});
    CHECK(reader.Read<std::uint32_t>("a double word") == std::uint32_t{0x12345678U});
    CHECK(reader.Offset() == 7);
    CHECK(reader.Read<std::uint64_t>("a quad word") == std::uint64_t{0x0123456789ABCDEFULL});
    CHECK(reader.Read<std::int8_t>("a signed byte") == std::int8_t{-128});
    CHECK(reader.Read<std::int16_t>("the parent") == std::int16_t{-1});
    CHECK(reader.Read<std::int32_t>("a signed word") == std::int32_t{-2});
    CHECK(reader.ReadFloat("a float") == -1.5F);

    CHECK(reader.Offset() == kBytes.size());
    CHECK(reader.Remaining() == 0);
    CHECK(reader.AtEnd());
    CHECK(reader.CheckEnd());
}

TEST_CASE("[0003-CA-08] a read past the end is refused with the place, and moves nothing") {
    constexpr auto kBytes = MakeBytes(0x01, 0x02, 0x03);
    ByteReader reader{kBytes};

    CHECK(ErrorOf(reader.Read<std::uint32_t>("the bone count")) ==
          "the data is cut in the bone count: 4 bytes from byte 0, but the data ends at byte 3");
    CHECK(reader.Offset() == 0);

    CHECK(reader.Read<std::uint16_t>("a word") == std::uint16_t{0x0201});
    CHECK(ErrorOf(reader.Read<std::int16_t>("the parent")) ==
          "the data is cut in the parent: 2 bytes from byte 2, but the data ends at byte 3");
    CHECK(ErrorOf(reader.ReadFloat("the position")) ==
          "the data is cut in the position: 4 bytes from byte 2, but the data ends at byte 3");
    CHECK(reader.Offset() == 2);

    CHECK(reader.Read<std::uint8_t>("the last byte") == std::uint8_t{0x03});
    CHECK(ErrorOf(reader.Read<std::uint8_t>("the flags")) ==
          "the data is cut in the flags: 1 byte from byte 3, but the data ends at byte 3");
    CHECK(reader.AtEnd());
}

TEST_CASE("[0003-CA-08] the byte reader refuses everything in empty data but the end") {
    ByteReader reader{std::span<const std::byte>{}};

    CHECK(reader.AtEnd());
    CHECK(reader.CheckEnd());
    CHECK(reader.ReadBytes(0, "nothing"));
    CHECK(ErrorOf(reader.Read<std::uint64_t>("the size")) ==
          "the data is cut in the size: 8 bytes from byte 0, but the data ends at byte 0");
    CHECK(ErrorOf(reader.Skip(1, "the reserved byte")) ==
          "the data is cut in the reserved byte: 1 byte from byte 0, but the data ends at byte 0");
}

TEST_CASE("[0003-CA-08] runs of bytes are read without a copy, and skipped, only when they fit") {
    constexpr auto kBytes = MakeBytes(0x4E, 0x58, 0x01, 0x02, 0x03);
    ByteReader reader{kBytes};

    const auto mark = reader.ReadBytes(2, "the mark");
    REQUIRE(mark);
    CHECK(mark->data() == kBytes.data());
    CHECK(mark->size() == 2);

    CHECK(ErrorOf(reader.ReadBytes(4, "the name")) ==
          "the data is cut in the name: 4 bytes from byte 2, but the data ends at byte 5");
    CHECK(ErrorOf(reader.Skip(4, "the reserved bytes")) ==
          "the data is cut in the reserved bytes: 4 bytes from byte 2, but the data ends at byte 5");
    CHECK(reader.Offset() == 2);

    CHECK(reader.Skip(1, "the reserved byte"));
    const auto rest = reader.ReadBytes(2, "the rest");
    REQUIRE(rest);
    CHECK(rest->data() == &kBytes[3]);
    CHECK(reader.AtEnd());
}

TEST_CASE("[0003-CA-08] a count is checked against the bytes left before memory is reserved for it") {
    const std::array<std::byte, 10> bytes{};
    ByteReader reader{bytes};

    CHECK(reader.CheckFits(2, 5, "the vertices"));
    CHECK(reader.CheckFits(0, 36, "no vertices"));
    CHECK(reader.CheckFits(std::numeric_limits<std::size_t>::max(), 0, "empty items"));
    CHECK(ErrorOf(reader.CheckFits(3, 4, "the vertices")) ==
          "the data is cut in the vertices: 3 items of 4 bytes from byte 0, but the data ends at byte 10");
    CHECK(ErrorOf(reader.CheckFits(1, 11, "the vertex")) ==
          "the data is cut in the vertex: 1 item of 11 bytes from byte 0, but the data ends at byte 10");

    // The checks move nothing.
    REQUIRE(reader.Skip(4, "the header"));
    CHECK(reader.CheckFits(3, 2, "the indices"));
    CHECK(ErrorOf(reader.CheckFits(2, 4, "the indices")) ==
          "the data is cut in the indices: 2 items of 4 bytes from byte 4, but the data ends at byte 10");
    CHECK(reader.Offset() == 4);
}

TEST_CASE("[0003-CA-08] a count whose size wraps around the integer is refused") {
    // Half of the largest size, plus one, items of 2 bytes: multiplied, the size wraps around to 0, which
    // would fit in anything.
    constexpr std::size_t kCount = (std::numeric_limits<std::size_t>::max() / 2) + 1;
    const std::array<std::byte, 10> bytes{};
    const ByteReader reader{bytes};

    CHECK(ErrorOf(reader.CheckFits(kCount, 2, "the indices")) ==
          "the data is cut in the indices: " + std::to_string(kCount) +
              " items of 2 bytes from byte 0, but the data ends at byte 10");
}

TEST_CASE("[0003-CA-08] a part reads only its own bytes and counts the places from the start of the data") {
    constexpr auto kBytes = MakeBytes(0xAA, 0xBB,             // before the part
                                      0x01, 0x00, 0x00, 0x00, // the part: one double word
                                      0x07, 0x08,             //           and two bytes more
                                      0x10, 0x20, 0x30, 0x40);
    ByteReader reader{kBytes};
    REQUIRE(reader.Skip(2, "the header"));

    auto part = reader.ReadPart(6, "the block");
    REQUIRE(part);
    CHECK(reader.Offset() == 8);
    CHECK(part->Offset() == 2);
    CHECK(part->Remaining() == 6);

    CHECK(part->Read<std::uint32_t>("the bone count") == std::uint32_t{1});
    CHECK(ErrorOf(part->Read<std::uint32_t>("the bone name")) ==
          "the data is cut in the bone name: 4 bytes from byte 6, but the data ends at byte 8");
    CHECK(ErrorOf(part->CheckFits(1, 3, "the bones")) ==
          "the data is cut in the bones: 1 item of 3 bytes from byte 6, but the data ends at byte 8");
    CHECK(ErrorOf(part->CheckEnd()) == "the data has 2 bytes too many, from byte 6");

    CHECK(ErrorOf(reader.ReadPart(5, "the next block")) ==
          "the data is cut in the next block: 5 bytes from byte 8, but the data ends at byte 12");
    CHECK(reader.Read<std::uint32_t>("the last double word") == std::uint32_t{0x40302010U});
}

TEST_CASE("[0003-CA-08] bytes left over after the last read are refused") {
    constexpr auto kBytes = MakeBytes(0x01, 0x02, 0x03);
    ByteReader reader{kBytes};
    REQUIRE(reader.Read<std::uint16_t>("a word"));

    CHECK(ErrorOf(reader.CheckEnd()) == "the data has 1 byte too many, from byte 2");
    CHECK(reader.Offset() == 2);
}

TEST_CASE("[0003-CA-08] a float is read with all its bits, infinities and NaN included") {
    constexpr auto kBytes = MakeBytes(0x00, 0x00, 0x80, 0x7F,  // +infinity
                                      0x01, 0x00, 0xC0, 0x7F,  // a quiet NaN with a payload
                                      0x00, 0x00, 0x00, 0x80,  // -0
                                      0x01, 0x00, 0x00, 0x00); // the smallest denormal
    ByteReader reader{kBytes};

    for (const std::uint32_t expected : {0x7F800000U, 0x7FC00001U, 0x80000000U, 0x00000001U}) {
        CAPTURE(expected);
        const auto value = reader.ReadFloat("a float");
        REQUIRE(value);
        CHECK(std::bit_cast<std::uint32_t>(*value) == expected);
    }
}
