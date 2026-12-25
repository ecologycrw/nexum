// The cell grid of the engine (.nxcells), version 1 (CA-05 of slice 8): the 58 bytes of a grid of 3 by 2,
// fixed by hand from the layout of the plan of slice 8 ("A grade de células (.nxcells), versão 1") and
// checked against a count made apart in Python, with its struct and hashlib; the way back; the origin from
// the header alone; each refusal of the reading with its exact reason; and the writer, which refuses the same
// grids with the same reasons.
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::CellField;
using nexum::assets::kCellFieldHeaderSize;
using nexum::assets::kLargestCellFieldSide;
using nexum::assets::Origin;
using nexum::assets::ParseCellField;
using nexum::assets::ParseCellFieldOrigin;
using nexum::assets::WriteCellField;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// A grid of 3 columns and 2 rows of the engine's own.
[[nodiscard]] CellField SmallGrid() {
    CellField grid;
    grid.conversionVersion = 2;
    grid.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
    grid.columns = 3;
    grid.rows = 2;
    grid.cells = {0, 1, 4, 5, 32, 127};
    return grid;
}

// Where the fields of SmallGridBytes are, for the refusals.
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kConversionAt = 12;
constexpr std::size_t kColumnsAt = 48;
constexpr std::size_t kRowsAt = 50;
constexpr std::size_t kCellsAt = 52;
constexpr std::size_t kSmallGridSize = 58;

