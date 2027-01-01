// The tile grid of the engine (.nxtiles), version 1 (CA-11 of slice 10): the 70 bytes of a grid of 3 by 2,
// fixed by hand from the layout of ADR 0058 and checked against a count made apart in Python, with its struct
// and hashlib; the way back; the origin from the header alone; each refusal of the reading with its exact
// reason, the file cut at every byte among them; and the writer, which refuses the same grids.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using nexum::assets::kLargestTileFieldSide;
using nexum::assets::kNoUpperTile;
using nexum::assets::kTileFieldHeaderSize;
using nexum::assets::Origin;
using nexum::assets::ParseTileField;
using nexum::assets::ParseTileFieldOrigin;
using nexum::assets::TileField;
using nexum::assets::WriteTileField;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// A grid of 3 columns and 2 rows of the engine's own. No value of a part is in the same cell of another, so a
// part read or written in the place of another one is seen.
[[nodiscard]] TileField SmallGrid() {
    TileField grid;
    grid.conversionVersion = 3;
    grid.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("abc"))));
    grid.columns = 3;
    grid.rows = 2;
    grid.lower = {0, 1, 5, 7, 17, 254};
    grid.upper = {kNoUpperTile, 2, kNoUpperTile, 5, 9, 0};
    grid.blend = {51, 128, 1, 255, 0, 64};
    return grid;
}

// Where the fields of SmallGridBytes are, for the refusals.
constexpr std::size_t kFormatVersionAt = 8;
constexpr std::size_t kReservedAt = 10;
constexpr std::size_t kConversionAt = 12;
constexpr std::size_t kColumnsAt = 48;
constexpr std::size_t kRowsAt = 50;
constexpr std::size_t kSmallGridSize = 70;

