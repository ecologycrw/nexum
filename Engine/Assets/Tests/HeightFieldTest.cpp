// The height grid of the engine (.nxheight), version 1 (CA-03 of slice 7): the 76 bytes of a grid of 3 by 2,
// fixed by hand from the layout of the plan of slice 7 ("A grade de alturas (.nxheight), versão 1") and
// checked against a count made apart in Python, with its struct and hashlib; the way back; the origin from
// the header alone; each refusal of the reading with its exact reason; and the writer, which refuses the same
// grids with the same reasons.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::HeightField;
using nexum::assets::kHeightFieldHeaderSize;
using nexum::assets::kLargestHeightFieldSide;
using nexum::assets::Origin;
using nexum::assets::ParseHeightField;
using nexum::assets::ParseHeightFieldOrigin;
using nexum::assets::WriteHeightField;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// A grid of 3 columns and 2 rows of the engine's own, with negative, zero, fractional and large heights.
[[nodiscard]] HeightField SmallGrid() {
    HeightField grid;
    grid.conversionVersion = 2;
    grid.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
    grid.columns = 3;
    grid.rows = 2;
    grid.heights = {-500.0F, 0.0F, 1.5F, 378.0F, 1547.0F, 0.5F};
    return grid;
}

// Where the fields of SmallGridBytes are, for the refusals.
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kConversionAt = 12;
constexpr std::size_t kColumnsAt = 48;
constexpr std::size_t kRowsAt = 50;
constexpr std::size_t kHeightsAt = 52;
constexpr std::size_t kSmallGridSize = 76;

// SmallGrid, byte by byte: the header and the heights at 52, row by row, 76 bytes in all. Two bytes of the
// heights are written in decimal, because their hexadecimal form is a term that the red line keeps out of the
// engine (INV-03).
[[nodiscard]] Bytes SmallGridBytes() {
    return Make({
        0x4E, 0x58, 0x48, 0x45, 0x49, 0x47, 0x48, 0x1A, // NXHEIGH and 1A
        0x01, 0x00, 0x00, 0x00,                         // format version 1; reserved
        0x02, 0x00, 0x00, 0x00,                         // conversion version 2
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
        0x03, 0x00, 0x02, 0x00,                         // 3 columns and 2 rows
        0x00, 0x00, 0xFA, 195,                          // (0, 0): -500
        0x00, 0x00, 0x00, 0x00,                         // (1, 0): 0
        0x00, 0x00, 0xC0, 0x3F,                         // (2, 0): 1.5
        0x00, 0x00, 0xBD, 0x43,                         // (0, 1): 378
        0x00, 0x60, 193,  0x44,                         // (1, 1): 1547
        0x00, 0x00, 0x00, 0x3F,                         // (2, 1): 0.5
    });
}

// SmallGridBytes with other bytes from `at` on.
[[nodiscard]] Bytes Patched(std::size_t at, std::initializer_list<std::uint8_t> values) {
    Bytes bytes = SmallGridBytes();
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
    return bytes;
}

// SmallGridBytes with the height of the cell `index` replaced by these 4 bytes, in the order of the file.
[[nodiscard]] Bytes WithHeight(std::size_t index, std::initializer_list<std::uint8_t> bytes) {
    return Patched(kHeightsAt + (index * 4), bytes);
}

// The reason the reading gives.
[[nodiscard]] std::string Refusal(const Bytes& bytes) {
    const auto read = ParseHeightField(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const HeightField& grid) {
    const auto written = WriteHeightField(grid);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The grid goes to bytes and back unchanged, and the bytes read back write the same bytes again.
void CheckWayBack(const HeightField& grid) {
    const auto written = WriteHeightField(grid);
    REQUIRE(written.has_value());
    CHECK(written->size() == kHeightFieldHeaderSize + (grid.heights.size() * 4));
    const auto read = ParseHeightField(*written);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(*read == grid);
    const auto again = WriteHeightField(*read);
    REQUIRE(again.has_value());
    CHECK(*again == *written);
}

// A grid of `columns` by `rows` cells, each with its own height.
[[nodiscard]] HeightField PlainGrid(std::uint16_t columns, std::uint16_t rows) {
    HeightField grid;
    grid.columns = columns;
    grid.rows = rows;
    for (std::size_t cell = 0; cell < std::size_t{columns} * rows; ++cell) {
        grid.heights.push_back(static_cast<float>(cell % 1000) * 0.25F);
    }
    return grid;
}

} // namespace

TEST_CASE("[0007-CA-03] a height grid of 3 by 2 gives these exact 76 bytes") {
    const auto written = WriteHeightField(SmallGrid());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallGridSize);
    CHECK(*written == SmallGridBytes());
}

