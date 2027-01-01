// The conversion of the attributes of a map (CA-08 of slice 8, the plan of slice 8, "Os atributos no
// muimport"): the attributes that the reading gives become the cell grid of the engine, of 256 × 256, with
// the conversion version of the importer and the SHA-256 of the whole file, and the grid written in the cache
// is read again the same. The converted file counts the bytes of each cell of the original file and the cells
// that the client and the server of MU let be walked on, its messages are the warnings of the reading in the
// folder of the file, and a refused reading is a failure. The files are the two synthetic files of the
// knowledge center, also with cells where the two rules do not agree (KnowledgeCenterAttributes.hpp).
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterAttributes.hpp"
#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertAttributeFile;
using muimport::convert::ConvertAttributes;
using muimport::convert::ConvertedFile;
using muimport::convert::kConversionVersion;
using muimport::formats::ReadAttributeFile;
using muimport::formats::SourceAttributes;
using muimport::tests::EncryptedAttributes;
using muimport::tests::kAttributeCells;
using muimport::tests::kAttributesStart;
using muimport::tests::kClientWalksOfEachRule;
using muimport::tests::kServerWalksOfEachRule;
using muimport::tests::kVectorWalks;
using muimport::tests::Lines;
using muimport::tests::PlainAttributesOfEachRule;
using muimport::tests::PlainVectorAttributes;
using muimport::tests::VectorAttribute;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::assets::CellField;
using nexum::core::Sha256Of;

// The bytes of a grid of 256 × 256: the header of 52 bytes and 1 for each cell.
constexpr std::size_t kGridFileSize = 65'588;

[[nodiscard]] ConvertedFile Converted(const Bytes& file, std::uint32_t folderNumber) {
    return ConvertAttributeFile(file, {.folder = folderNumber, .file = folderNumber}, Sha256Of(file));
}

// The grid that a converted file keeps, read again from its bytes, which have a single way to be written.
[[nodiscard]] CellField GridOf(const ConvertedFile& converted) {
    REQUIRE(converted.outcome == CacheOutcome::Converted);
    REQUIRE(converted.resultKind == CacheResultKind::CellField);
    CHECK(converted.result.size() == kGridFileSize);
    auto grid = nexum::assets::ParseCellField(converted.result);
    REQUIRE(grid.has_value());
    CHECK((nexum::assets::WriteCellField(*grid).value() == converted.result));
    return std::move(*grid);
}

// The counts of a converted file, by name, in the order of the index.
[[nodiscard]] std::vector<CacheCount> Counts(std::uint64_t bytesPerCell, std::uint64_t client,
                                             std::uint64_t server) {
    return {{.name = "bytes per cell", .value = bytesPerCell},
            {.name = "client walks", .value = client},
            {.name = "server walks", .value = server}};
}

// How many cells of a grid are not the ones of the file of the knowledge center.
[[nodiscard]] std::size_t WrongCells(const CellField& grid) {
    REQUIRE(grid.cells.size() == kAttributeCells);
    std::size_t wrong = 0;
    for (std::size_t cell = 0; cell < grid.cells.size(); ++cell) {
        if (grid.cells[cell] != VectorAttribute(cell)) {
            ++wrong;
        }
    }
    return wrong;
}

TEST_CASE("[0008-CA-08] the attributes read become a grid of 256 × 256, in their order, with the conversion "
          "version and the SHA-256 of the file") {
    const Bytes file = EncryptedAttributes(PlainVectorAttributes(1));
    const nexum::core::Sha256Digest source = Sha256Of(file);
    auto read = ReadAttributeFile(file, {.folder = 1, .file = 1});
    REQUIRE(read.has_value());

    const CellField grid = ConvertAttributes(std::move(*read), source);
    CHECK(grid.columns == 256);
    CHECK(grid.rows == 256);
    CHECK(grid.conversionVersion == kConversionVersion);
    CHECK(grid.source == source);
    CHECK(WrongCells(grid) == 0);
    // The control cell (135, 123) of the map 1 is the cell y × columns + x of the grid.
    CHECK(grid.cells[(std::size_t{123} * grid.columns) + 135] == 5);
}

