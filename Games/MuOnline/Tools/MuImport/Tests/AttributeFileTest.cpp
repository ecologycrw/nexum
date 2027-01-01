// The attributes of the maps (CA-07 of slice 8), from docs/specs/formatos/atributos-de-terreno-att.md of the
// knowledge center ("Estrutura", "Leitura passo a passo", "Sentinelas" and the vectors of section 4.3): the
// vectors of the two steps of the encryption and of the start of a file; the two synthetic files, with their
// SHA-256 and the same grid; each refusal and each warning, with its exact text, also of a file that the
// original game never opens (CA-06 of slice 10, "Quem abre cada variante"). The files come from
// KnowledgeCenterAttributes.hpp, changed here before the encryption, with the offsets written out and not
// taken from the reader.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterAttributes.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::AttributeFileNumbers;
using muimport::formats::ReadAttributeFile;
using muimport::formats::SourceAttributes;
using muimport::tests::CountingBytes;
using muimport::tests::EncryptedAttributes;
using muimport::tests::kAttributeCells;
using muimport::tests::kAttributesStart;
using muimport::tests::Lines;
using muimport::tests::PlainVectorAttributes;
using muimport::tests::VectorAttribute;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// The index of the cell (x, y), written out as the knowledge center gives it.
[[nodiscard]] std::size_t CellAt(std::size_t x, std::size_t y) {
    return (y * 256) + x;
}

// The plain file with the byte `at` changed to `value`.
[[nodiscard]] Bytes With(Bytes plain, std::size_t at, std::uint8_t value) {
    plain[at] = std::byte{value};
    return plain;
}

[[nodiscard]] SourceAttributes Read(const Bytes& plain, const AttributeFileNumbers& numbers) {
    auto read = ReadAttributeFile(EncryptedAttributes(plain), numbers);
    REQUIRE(read.has_value());
    REQUIRE(read->cells.size() == kAttributeCells);
    return std::move(*read);
}

// The reading of the file EncTerrain{N} of the folder World{N}, the one that the original game opens.
[[nodiscard]] SourceAttributes Read(const Bytes& plain, std::uint32_t folderNumber) {
    return Read(plain, AttributeFileNumbers{.folder = folderNumber, .file = folderNumber});
}

[[nodiscard]] std::string WarningsOf(const Bytes& plain, std::uint32_t folderNumber) {
    return Lines(Read(plain, folderNumber).warnings);
}