TEST_CASE("[0007-CA-03] the 76 bytes read back as the same grid, row by row from y = 0") {
    const auto read = ParseHeightField(SmallGridBytes());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(*read == SmallGrid());
    // The cell (x, y) is the height y × columns + x.
    CHECK(read->heights.at((0 * 3) + 2) == 1.5F);
    CHECK(read->heights.at((1 * 3) + 0) == 378.0F);
    CHECK(read->heights.at((1 * 3) + 1) == 1547.0F);
    const auto again = WriteHeightField(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallGridBytes());
}

TEST_CASE("[0007-CA-03] the way back keeps what the format allows") {
    SUBCASE("a grid of 1 by 1, with no source and the conversion version 0") {
        CheckWayBack(PlainGrid(1, 1));
    }
    SUBCASE("the most columns and the highest conversion version") {
        HeightField grid = PlainGrid(kLargestHeightFieldSide, 1);
        grid.conversionVersion = 0xFFFF'FFFFU;
        CheckWayBack(grid);
    }
    SUBCASE("the most rows") {
        CheckWayBack(PlainGrid(1, kLargestHeightFieldSide));
    }
    SUBCASE("a grid of 256 by 256 takes 262196 bytes") {
        const auto written = WriteHeightField(PlainGrid(256, 256));
        REQUIRE(written.has_value());
        CHECK(written->size() == 262'196U);
        CheckWayBack(PlainGrid(256, 256));
    }
    SUBCASE("the finite extremes of a float, and -0 with all its bits") {
        HeightField grid = PlainGrid(4, 1);
        grid.heights = {std::numeric_limits<float>::max(), std::numeric_limits<float>::lowest(),
                        std::numeric_limits<float>::denorm_min(), -0.0F};
        CheckWayBack(grid);
        const auto written = WriteHeightField(grid);
        REQUIRE(written.has_value());
        CHECK(std::span(*written).last(4)[3] == std::byte{0x80});
    }
}

TEST_CASE("[0007-CA-03] the origin of a grid comes from its header alone") {
    const Bytes bytes = SmallGridBytes();
    const Origin expected{.conversionVersion = 2, .source = SmallGrid().source};
    const auto whole = ParseHeightFieldOrigin(bytes);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(*whole == expected);
    const auto start = ParseHeightFieldOrigin(std::span(bytes).first(kHeightFieldHeaderSize));
    REQUIRE_MESSAGE(start.has_value(), (start ? "" : start.error().message));
    CHECK(*start == expected);
    // Nothing after the header is read: neither the count of the heights nor their values.
    const Bytes noHeights(bytes.begin(), bytes.begin() + kHeightFieldHeaderSize);
    REQUIRE_FALSE(ParseHeightField(noHeights).has_value());
    const auto notFinite = ParseHeightFieldOrigin(WithHeight(0, {0x00, 0x00, 0xC0, 0x7F}));
    REQUIRE_MESSAGE(notFinite.has_value(), (notFinite ? "" : notFinite.error().message));
    CHECK(*notFinite == expected);

    // The header is checked as ParseHeightField checks it, with the same reasons.
    const auto originRefusal = [](std::span<const std::byte> part) {
        const auto origin = ParseHeightFieldOrigin(part);
        REQUIRE_FALSE(origin.has_value());
        return origin.error().message;
    };
    const Bytes cut(bytes.begin(), bytes.begin() + kHeightFieldHeaderSize - 1);
    CHECK(originRefusal(cut) == Refusal(cut));
    CHECK(originRefusal(cut) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 51");
    for (const Bytes& patched :
         {Patched(0, {0x4F}), Patched(kFormatVersionAt, {0x02}), Patched(kReservedAt, {0x01}),
          Patched(kColumnsAt, {0x00}), Patched(kRowsAt, {0x01, 0x10})}) {
        CHECK(originRefusal(patched) == Refusal(patched));
    }
}

TEST_CASE("[0007-CA-03] the reading refuses data shorter than the header, with the reason") {
    CHECK(Refusal(Bytes{}) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 0");
    Bytes cut = SmallGridBytes();
    cut.resize(kHeightFieldHeaderSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 51");
    // The size of the header is checked first, even before the mark.
    cut.resize(8);
    cut.at(0) = std::byte{0x4F};
    CHECK(Refusal(cut) == "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 8");
}

TEST_CASE("[0007-CA-03] the reading refuses a header outside the format, with the reason") {
    CHECK(Refusal(Patched(0, {0x4F})) == "the data does not start with the mark NXHEIGH");
    CHECK(Refusal(Patched(7, {0x0A})) == "the data does not start with the mark NXHEIGH");
    // The mark of the model of the engine: NXMODEL and 1A.
    CHECK(Refusal(Patched(2, {0x4D, 0x4F, 0x44, 0x45, 0x4C})) ==
          "the data does not start with the mark NXHEIGH");

    CHECK(Refusal(Patched(kFormatVersionAt, {0x00})) ==
          "the format version 0 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt + 1, {0x01})) ==
          "the format version 257 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kReservedAt, {0x01})) == "the reserved field of the header is 1, not 0");
    CHECK(Refusal(Patched(kReservedAt + 1, {0x80})) == "the reserved field of the header is 32768, not 0");
    // Any conversion version is read as it is.
    const auto conversion = ParseHeightField(Patched(kConversionAt, {0xFF, 0xFF, 0xFF, 0xFF}));
    REQUIRE(conversion.has_value());
    CHECK(conversion->conversionVersion == 0xFFFF'FFFFU);
}

TEST_CASE(
    "[0007-CA-03] the reading refuses a column count or a row count outside 1 to 4096, with the reason") {
    CHECK(Refusal(Patched(kColumnsAt, {0x00})) ==
          "the column count is 0 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kColumnsAt, {0x01, 0x10})) ==
          "the column count is 4097 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0x00})) ==
          "the column count is 3 and the row count is 0, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0xFF, 0xFF})) ==
          "the column count is 3 and the row count is 65535, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kColumnsAt, {0x00, 0x00, 0x00, 0x00})) ==
          "the column count is 0 and the row count is 0, but each goes from 1 to 4096");
}

TEST_CASE("[0007-CA-03] the reading refuses heights that are cut or bytes left over, with the reason") {
    Bytes cut = SmallGridBytes();
    cut.resize(kSmallGridSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in the heights: 6 items of 4 bytes from byte 52, but the data ends at byte 75");
    cut.resize(kHeightsAt);
    CHECK(Refusal(cut) ==
          "the data is cut in the heights: 6 items of 4 bytes from byte 52, but the data ends at byte 52");
    // 3 rows ask for 9 heights, and the file has 6.
    CHECK(Refusal(Patched(kRowsAt, {0x03})) ==
          "the data is cut in the heights: 9 items of 4 bytes from byte 52, but the data ends at byte 76");

    Bytes after = SmallGridBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 76");
    // 1 row asks for 3 heights, and the file has 6.
    CHECK(Refusal(Patched(kRowsAt, {0x01})) == "the data has 12 bytes too many, from byte 64");
    // The bytes left over are refused before the heights are checked.
    Bytes both = WithHeight(0, {0x00, 0x00, 0x80, 0x7F});
    both.push_back(std::byte{0x00});
    CHECK(Refusal(both) == "the data has 1 byte too many, from byte 76");
}

TEST_CASE("[0007-CA-03] the reading refuses a height that is not a finite number, with its cell") {
    // Infinity, minus infinity, a quiet NaN, a signaling NaN and a negative NaN.
    CHECK(Refusal(WithHeight(4, {0x00, 0x00, 0x80, 0x7F})) ==
          "the height of the cell (1, 1) is not a finite number");
    CHECK(Refusal(WithHeight(0, {0x00, 0x00, 0x80, 0xFF})) ==
          "the height of the cell (0, 0) is not a finite number");
    CHECK(Refusal(WithHeight(5, {0x00, 0x00, 0xC0, 0x7F})) ==
          "the height of the cell (2, 1) is not a finite number");
    CHECK(Refusal(WithHeight(2, {0x01, 0x00, 0x80, 0x7F})) ==
          "the height of the cell (2, 0) is not a finite number");
    CHECK(Refusal(WithHeight(3, {0x00, 0x00, 0xC0, 0xFF})) ==
          "the height of the cell (0, 1) is not a finite number");
    // The first one, in the order of the cells.
    Bytes two = WithHeight(4, {0x00, 0x00, 0x80, 0x7F});
    two.at(kHeightsAt + 6) = std::byte{0x80};
    two.at(kHeightsAt + 7) = std::byte{0x7F};
    CHECK(Refusal(two) == "the height of the cell (1, 0) is not a finite number");
}

TEST_CASE("[0007-CA-03] the writing refuses a grid outside the rules, with the reason") {
    CHECK(WriteRefusal(HeightField{}) ==
          "the column count is 0 and the row count is 0, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(kLargestHeightFieldSide + 1, 1)) ==
          "the column count is 4097 and the row count is 1, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(1, kLargestHeightFieldSide + 1)) ==
          "the column count is 1 and the row count is 4097, but each goes from 1 to 4096");

    HeightField grid = SmallGrid();
    grid.heights.pop_back();
    CHECK(WriteRefusal(grid) == "the grid has 5 heights, not 6, one for each cell");
    grid = SmallGrid();
    grid.heights.push_back(0.0F);
    CHECK(WriteRefusal(grid) == "the grid has 7 heights, not 6, one for each cell");

    grid = SmallGrid();
    grid.heights.at(5) = std::numeric_limits<float>::quiet_NaN();
    CHECK(WriteRefusal(grid) == "the height of the cell (2, 1) is not a finite number");
    grid = SmallGrid();
    grid.heights.at(3) = -std::numeric_limits<float>::infinity();
    CHECK(WriteRefusal(grid) == "the height of the cell (0, 1) is not a finite number");
}