// SmallGrid, byte by byte: the header, the lower layer at 52, the upper layer at 58 and the blend at 64, each
// one row by row, 70 bytes in all.
[[nodiscard]] Bytes SmallGridBytes() {
    return Make({
        0x4E, 0x58, 0x54, 0x49, 0x4C, 0x45, 0x53, 0x1A, // NXTILES and 1A
        0x01, 0x00, 0x00, 0x00,                         // format version 1; reserved
        0x03, 0x00, 0x00, 0x00,                         // conversion version 3
        0xBA, 0x78, 0x16, 0xBF, 0x8F, 0x01, 0xCF, 0xEA, // the SHA-256 of "abc" (FIPS 180-4)
        0x41, 0x41, 0x40, 0xDE, 0x5D, 0xAE, 0x22, 0x23, //
        0xB0, 0x03, 0x61, 0xA3, 0x96, 0x17, 0x7A, 0x9C, //
        0xB4, 0x10, 0xFF, 0x61, 0xF2, 0x00, 0x15, 0xAD, //
        0x03, 0x00, 0x02, 0x00,                         // 3 columns and 2 rows
        0x00, 0x01, 0x05,                               // the lower layer, y = 0
        0x07, 0x11, 0xFE,                               // y = 1
        0xFF, 0x02, 0xFF,                               // the upper layer, y = 0
        0x05, 0x09, 0x00,                               // y = 1
        0x33, 0x80, 0x01,                               // the blend, y = 0
        0xFF, 0x00, 0x40,                               // y = 1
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
[[nodiscard]] std::string Refusal(std::span<const std::byte> bytes) {
    const auto read = ParseTileField(bytes);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The reason the reading of the origin gives.
[[nodiscard]] std::string OriginRefusal(std::span<const std::byte> bytes) {
    const auto origin = ParseTileFieldOrigin(bytes);
    REQUIRE_FALSE(origin.has_value());
    return origin.error().message;
}

// The reason the writing gives.
[[nodiscard]] std::string WriteRefusal(const TileField& grid) {
    const auto written = WriteTileField(grid);
    REQUIRE_FALSE(written.has_value());
    return written.error().message;
}

// The grid goes to bytes and back unchanged, and the bytes read back write the same bytes again. The grids
// are compared outside the CHECK, so a failure does not print every cell of a large one.
void CheckWayBack(const TileField& grid) {
    const auto written = WriteTileField(grid);
    REQUIRE(written.has_value());
    CHECK(written->size() == kTileFieldHeaderSize + (3 * std::size_t{grid.columns} * grid.rows));
    const auto read = ParseTileField(*written);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    const bool sameGrid = *read == grid;
    CHECK(sameGrid);
    const auto again = WriteTileField(*read);
    REQUIRE(again.has_value());
    const bool sameBytes = *again == *written;
    CHECK(sameBytes);
}

// A grid of `columns` by `rows` cells. The values of each part go through every number from 0 to 255, each
// part from another start.
[[nodiscard]] TileField PlainGrid(std::uint16_t columns, std::uint16_t rows) {
    TileField grid;
    grid.columns = columns;
    grid.rows = rows;
    for (std::size_t cell = 0; cell < std::size_t{columns} * rows; ++cell) {
        grid.lower.push_back(static_cast<std::uint8_t>(cell % 256));
        grid.upper.push_back(static_cast<std::uint8_t>((cell + 85) % 256));
        grid.blend.push_back(static_cast<std::uint8_t>((cell + 170) % 256));
    }
    return grid;
}

} // namespace

TEST_CASE("[0010-CA-11] a tile grid of 3 by 2 gives these exact 70 bytes") {
    const auto written = WriteTileField(SmallGrid());
    REQUIRE(written.has_value());
    CHECK(written->size() == kSmallGridSize);
    CHECK(*written == SmallGridBytes());
}

TEST_CASE("[0010-CA-11] the 70 bytes read back as the same tile grid, each part row by row from y = 0") {
    const auto read = ParseTileField(SmallGridBytes());
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(*read == SmallGrid());
    // The cell (x, y) of each part is the value y × columns + x.
    CHECK(read->lower.at((0 * 3) + 2) == 5);
    CHECK(read->lower.at((1 * 3) + 0) == 7);
    CHECK(read->upper.at((0 * 3) + 2) == kNoUpperTile);
    CHECK(read->upper.at((1 * 3) + 1) == 9);
    CHECK(read->blend.at((0 * 3) + 1) == 128);
    CHECK(read->blend.at((1 * 3) + 0) == 255);
    const auto again = WriteTileField(*read);
    REQUIRE(again.has_value());
    CHECK(*again == SmallGridBytes());
}

TEST_CASE("[0010-CA-11] the way back of a tile grid keeps what the format allows") {
    SUBCASE("a grid of 1 by 1, with no source and the conversion version 0") {
        CheckWayBack(PlainGrid(1, 1));
    }
    SUBCASE("the most columns and the highest conversion version") {
        TileField grid = PlainGrid(kLargestTileFieldSide, 1);
        grid.conversionVersion = 0xFFFF'FFFFU;
        CheckWayBack(grid);
    }
    SUBCASE("the most rows") {
        CheckWayBack(PlainGrid(1, kLargestTileFieldSide));
    }
    SUBCASE("every number from 0 to 255 is a value of each part, 255 in the lower layer included") {
        CheckWayBack(PlainGrid(16, 16));
    }
    SUBCASE("a grid of 300 by 200 takes three bytes for each cell after the header") {
        const auto written = WriteTileField(PlainGrid(300, 200));
        REQUIRE(written.has_value());
        CHECK(written->size() == 180'052U);
        CheckWayBack(PlainGrid(300, 200));
    }
}

TEST_CASE("[0010-CA-11] each byte of a tile grid is a part of what it says: any other one gives another grid "
          "or a refusal") {
    const Bytes bytes = SmallGridBytes();
    const TileField grid = SmallGrid();
    std::size_t otherGrids = 0;
    for (std::size_t at = 0; at < bytes.size(); ++at) {
        CAPTURE(at);
        Bytes changed = bytes;
        changed[at] ^= std::byte{0x01};
        const auto read = ParseTileField(changed);
        if (read) {
            ++otherGrids;
            CHECK_FALSE(*read == grid);
            const auto written = WriteTileField(*read);
            REQUIRE(written.has_value());
            CHECK(*written == changed);
        }
    }
    // The conversion version, the SHA-256 and the three parts take any value. The other 16 bytes do not.
    CHECK(otherGrids == 4 + 32 + 18);
}

TEST_CASE("[0010-CA-11] the origin of a tile grid comes from its header alone") {
    const Bytes bytes = SmallGridBytes();
    const Origin expected{.conversionVersion = 3, .source = SmallGrid().source};
    const auto whole = ParseTileFieldOrigin(bytes);
    REQUIRE_MESSAGE(whole.has_value(), (whole ? "" : whole.error().message));
    CHECK(*whole == expected);
    // Nothing after the header is read: the header without its layers still gives the origin.
    const Bytes noLayers(bytes.begin(), bytes.begin() + kTileFieldHeaderSize);
    REQUIRE_FALSE(ParseTileField(noLayers).has_value());
    const auto start = ParseTileFieldOrigin(noLayers);
    REQUIRE_MESSAGE(start.has_value(), (start ? "" : start.error().message));
    CHECK(*start == expected);

    // The header is checked as ParseTileField checks it, with the same reasons.
    CHECK(OriginRefusal(std::span(bytes).first(kTileFieldHeaderSize - 1)) ==
          "the data is cut in the header: 52 bytes from byte 0, but the data ends at byte 51");
    CHECK(OriginRefusal(Patched(0, {0x4F})) == "the data does not start with the mark NXTILES");
    CHECK(OriginRefusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(OriginRefusal(Patched(kReservedAt, {0x01})) == "the reserved field of the header is 1, not 0");
    CHECK(OriginRefusal(Patched(kColumnsAt, {0x00})) ==
          "the column count is 0 and the row count is 2, but each goes from 1 to 4096");
    CHECK(OriginRefusal(Patched(kRowsAt, {0x01, 0x10})) ==
          "the column count is 3 and the row count is 4097, but each goes from 1 to 4096");
}

TEST_CASE("[0010-CA-11] the reading refuses a tile grid with a header outside the format, with the reason") {
    CHECK(Refusal(Patched(0, {0x4F})) == "the data does not start with the mark NXTILES");
    CHECK(Refusal(Patched(7, {0x0A})) == "the data does not start with the mark NXTILES");
    // The marks of the other two grids, whose headers have the same size: NXHEIGH and NXCELLS.
    CHECK(Refusal(Patched(2, {0x48, 0x45, 0x49, 0x47, 0x48})) ==
          "the data does not start with the mark NXTILES");
    CHECK(Refusal(Patched(2, {0x43, 0x45, 0x4C, 0x4C, 0x53})) ==
          "the data does not start with the mark NXTILES");

    CHECK(Refusal(Patched(kFormatVersionAt, {0x00})) ==
          "the format version 0 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt, {0x02})) ==
          "the format version 2 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kFormatVersionAt + 1, {0x01})) ==
          "the format version 257 is unknown: this Nexum reads the version 1");
    CHECK(Refusal(Patched(kReservedAt, {0x01})) == "the reserved field of the header is 1, not 0");
    CHECK(Refusal(Patched(kReservedAt + 1, {0x80})) == "the reserved field of the header is 32768, not 0");
    // Any conversion version is read as it is.
    const auto conversion = ParseTileField(Patched(kConversionAt, {0xFF, 0xFF, 0xFF, 0xFF}));
    REQUIRE(conversion.has_value());
    CHECK(conversion->conversionVersion == 0xFFFF'FFFFU);
}

TEST_CASE("[0010-CA-11] the reading refuses a tile grid with a side outside 1 to 4096, with the reason") {
    CHECK(Refusal(Patched(kColumnsAt, {0x00})) ==
          "the column count is 0 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kColumnsAt, {0x01, 0x10})) ==
          "the column count is 4097 and the row count is 2, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0x00})) ==
          "the column count is 3 and the row count is 0, but each goes from 1 to 4096");
    CHECK(Refusal(Patched(kRowsAt, {0xFF, 0xFF})) ==
          "the column count is 3 and the row count is 65535, but each goes from 1 to 4096");
}

TEST_CASE("[0010-CA-11] the reading refuses a tile grid cut at any byte, with the part that is cut") {
    struct Part {
        std::size_t at;
        std::size_t size;
        std::string_view name;
    };
    constexpr std::array kParts{
        Part{.at = 0, .size = 52, .name = "the header"},
        Part{.at = 52, .size = 6, .name = "the lower layer"},
        Part{.at = 58, .size = 6, .name = "the upper layer"},
        Part{.at = 64, .size = 6, .name = "the blend"},
    };
    const Bytes bytes = SmallGridBytes();
    std::size_t cuts = 0;
    for (const Part& part : kParts) {
        for (std::size_t end = part.at; end < part.at + part.size; ++end) {
            CAPTURE(end);
            ++cuts;
            CHECK(Refusal(std::span(bytes).first(end)) ==
                  "the data is cut in " + std::string(part.name) + ": " + std::to_string(part.size) +
                      " bytes from byte " + std::to_string(part.at) + ", but the data ends at byte " +
                      std::to_string(end));
        }
    }
    CHECK(cuts == kSmallGridSize);
    CHECK(ParseTileField(bytes).has_value());
}

TEST_CASE("[0010-CA-11] the reading refuses layers of another size and bytes left over, with the reason") {
    // The file has 18 bytes after the header. 7 columns ask for 14 in each part, 4 columns for 8 and 3 rows
    // for 9.
    CHECK(Refusal(Patched(kColumnsAt, {0x07})) ==
          "the data is cut in the upper layer: 14 bytes from byte 66, but the data ends at byte 70");
    CHECK(Refusal(Patched(kColumnsAt, {0x04})) ==
          "the data is cut in the blend: 8 bytes from byte 68, but the data ends at byte 70");
    CHECK(Refusal(Patched(kRowsAt, {0x03})) ==
          "the data is cut in the blend: 9 bytes from byte 70, but the data ends at byte 70");

    Bytes after = SmallGridBytes();
    after.push_back(std::byte{0x00});
    CHECK(Refusal(after) == "the data has 1 byte too many, from byte 70");
    // 1 row asks for 3 bytes in each part, 9 in all.
    CHECK(Refusal(Patched(kRowsAt, {0x01})) == "the data has 9 bytes too many, from byte 61");
}

TEST_CASE("[0010-CA-11] the writing refuses a tile grid outside the rules, with the reason") {
    CHECK(WriteRefusal(TileField{}) ==
          "the column count is 0 and the row count is 0, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(kLargestTileFieldSide + 1, 1)) ==
          "the column count is 4097 and the row count is 1, but each goes from 1 to 4096");
    CHECK(WriteRefusal(PlainGrid(1, kLargestTileFieldSide + 1)) ==
          "the column count is 1 and the row count is 4097, but each goes from 1 to 4096");

    struct Part {
        std::vector<std::uint8_t> TileField::* values;
        std::string_view name;
    };
    constexpr std::array kParts{
        Part{.values = &TileField::lower, .name = "the lower layer"},
        Part{.values = &TileField::upper, .name = "the upper layer"},
        Part{.values = &TileField::blend, .name = "the blend"},
    };
    for (const Part& part : kParts) {
        CAPTURE(part.name);
        TileField grid = SmallGrid();
        (grid.*part.values).pop_back();
        CHECK(WriteRefusal(grid) == std::string(part.name) + " has 5 values, not 6, one for each cell");
        grid = SmallGrid();
        (grid.*part.values).push_back(0);
        CHECK(WriteRefusal(grid) == std::string(part.name) + " has 7 values, not 6, one for each cell");
    }
    // A value taken from one part and given to another keeps the size of the file, and is refused too.
    TileField moved = SmallGrid();
    moved.lower.push_back(moved.upper.back());
    moved.upper.pop_back();
    CHECK(WriteRefusal(moved) == "the lower layer has 7 values, not 6, one for each cell");
}
