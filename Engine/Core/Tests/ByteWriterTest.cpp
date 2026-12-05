#include <algorithm>
#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"

using nexum::core::ByteReader;
using nexum::core::ByteWriter;

namespace {

template <typename... Values>
[[nodiscard]] constexpr std::array<std::byte, sizeof...(Values)> MakeBytes(Values... values) noexcept {
    return {static_cast<std::byte>(values)...};
}

[[nodiscard]] bool SameBytes(std::span<const std::byte> left, std::span<const std::byte> right) {
    return std::ranges::equal(left, right);
}

} // namespace

TEST_CASE("[0003-CA-08] the byte writer writes the fixed bytes of each integer and the float") {
    ByteWriter writer;
    writer.Write(std::uint8_t{0xAB});
    writer.Write(std::uint16_t{0x1234});
    writer.Write(std::uint32_t{0x12345678U});
    writer.Write(std::uint64_t{0x0123456789ABCDEFULL});
    writer.Write(std::int8_t{-128});
    writer.Write(std::int16_t{-1});
    writer.Write(std::int32_t{-2});
    writer.WriteFloat(-1.5F);

    constexpr auto kExpected = MakeBytes(0xAB,                                           // uint8
                                         0x34, 0x12,                                     // uint16
                                         0x78, 0x56, 0x34, 0x12,                         // uint32
                                         0xEF, 0xCD, 0xAB, 0x89, 0x67, 0x45, 0x23, 0x01, // uint64
                                         0x80,                                           // int8 -128
                                         0xFF, 0xFF,                                     // int16 -1
                                         0xFE, 0xFF, 0xFF, 0xFF,                         // int32 -2
                                         0x00, 0x00, 0xC0, 0xBF);                        // float -1.5
    CHECK(writer.Size() == kExpected.size());
    CHECK(SameBytes(writer.Bytes(), kExpected));
}

TEST_CASE("[0003-CA-08] what the byte writer writes, the byte reader reads back the same") {
    constexpr auto kMark = MakeBytes(0x4E, 0x58, 0x1A);
    constexpr std::array kFloats{-0.0F, std::numeric_limits<float>::infinity(),
                                 std::numeric_limits<float>::denorm_min(), std::numeric_limits<float>::max(),
                                 std::bit_cast<float>(0x7FC00001U)};

    ByteWriter writer;
    writer.WriteBytes(kMark);
    writer.Write(std::numeric_limits<std::uint8_t>::max());
    writer.Write(std::numeric_limits<std::int8_t>::min());
    writer.Write(std::numeric_limits<std::uint16_t>::max());
    writer.Write(std::numeric_limits<std::int16_t>::min());
    writer.Write(std::numeric_limits<std::uint32_t>::max());
    writer.Write(std::numeric_limits<std::int32_t>::min());
    writer.Write(std::numeric_limits<std::uint64_t>::max());
    writer.Write(std::numeric_limits<std::int64_t>::min());
    for (const float value : kFloats) {
        writer.WriteFloat(value);
    }
    const std::vector<std::byte> bytes = writer.TakeBytes();

    ByteReader reader{bytes};
    const auto mark = reader.ReadBytes(kMark.size(), "the mark");
    REQUIRE(mark);
    CHECK(SameBytes(*mark, kMark));
    CHECK(reader.Read<std::uint8_t>("a") == std::numeric_limits<std::uint8_t>::max());
    CHECK(reader.Read<std::int8_t>("b") == std::numeric_limits<std::int8_t>::min());
    CHECK(reader.Read<std::uint16_t>("c") == std::numeric_limits<std::uint16_t>::max());
    CHECK(reader.Read<std::int16_t>("d") == std::numeric_limits<std::int16_t>::min());
    CHECK(reader.Read<std::uint32_t>("e") == std::numeric_limits<std::uint32_t>::max());
    CHECK(reader.Read<std::int32_t>("f") == std::numeric_limits<std::int32_t>::min());
    CHECK(reader.Read<std::uint64_t>("g") == std::numeric_limits<std::uint64_t>::max());
    CHECK(reader.Read<std::int64_t>("h") == std::numeric_limits<std::int64_t>::min());
    for (const float expected : kFloats) {
        const auto value = reader.ReadFloat("a float");
        REQUIRE(value);
        CHECK(std::bit_cast<std::uint32_t>(*value) == std::bit_cast<std::uint32_t>(expected));
    }
    CHECK(reader.CheckEnd());
}

TEST_CASE("[0003-CA-08] the byte writer gives its bytes away and starts again empty") {
    constexpr auto kFirst = MakeBytes(0x01, 0x02);
    ByteWriter writer;
    writer.WriteBytes(kFirst);
    writer.WriteBytes(std::span<const std::byte>{});

    const std::vector<std::byte> taken = writer.TakeBytes();
    CHECK(SameBytes(taken, kFirst));
    CHECK(writer.Size() == 0);
    CHECK(writer.Bytes().empty());

    writer.Write(std::uint16_t{0x0403});
    CHECK(SameBytes(writer.Bytes(), MakeBytes(0x03, 0x04)));
}