// SmallGrid, byte by byte: the header and the cells at 52, row by row, 58 bytes in all.
[[nodiscard]] Bytes SmallGridBytes() {
    return Make({
        0x4E, 0x58, 0x43, 0x45, 0x4C, 0x4C, 0x53, 0x1A, // NXCELLS and 1A
        0x01, 0x00, 0x00, 0x00,                         // format version 1; reserved
        0x02, 0x00, 0x00, 0x00,                         // conversion version 2
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
        0x03, 0x00, 0x02, 0x00,                         // 3 columns and 2 rows
        0x00, 0x01, 0x04,                               // y = 0
        0x05, 0x20, 0x7F,                               // y = 1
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

// The reason the reading gives.
[[nodiscard]] std::string Refusal(const Bytes& bytes) {
    const auto read = ParseCellField(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const CellField& grid) {
    const auto written = WriteCellField(grid);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The grid goes to bytes and back unchanged, and the bytes read back write the same bytes again. The grids
// are compared outside the CHECK, so a failure does not print every cell of a large one.
void CheckWayBack(const CellField& grid) {
    const auto written = WriteCellField(grid);
    REQUIRE(written.has_value());
    CHECK(written->size() == kCellFieldHeaderSize + grid.cells.size());
    const auto read = ParseCellField(*written);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    const bool sameGrid = *read == grid;
    CHECK(sameGrid);
    const auto again = WriteCellField(*read);
    REQUIRE(again.has_value());
    const bool sameBytes = *again == *written;
    CHECK(sameBytes);
}

// A grid of `columns` by `rows` cells, whose values go through every number from 0 to 255.
[[nodiscard]] CellField PlainGrid(std::uint16_t columns, std::uint16_t rows) {
    CellField grid;
    grid.columns = columns;
    grid.rows = rows;
    for (std::size_t cell = 0; cell < std::size_t{columns} * rows; ++cell) {
        grid.cells.push_back(static_cast<std::uint8_t>(cell % 256));
    }
    return grid;
}

} // namespace

TEST_CASE("[0008-CA-05] a cell grid of 3 by 2 gives these exact 58 bytes") {
    const auto written = WriteCellField(SmallGrid());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallGridSize);
    CHECK(*written == SmallGridBytes());
}

TEST_CASE("[0008-CA-05] the 58 bytes read back as the same grid, row by row from y = 0") {
    const auto read = ParseCellField(SmallGridBytes());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(*read == SmallGrid());
    // The cell (x, y) is the value y × columns + x.
    CHECK(read->cells.at((0 * 3) + 2) == 4);
    CHECK(read->cells.at((1 * 3) + 0) == 5);
    CHECK(read->cells.at((1 * 3) + 1) == 32);
    const auto again = WriteCellField(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallGridBytes());
}

TEST_CASE("[0008-CA-05] the way back of a cell grid keeps what the format allows") {
    SUBCASE("a grid of 1 by 1, with no source and the conversion version 0") {
        CheckWayBack(PlainGrid(1, 1));
    }
    SUBCASE("the most columns and the highest conversion version") {
        CellField grid = PlainGrid(kLargestCellFieldSide, 1);
        grid.conversionVersion = 0xFFFF'FFFFU;
        CheckWayBack(grid);
    }
    SUBCASE("the most rows") {
        CheckWayBack(PlainGrid(1, kLargestCellFieldSide));
    }
    SUBCASE("every number from 0 to 255 is a value of a cell") {
        CheckWayBack(PlainGrid(16, 16));
    }
    SUBCASE("a grid of 300 by 200 takes one byte for each cell after the header") {
        const auto written = WriteCellField(PlainGrid(300, 200));
        REQUIRE(written.has_value());
        CHECK(written->size() == 60'052U);
        CheckWayBack(PlainGrid(300, 200));
    }
}

TEST_CASE("[0008-CA-05] the origin of a cell grid comes from its header alone") {
    const Bytes bytes = SmallGridBytes();
    const Origin expected{.conversionVersion = 2, .source = SmallGrid().source};
    const auto whole = ParseCellFieldOrigin(bytes);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(*whole == expected);
    // Nothing after the header is read: the header without its cells still gives the origin.
    const Bytes noCells(bytes.begin(), bytes.begin() + kCellFieldHeaderSize);
    REQUIRE_FALSE(ParseCellField(noCells).has_value());
    const auto start = ParseCellFieldOrigin(noCells);
    REQUIRE_MESSAGE(start.has_value(), (start ? "" : start.error().message));
    CHECK(*start == expected);

    // The header is checked as ParseCellField checks it, with the same reasons.
    const auto originRefusal = [](std::span<const std::byte> part) {
        const auto origin = ParseCellFieldOrigin(part);
        REQUIRE_FALSE(origin.has_value());
        return origin.error().message;
    };
    const Bytes cut(bytes.begin(), bytes.begin() + kCellFieldHeaderSize - 1);
    CHECK(originRefusal(cut) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 51");
    CHECK(originRefusal(Patched(0, {0x4F})) == "the data does not start with the mark NXCELLS");
    CHECK(originRefusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(originRefusal(Patched(kReservedAt, {0x01})) == "the reserved field of the header is 1, not 0");
    CHECK(originRefusal(Patched(kColumnsAt, {0x00})) ==
          "the column count is 0 and the row count is 2, but each goes from 1 to 4096");
    CHECK(originRefusal(Patched(kRowsAt, {0x01, 0x10})) ==
          "the column count is 3 and the row count is 4097, but each goes from 1 to 4096");
}

TEST_CASE("[0008-CA-05] the reading refuses a cell grid shorter than the header, with the reason") {
    CHECK(Refusal(Bytes{}) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 0");
    Bytes cut = SmallGridBytes();
    cut.resize(kCellFieldHeaderSize - 1);
    CHECK(Refusal(cut) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 51");
    // The size of the header is checked first, even before the mark.
    cut.resize(8);
    cut.at(0) = std::byte{0x4F};
    CHECK(Refusal(cut) == "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 8");
}

TEST_CASE("[0008-CA-05] the reading refuses a cell grid with a header outside the format, with the reason") {
    CHECK(Refusal(Patched(0, {0x4F})) == "the data does not start with the mark NXCELLS");
    CHECK(Refusal(Patched(7, {0x0A})) == "the data does not start with the mark NXCELLS");
    // The mark of the height grid, whose header has the same size: NXHEIGH and 1A.
    CHECK(Refusal(Patched(2, {0x48, 0x45, 0x49, 0x47, 0x48})) ==
          "the data does not start with the mark NXCELLS");

    CHECK(Refusal(Patched(kFormatVersionAt, {0x00})) ==
          "the format version 0 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt + 1, {0x01})) ==
          "the format version 257 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kReservedAt, {0x01})) == "the reserved field of the header is 1, not 0");
    CHECK(Refusal(Patched(kReservedAt + 1, {0x80})) == "the reserved field of the header is 32768, not 0");
    // Any conversion version is read as it is.
    const auto conversion = ParseCellField(Patched(kConversionAt, {0xFF, 0xFF, 0xFF, 0xFF}));
    REQUIRE(conversion.has_value());
    CHECK(conversion->conversionVersion == 0xFFFF'FFFFU);
}

TEST_CASE("[0008-CA-05] the reading refuses a cell grid with a side outside 1 to 4096, with the reason") {
    CHECK(Refusal(Patched(kColumnsAt, {0x00})) ==
          "the column count is 0 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kColumnsAt, {0x01, 0x10})) ==
          "the column count is 4097 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0x00})) ==
          "the column count is 3 and the row count is 0, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0xFF, 0xFF})) ==
          "the column count is 3 and the row count is 65535, but each goes from 1 to 4096");
}

TEST_CASE("[0008-CA-05] the reading refuses cells that are cut or bytes left over, with the reason") {
    Bytes cut = SmallGridBytes();
    cut.resize(kSmallGridSize - 1);
    CHECK(Refusal(cut) == "the data is cut in the cells: 6 bytes from byte 52, but the data ends at byte 57");
    cut.resize(kCellsAt);
    CHECK(Refusal(cut) == "the data is cut in the cells: 6 bytes from byte 52, but the data ends at byte 52");
    // 3 rows ask for 9 cells, and the file has 6.
    CHECK(Refusal(Patched(kRowsAt, {0x03})) ==
          "the data is cut in the cells: 9 bytes from byte 52, but the data ends at byte 58");

    Bytes after = SmallGridBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 58");
    // 1 row asks for 3 cells, and the file has 6.
    CHECK(Refusal(Patched(kRowsAt, {0x01})) == "the data has 3 bytes too many, from byte 55");
}

TEST_CASE("[0008-CA-05] the writing refuses a cell grid outside the rules, with the reason") {
    CHECK(WriteRefusal(CellField{}) ==
          "the column count is 0 and the row count is 0, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(kLargestCellFieldSide + 1, 1)) ==
          "the column count is 4097 and the row count is 1, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(1, kLargestCellFieldSide + 1)) ==
          "the column count is 1 and the row count is 4097, but each goes from 1 to 4096");

    CellField grid = SmallGrid();
    grid.cells.pop_back();
    CHECK(WriteRefusal(grid) == "the grid has 5 values, not 6, one for each cell");
    grid = SmallGrid();
    grid.cells.push_back(0);
    CHECK(WriteRefusal(grid) == "the grid has 7 values, not 6, one for each cell");
}
