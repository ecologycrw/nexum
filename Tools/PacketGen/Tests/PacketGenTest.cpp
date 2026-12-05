// The code that packetgen generates from Fixture.xml, a file written for these tests: every kind of field
// lands on the bytes the XML declares, with the byte order and the bit position of each field (CA-03).
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Core/Result.hpp"
#include "PacketGen/Fixture/EveryField.hpp"
#include "PacketGen/Fixture/Fixed.hpp"
#include "PacketGen/Fixture/PointList.hpp"

namespace {

using packetgen::fixture::EveryField;
using packetgen::fixture::Fixed;
using packetgen::fixture::PointList;

template <std::size_t Size>
[[nodiscard]] std::array<std::byte, Size> Bytes(const std::array<std::uint8_t, Size>& values) {
    std::array<std::byte, Size> bytes{};
    for (std::size_t index = 0; index < Size; ++index) {
        bytes[index] = std::byte{values[index]};
    }
    return bytes;
}

// The reason of a refusal; the test stops when there was none.
template <typename Value>
[[nodiscard]] std::string ReasonOf(const nexum::core::Result<Value>& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

} // namespace

TEST_CASE("[0001-CA-03] a generated writer puts every kind of field on the bytes the XML declares") {
    std::array<std::byte, 31> buffer{};
    const auto writer = EveryField::Writer::Create(buffer);
    REQUIRE(writer.has_value());
    CHECK(buffer[19] == std::byte{2}); // the default value Color.Green, written by Create
    writer->SetHigh(0x0A);
    writer->SetLow(0x05);
    writer->SetLittle(0x1234);
    writer->SetBig(0x1234);
    writer->SetBigWord(0x01020304);
    writer->SetFlag(true);
    REQUIRE(writer->SetLabel("abc").has_value());
    writer->SetPaint(EveryField::Color::Red);
    writer->SetLittleLong(0x0807060504030201);
    const std::array<std::byte, 3> rest{std::byte{0xEE}, std::byte{0xFF}, std::byte{0x11}};
    REQUIRE(writer->SetRest(rest).has_value());

    const auto expected =
        Bytes<31>({0xC1, 31, 0xA1, 0x02, 0xA5, 0x34, 0x12, 0x12, 0x34, 0x01, 0x02, 0x03, 0x04, 0x08, 'a', 'b',
                   'c',  0,  0,    1,    0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0xEE, 0xFF, 0x11});
    CHECK(buffer == expected);
}

TEST_CASE("[0001-CA-03] a generated view reads every kind of field from the bytes the XML declares") {
    const auto bytes =
        Bytes<30>({0xC3, 30,  0xA1, 0x02, 0x3C, 0xCD, 0xAB, 0xAB, 0xCD, 0xFF, 0x00, 0x00, 0x01, 0xF7, 'h',
                   'e',  'l', 'l',  'o',  2,    0xFF, 0,    0,    0,    0,    0,    0,    0x80, 0x42, 0x43});
    const auto view = EveryField::View::Read(bytes);
    REQUIRE(view.has_value());
    CHECK(view->High() == 0x03);
    CHECK(view->Low() == 0x0C);
    CHECK(view->Little() == 0xABCD);
    CHECK(view->Big() == 0xABCD);
    CHECK(view->BigWord() == 0xFF000001);
    CHECK_FALSE(view->Flag()); // 0xF7 has every bit but bit 3
    CHECK(view->Label().Equals("hello"));
    CHECK(view->Paint() == EveryField::Color::Green);
    CHECK(view->LittleLong() == 0x80000000000000FF);
    CHECK(view->Rest().size() == 2);
}

TEST_CASE(
    "[0001-CA-03] a generated view refuses a message that is not its packet, without reading past the end") {
    std::array<std::byte, 28> bytes{};
    REQUIRE(EveryField::Writer::Create(bytes).has_value());
    CHECK(EveryField::View::Read(bytes).has_value());

    // One byte shorter than the last fixed field, with the length corrected: refused, with the reason.
    std::vector<std::byte> shorter(bytes.begin(), bytes.end() - 1);
    shorter[1] = std::byte{27};
    CHECK(ReasonOf(EveryField::View::Read(shorter)) ==
          "the EveryField needs at least 28 bytes, but it has 27");

    auto wrongLength = bytes;
    wrongLength[1] = std::byte{29};
    CHECK(ReasonOf(EveryField::View::Read(wrongLength)) == "the EveryField declares 29 bytes, but it has 28");
    auto wrongCode = bytes;
    wrongCode[2] = std::byte{0xA2};
    CHECK(ReasonOf(EveryField::View::Read(wrongCode)) ==
          "the message is not a EveryField: code A2 instead of A1");
    auto wrongSubCode = bytes;
    wrongSubCode[3] = std::byte{0x03};
    CHECK(ReasonOf(EveryField::View::Read(wrongSubCode)) == "the message is not a EveryField: wrong subcode");
    // A C2 reads its length from two bytes, which here say 7329: without the check of the header, the length
    // would refuse it, for another reason.
    auto wrongHeader = bytes;
    wrongHeader[0] = std::byte{0xC2};
    CHECK(ReasonOf(EveryField::View::Read(wrongHeader)) == "the message is not a EveryField: wrong header");
    // Two bytes cannot hold the header and the code.
    CHECK(ReasonOf(EveryField::View::Read(std::span<const std::byte>(bytes).first(2))) ==
          "the message is not a EveryField: wrong header");
}

TEST_CASE("[0001-CA-03] a generated writer refuses a text or a buffer that does not fit") {
    std::array<std::byte, 28> buffer{};
    const auto writer = EveryField::Writer::Create(buffer);
    REQUIRE(writer.has_value());
    CHECK(ReasonOf(writer->SetLabel("sixsix")) == "the text has 6 bytes, and the field only 5");
    CHECK(writer->SetLabel("five5").has_value());

    std::array<std::byte, 27> small{};
    CHECK(ReasonOf(EveryField::Writer::Create(small)) == "a EveryField has from 28 to 255 bytes, not 27");
    std::vector<std::byte> large(256);
    CHECK(ReasonOf(EveryField::Writer::Create(large)) == "a EveryField has from 28 to 255 bytes, not 256");
}

TEST_CASE("[0001-CA-03] a generated list counts by its count field and refuses an item past the end") {
    // C2 with a big-endian length of 11, the code B0, the count 2 and two points of 3 bytes: (1, 2) and (3,
    // 4).
    const auto bytes = Bytes<11>({0xC2, 0x00, 11, 0xB0, 2, 1, 2, 0, 3, 4, 0});
    const auto view = PointList::View::Read(bytes);
    REQUIRE(view.has_value());
    CHECK(view->PointsCount() == 2);
    const auto first = view->Points(0);
    REQUIRE(first.has_value());
    CHECK(first->X() == 1);
    CHECK(first->Y() == 2);
    const auto second = view->Points(1);
    REQUIRE(second.has_value());
    CHECK(second->X() == 3);
    CHECK(second->Y() == 4);
    CHECK(ReasonOf(view->Points(2)) == "the Point needs 3 bytes, but only 0 are left");

    // The same packet cut in the middle of the second point: the count still says 2, and the second point is
    // refused.
    const auto cut = Bytes<10>({0xC2, 0x00, 10, 0xB0, 2, 1, 2, 0, 3, 4});
    const auto cutView = PointList::View::Read(cut);
    REQUIRE(cutView.has_value());
    CHECK(cutView->PointsCount() == 2);
    CHECK(cutView->Points(0).has_value());
    CHECK(ReasonOf(cutView->Points(1)) == "the Point needs 3 bytes, but only 2 are left");

    std::vector<std::byte> buffer(8);
    const auto writer = PointList::Writer::Create(buffer);
    REQUIRE(writer.has_value());
    writer->SetPointCount(1);
    const auto point = writer->Points(0);
    REQUIRE(point.has_value());
    point->SetX(7);
    point->SetY(9);
    const std::vector<std::byte> expected{std::byte{0xC2}, std::byte{0x00}, std::byte{8}, std::byte{0xB0},
                                          std::byte{1},    std::byte{7},    std::byte{9}, std::byte{0}};
    CHECK(buffer == expected);
}

TEST_CASE("[0001-CA-03] a generated packet with a declared length keeps it, and its writer sets the default "
          "value") {
    static_assert(Fixed::kDeclaredLength == 6);
    static_assert(Fixed::kShape.minimumLength == 4);
    std::array<std::byte, Fixed::kDeclaredLength> buffer{};
    REQUIRE(Fixed::Writer::Create(buffer).has_value());
    CHECK(buffer == Bytes<6>({0xC3, 6, 0x0C, 0x28, 0, 0}));
}