TEST_CASE("[0008-CA-08] the files with 1 and with 2 bytes for each cell give the same cells, which are read "
          "again the same, and each one counts its bytes") {
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        const Bytes file = EncryptedAttributes(PlainVectorAttributes(bytesPerCell));
        const ConvertedFile converted = Converted(file, 1);
        CHECK(Lines(converted.messages).empty());
        CHECK(converted.counts == Counts(bytesPerCell, kVectorWalks, kVectorWalks));

        const CellField grid = GridOf(converted);
        CHECK(grid.conversionVersion == kConversionVersion);
        CHECK(grid.source == Sha256Of(file));
        CHECK(grid.columns == 256);
        CHECK(grid.rows == 256);
        CHECK(WrongCells(grid) == 0);

        // The start of the file is enough to know where the grid came from.
        const auto origin = nexum::assets::ParseCellFieldOrigin(converted.result);
        REQUIRE(origin.has_value());
        CHECK(origin->conversionVersion == kConversionVersion);
        CHECK(origin->source == Sha256Of(file));
    }
}

TEST_CASE("[0008-CA-08] the converted file counts the cells that the client walks and the ones that the "
          "server lets be walked on, which are not the same") {
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        const ConvertedFile converted =
            Converted(EncryptedAttributes(PlainAttributesOfEachRule(bytesPerCell)), 1);
        REQUIRE(converted.outcome == CacheOutcome::Converted);
        CHECK(Lines(converted.messages).empty());
        CHECK(converted.counts == Counts(bytesPerCell, kClientWalksOfEachRule, kServerWalksOfEachRule));
    }
    // The high byte of a cell is left out of the counts, as it is of the grid.
    Bytes highByte = PlainVectorAttributes(2);
    highByte[kAttributesStart + (2 * ((200 * std::size_t{256}) + 1)) + 1] = std::byte{4};
    CHECK(Converted(EncryptedAttributes(highByte), 1).counts == Counts(2, kVectorWalks, kVectorWalks));
}

TEST_CASE("[0008-CA-08] the warnings of the reading in the folder of the file are the messages of the "
          "converted file, in their order") {
    // A high byte in the control cell of the map 1, and the header of another map: every warning.
    Bytes plain = PlainVectorAttributes(2);
    plain[1] = std::byte{9};
    plain[kAttributesStart + (2 * std::size_t{31'623}) + 1] = std::byte{0x01};
    const Bytes file = EncryptedAttributes(plain);
    const ConvertedFile inFirst = Converted(file, 1);
    CHECK(Lines(inFirst.messages) ==
          "1 cell has a high byte other than 0, which the reading leaves out, as the original game does\n"
          "the header gives the map number 9, and the folder gives 1: the original game closes on this file\n"
          "the control cell (135, 123) has the value 261, and the folder 1 asks for 5: the original game "
          "closes on this file\n");
    // In the folder 9, only the high byte is out of place. The grid is the same: only its low bytes count.
    const ConvertedFile inNinth = Converted(file, 9);
    CHECK(Lines(inNinth.messages) ==
          "1 cell has a high byte other than 0, which the reading leaves out, as the original game does\n");
    CHECK(WrongCells(GridOf(inFirst)) == 0);
    CHECK((inNinth.result == inFirst.result));
}

TEST_CASE("[0008-CA-08] an attribute file that the reading refuses fails, with the reason and no result") {
    const auto checkFailed = [](const Bytes& file, const std::string& reason) {
        CAPTURE(reason);
        const ConvertedFile converted = Converted(file, 1);
        // Never refused as the original game refuses: every refusal of the reading is a failure.
        CHECK(converted.outcome == CacheOutcome::Failed);
        CHECK(converted.resultKind == CacheResultKind::None);
        CHECK(converted.result.empty());
        CHECK(Lines(converted.messages) == reason + "\n");
        CHECK(converted.counts.empty());
    };
    checkFailed({}, "the file has 0 bytes, and an attribute file has 65540, with 1 for each cell, or 131076, "
                    "with 2");
    Bytes otherVersion = PlainVectorAttributes(1);
    otherVersion[0] = std::byte{1};
    checkFailed(EncryptedAttributes(otherVersion),
                "byte 0 of the header, the version, is 1, and an attribute file has 0");
    // The warnings of a refused reading do not come with the reason.
    Bytes tooLarge = PlainVectorAttributes(2);
    tooLarge[1] = std::byte{9};
    tooLarge[kAttributesStart] = std::byte{128};
    checkFailed(EncryptedAttributes(tooLarge),
                "the cell (0, 0) has the attribute 128, and every attribute is below 128");
}

} // namespace