// The reason of the refusal of the bytes of a file, as they are in the installation.
[[nodiscard]] std::string FileRefusal(std::span<const std::byte> file) {
    const auto read = ReadAttributeFile(file, AttributeFileNumbers{.folder = 1, .file = 1});
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

[[nodiscard]] std::string Refusal(const Bytes& plain) {
    return FileRefusal(EncryptedAttributes(plain));
}

// How many cells are not the ones of the file of the knowledge center.
[[nodiscard]] std::size_t WrongCells(const std::vector<std::uint8_t>& cells) {
    std::size_t wrong = 0;
    for (std::size_t cell = 0; cell < cells.size(); ++cell) {
        if (cells[cell] != VectorAttribute(cell)) {
            ++wrong;
        }
    }
    return wrong;
}

TEST_CASE("[0008-CA-07] the map cipher and the Xor3 give the vectors of the knowledge center") {
    Bytes decrypted = CountingBytes(16);
    muimport::formats::DecryptMapCipher(decrypted);
    CHECK(decrypted == Make({0x73, 0x35, 0x12, 0xB6, 0x96, 0x5E, 0x8B, 0xDD, 0xF2, 0x61, 0x0D, 0xF3, 0xF3,
                             0x75, 0x9F, 0x62}));
    Bytes encrypted(16);
    muimport::formats::EncryptMapCipher(encrypted);
    CHECK(encrypted == Make({0x8F, 0xBF, 0xAE, 0x1D, 0x88, 0x5F, 0x57, 0xB3, 0xCE, 0xA4, 0xB8, 0xC4, 0x36,
                             0xC0, 0x1A, 0xF5}));
    Bytes mixed = Make({0x00, 0x01, 0xFF, 0xFF, 0x00, 0x00, 0x05});
    muimport::formats::ApplyBuxContinuous(mixed);
    CHECK(mixed == Make({0xFC, 0xCE, 0x54, 0x03, 0xCF, 0xAB, 0xF9}));
    // The start of a file of the map 1 whose first cells are 0: the BUX first, and then the map cipher.
    CHECK(EncryptedAttributes(Make({0x00, 0x01, 0xFF, 0xFF, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0})) ==
          Make({0x8B, 0xE5, 0x24, 0x92, 0x4C, 0xAE, 0x2C, 0x1F, 0x39, 0xDD, 0xB0, 0xA9, 0xD5, 0x52, 0xDD,
                0xB4}));
}

TEST_CASE("[0008-CA-07] the two synthetic files of the knowledge center have their sizes and SHA-256") {
    const Bytes oneByte = EncryptedAttributes(PlainVectorAttributes(1));
    CHECK(oneByte.size() == 65'540);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(oneByte)) ==
          "c403fe4f8f90f5cd6594fbb1d23b43cc03ac58dfcb04682031f006791acd4a7a");
    const Bytes twoBytes = EncryptedAttributes(PlainVectorAttributes(2));
    CHECK(twoBytes.size() == 131'076);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(twoBytes)) ==
          "105a0cf95bdb1a42a687d806c0c5b2862c6852a0bde7958f3a0916c6c91b9cbe");
}

TEST_CASE("[0008-CA-07] the two synthetic files give the same grid, with the cell (x, y) at y × 256 + x") {
    const SourceAttributes oneByte = Read(PlainVectorAttributes(1), 1);
    CHECK(oneByte.bytesPerCell == 1);
    CHECK(Lines(oneByte.warnings).empty());
    CHECK(WrongCells(oneByte.cells) == 0);
    // The counts of the plan: 64,395 cells of 0, 120 of 1, 1,020 of 4 and one of 5.
    std::array<std::size_t, 256> counts{};
    for (const std::uint8_t cell : oneByte.cells) {
        ++counts[cell];
    }
    CHECK(counts[0] == 64'395);
    CHECK(counts[1] == 120);
    CHECK(counts[4] == 1'020);
    CHECK(counts[5] == 1);
    CHECK(oneByte.cells[31'623] == 5);

    const SourceAttributes twoBytes = Read(PlainVectorAttributes(2), 1);
    CHECK(twoBytes.bytesPerCell == 2);
    CHECK(Lines(twoBytes.warnings).empty());
    CHECK((twoBytes.cells == oneByte.cells));
}

TEST_CASE("[0008-CA-07] each cell keeps its column and its row, and the largest attribute is 127") {
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        Bytes plain = PlainVectorAttributes(bytesPerCell);
        plain = With(std::move(plain), kAttributesStart + (bytesPerCell * CellAt(200, 10)), 127);
        plain = With(std::move(plain), kAttributesStart + (bytesPerCell * CellAt(255, 255)), 32);
        const SourceAttributes read = Read(plain, 1);
        CHECK(read.cells[2'760] == 127);
        CHECK(read.cells[65'535] == 32);
        CHECK(WrongCells(read.cells) == 2);
        CHECK(Lines(read.warnings).empty());
    }
}

TEST_CASE("[0008-CA-07] only the low byte of a cell counts, and a high byte other than 0 gives a warning") {
    Bytes plain = PlainVectorAttributes(2);
    plain = With(std::move(plain), kAttributesStart + (2 * CellAt(20, 30)) + 1, 0x01);
    CHECK(WarningsOf(plain, 1) == "1 cell has a high byte other than 0, which the reading leaves out, as the "
                                  "original game does\n");
    plain = With(std::move(plain), kAttributesStart + (2 * CellAt(0, 0)) + 1, 0x80);
    plain = With(std::move(plain), kAttributesStart + (2 * CellAt(255, 255)) + 1, 0xFF);
    const SourceAttributes read = Read(plain, 1);
    CHECK(WrongCells(read.cells) == 0);
    CHECK(Lines(read.warnings) == "3 cells have a high byte other than 0, which the reading leaves out, as "
                                  "the original game does\n");
}

TEST_CASE("[0008-CA-07] a file of any other size is refused with the reason") {
    const std::string reason = ", and an attribute file has 65540, with 1 for each cell, or 131076, with 2";
    const Bytes whole = EncryptedAttributes(PlainVectorAttributes(2));
    const std::span<const std::byte> bytes(whole);
    CHECK(FileRefusal({}) == "the file has 0 bytes" + reason);
    CHECK(FileRefusal(bytes.first(1)) == "the file has 1 byte" + reason);
    CHECK(FileRefusal(bytes.first(4)) == "the file has 4 bytes" + reason);
    // The copy of the server has 65,539 bytes ("Visão geral").
    CHECK(FileRefusal(bytes.first(65'539)) == "the file has 65539 bytes" + reason);
    CHECK(FileRefusal(bytes.first(65'541)) == "the file has 65541 bytes" + reason);
    CHECK(FileRefusal(bytes.first(131'075)) == "the file has 131075 bytes" + reason);
    Bytes more = whole;
    more.push_back(std::byte{0});
    CHECK(FileRefusal(more) == "the file has 131077 bytes" + reason);
}

TEST_CASE("[0008-CA-07] a header with another version, width or height is refused with the reason") {
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        const Bytes plain = PlainVectorAttributes(bytesPerCell);
        CHECK(Refusal(With(plain, 0, 1)) ==
              "byte 0 of the header, the version, is 1, and an attribute file has 0");
        CHECK(Refusal(With(plain, 2, 254)) ==
              "byte 2 of the header, the width minus 1, is 254, and an attribute file has 255");
        CHECK(Refusal(With(plain, 3, 0)) ==
              "byte 3 of the header, the height minus 1, is 0, and an attribute file has 255");
        // The reason gives the first difference, and the header comes before the cells.
        const Bytes wrongCell = With(plain, kAttributesStart, 200);
        CHECK(Refusal(With(With(wrongCell, 3, 7), 2, 9)) ==
              "byte 2 of the header, the width minus 1, is 9, and an attribute file has 255");
    }
    // A file that is not encrypted: the first byte, 00, becomes 00 XOR D1, minus 5E, XOR FC, which is 143.
    CHECK(FileRefusal(PlainVectorAttributes(1)) ==
          "byte 0 of the header, the version, is 143, and an attribute file has 0");
}

TEST_CASE("[0008-CA-07] a low byte of 128 or more is refused, with the first cell that has it") {
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        const Bytes plain = PlainVectorAttributes(bytesPerCell);
        const Bytes last = With(plain, kAttributesStart + (bytesPerCell * CellAt(255, 255)), 255);
        CHECK(Refusal(last) == "the cell (255, 255) has the attribute 255, and every attribute is below 128");
        CHECK(Refusal(With(last, kAttributesStart + (bytesPerCell * CellAt(200, 10)), 128)) ==
              "the cell (200, 10) has the attribute 128, and every attribute is below 128");
    }
}

TEST_CASE("[0008-CA-07] a map number other than the one of the folder gives a warning and changes no cell") {
    const Bytes plain = PlainVectorAttributes(1);
    const SourceAttributes read = Read(plain, 7);
    CHECK(WrongCells(read.cells) == 0);
    CHECK(Lines(read.warnings) == "the header gives the map number 1, and the folder gives 7: the original "
                                  "game closes on this file\n");
    CHECK(WarningsOf(With(plain, 1, 7), 7).empty());
    // The folder 300 does not fit in the byte of the header, and 44, which is 300 modulo 256, is not it.
    CHECK(WarningsOf(With(plain, 1, 44), 300) ==
          "the header gives the map number 44, and the folder gives 300: the original game closes on this "
          "file\n");
}

TEST_CASE("[0008-CA-07] the control cell of the folders 1 to 5 gives a warning with another value") {
    // The table "Sentinelas" of the knowledge center.
    struct Example {
        std::uint8_t folder;
        std::size_t index;
        std::uint8_t value;
        std::string_view cell;
    };
    const std::array examples{
        Example{1, 31'623, 5, "(135, 123)"}, Example{2, 30'947, 4, "(227, 120)"},
        Example{3, 14'288, 5, "(208, 55)"},  Example{4, 30'650, 5, "(186, 119)"},
        Example{5, 19'393, 5, "(193, 75)"},
    };
    for (const std::size_t bytesPerCell : {std::size_t{1}, std::size_t{2}}) {
        CAPTURE(bytesPerCell);
        for (const Example& example : examples) {
            CAPTURE(example.cell);
            const std::size_t at = kAttributesStart + (bytesPerCell * example.index);
            const Bytes plain = With(PlainVectorAttributes(bytesPerCell), 1, example.folder);
            CHECK(WarningsOf(With(plain, at, example.value), example.folder).empty());
            const SourceAttributes read = Read(With(plain, at, 8), example.folder);
            CHECK(read.cells[example.index] == 8);
            CHECK(Lines(read.warnings) ==
                  "the control cell " + std::string(example.cell) + " has the value 8, and the folder " +
                      std::to_string(example.folder) + " asks for " + std::to_string(example.value) +
                      ": the original game closes on this file\n");
        }
    }
    // The other folders have none: here every cell is 0.
    for (const std::uint8_t folder : {std::uint8_t{0}, std::uint8_t{6}, std::uint8_t{31}}) {
        CAPTURE(folder);
        Bytes zeros(65'540);
        zeros[1] = std::byte{folder};
        zeros[2] = std::byte{0xFF};
        zeros[3] = std::byte{0xFF};
        CHECK(WarningsOf(zeros, folder).empty());
    }
}

TEST_CASE("[0008-CA-07] the control cell is compared whole, with its high byte, after the other warnings") {
    // The low byte is the right one, 5, and the whole value is 0x0105.
    const Bytes plain =
        With(PlainVectorAttributes(2), kAttributesStart + (2 * std::size_t{31'623}) + 1, 0x01);
    const std::string highByte = "1 cell has a high byte other than 0, which the reading leaves out, as the "
                                 "original game does\n";
    const std::string control = "the control cell (135, 123) has the value 261, and the folder 1 asks for 5: "
                                "the original game closes on this file\n";
    CHECK(Read(plain, 1).cells[31'623] == 5);
    CHECK(WarningsOf(plain, 1) == highByte + control);
    CHECK(WarningsOf(With(plain, 1, 9), 1) ==
          highByte +
              "the header gives the map number 9, and the folder gives 1: the original game closes on this "
              "file\n" +
              control);
}

TEST_CASE(
    "[0010-CA-06] the warnings say that the original game never opens a file with another number, and that "
    "it closes only on the ones that it opens") {
    // The map number 9 is the one of no folder here, and the control cell of the folder 1 has the value 8.
    const Bytes plain = With(With(PlainVectorAttributes(1), 1, 9), kAttributesStart + std::size_t{31'623}, 8);
    const auto expected = [](const AttributeFileNumbers& numbers, std::string_view game) {
        std::string lines = "the header gives the map number 9, and the folder gives " +
                            std::to_string(numbers.folder) + ": the original game " + std::string(game) +
                            "\n";
        if (numbers.folder == 1) {
            lines += "the control cell (135, 123) has the value 8, and the folder 1 asks for 5: the original "
                     "game " +
                     std::string(game) + "\n";
        }
        return lines;
    };
    // The file of the number of the folder, and the four of the states of maps with events.
    for (const AttributeFileNumbers& opened : {
             AttributeFileNumbers{.folder = 1, .file = 1},
             AttributeFileNumbers{.folder = 31, .file = 31},
             AttributeFileNumbers{.folder = 300, .file = 300},
             AttributeFileNumbers{.folder = 31, .file = 312},
             AttributeFileNumbers{.folder = 35, .file = 351},
             AttributeFileNumbers{.folder = 35, .file = 352},
             AttributeFileNumbers{.folder = 40, .file = 401},
         }) {
        CAPTURE(opened.folder);
        CAPTURE(opened.file);
        CHECK(Lines(Read(plain, opened).warnings) == expected(opened, "closes on this file"));
    }
    // Any other number: the one of another map, the one of a state that its map does not have, and the number
    // of the file of a state in the folder of another map.
    for (const AttributeFileNumbers& other : {
             AttributeFileNumbers{.folder = 1, .file = 7},
             AttributeFileNumbers{.folder = 1, .file = 9},
             AttributeFileNumbers{.folder = 1, .file = 11},
             AttributeFileNumbers{.folder = 7, .file = 1},
             AttributeFileNumbers{.folder = 31, .file = 311},
             AttributeFileNumbers{.folder = 40, .file = 402},
             AttributeFileNumbers{.folder = 32, .file = 312},
         }) {
        CAPTURE(other.folder);
        CAPTURE(other.file);
        CHECK(Lines(Read(plain, other).warnings) == expected(other, "never opens this file"));
        // The number of the file changes nothing else.
        CHECK(Read(plain, other).cells == Read(plain, other.folder).cells);
    }
    // A file with the right number and the right control cell has no warning, whether the game opens it or
    // not.
    CHECK(Read(PlainVectorAttributes(1), {.folder = 1, .file = 7}).warnings.empty());
}

} // namespace
