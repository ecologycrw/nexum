// The ground of the maps (CA-10 of slice 10), from docs/specs/formatos/chao-do-mapa-map.md of the knowledge
// center ("Visão geral", section 1 and the vector of section 11.1): the synthetic file, in plain and
// encrypted, with its SHA-256 and its cells; the place of each layer; each refusal and each warning, with its
// exact text. The files come from KnowledgeCenterGround.hpp, changed here before the encryption, with the
// offsets written out and not taken from the reader.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterGround.hpp"
#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Ground/GroundFile.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::ReadGroundFile;
using muimport::formats::SourceGround;
using muimport::tests::EncryptedGround;
using muimport::tests::kBlendLayerStart;
using muimport::tests::kGroundCells;
using muimport::tests::kLowerLayerStart;
using muimport::tests::kUpperLayerStart;
using muimport::tests::Lines;
using muimport::tests::PlainVectorGround;
using muimport::tests::VectorBlend;
using muimport::tests::VectorLower;
using muimport::tests::VectorUpper;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

[[nodiscard]] Bytes FirstBytes(const Bytes& bytes) {
    return {bytes.begin(), bytes.begin() + 16};
}

[[nodiscard]] std::string Sha256Text(const Bytes& bytes) {
    return nexum::core::ToString(nexum::core::Sha256Of(bytes));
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

[[nodiscard]] SourceGround Read(const Bytes& plain, std::uint32_t folderNumber = 1) {
    auto read = ReadGroundFile(EncryptedGround(plain), folderNumber);
    REQUIRE(read.has_value());
    REQUIRE(read->lower.size() == kGroundCells);
    REQUIRE(read->upper.size() == kGroundCells);
    REQUIRE(read->blend.size() == kGroundCells);
    return std::move(*read);
}

// The reason of the refusal of the bytes of a file, as they are in the installation.
[[nodiscard]] std::string FileRefusal(std::span<const std::byte> file, std::uint32_t folderNumber = 1) {
    const auto read = ReadGroundFile(file, folderNumber);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

[[nodiscard]] std::string Refusal(const Bytes& plain, std::uint32_t folderNumber) {
    return FileRefusal(EncryptedGround(plain), folderNumber);
}

// How many values of the three layers are not the ones of the file of the knowledge center.
[[nodiscard]] std::size_t WrongValues(const SourceGround& read) {
    std::size_t wrong = 0;
    for (std::size_t cell = 0; cell < kGroundCells; ++cell) {
        wrong += read.lower[cell] == VectorLower(cell) ? 0U : 1U;
        wrong += read.upper[cell] == VectorUpper(cell) ? 0U : 1U;
        wrong += read.blend[cell] == VectorBlend(cell) ? 0U : 1U;
    }
    return wrong;
}

TEST_CASE(
    "[0010-CA-10] the synthetic ground file has the bytes of the knowledge center, plain and encrypted") {
    const Bytes plain = PlainVectorGround();
    CHECK(plain.size() == 196'610);
    CHECK(FirstBytes(plain) == Make({0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x01,
                                     0x01, 0x01, 0x01, 0x01}));
    CHECK(Sha256Text(plain) == "57c6008f1750bafd89b1b918e46034804954ca1cd6fca9f275fb46c21eab7af5");
    const Bytes file = EncryptedGround(plain);
    CHECK(file.size() == 196'610);
    CHECK(FirstBytes(file) == Make({0x8F, 0xBE, 0xA9, 0x10, 0x9F, 0x46, 0x48, 0xA2, 0xE1, 0xB1, 0xB6, 0xC5,
                                    0x34, 0xC1, 0x18, 0xF4}));
    CHECK(Sha256Text(file) == "3e28f2a5f86597dad630125c1d8705c0a9e3df4991b9c724b4d91de7468e9095");
}

TEST_CASE(
    "[0010-CA-10] the synthetic ground file gives the cells of the knowledge center, without a warning") {
    const SourceGround read = Read(PlainVectorGround());
    CHECK(Lines(read.warnings).empty());
    CHECK(WrongValues(read) == 0);
    // The table of section 11.1.
    struct Example {
        std::size_t x;
        std::size_t y;
        std::size_t index;
        int lower;
        int upper;
        int blend;
    };
    for (const Example& example : {
             Example{.x = 0, .y = 0, .index = 0, .lower = 0, .upper = 255, .blend = 0},
             Example{.x = 1, .y = 0, .index = 1, .lower = 0, .upper = 1, .blend = 0},
             Example{.x = 0, .y = 1, .index = 256, .lower = 0, .upper = 2, .blend = 0},
             Example{.x = 17, .y = 33, .index = 8'465, .lower = 4, .upper = 13, .blend = 49},
             Example{.x = 255, .y = 255, .index = 65'535, .lower = 4, .upper = 9, .blend = 1},
         }) {
        CAPTURE(example.x);
        CAPTURE(example.y);
        CHECK(CellAt(example.x, example.y) == example.index);
        CHECK(read.lower[example.index] == example.lower);
        CHECK(read.upper[example.index] == example.upper);
        CHECK(read.blend[example.index] == example.blend);
    }
    // Counts made apart in Python, from the description alone.
    std::array<std::size_t, 256> lower{};
    std::array<std::size_t, 256> upper{};
    std::array<std::size_t, 256> blend{};
    for (std::size_t cell = 0; cell < kGroundCells; ++cell) {
        ++lower[read.lower[cell]];
        ++upper[read.upper[cell]];
        ++blend[read.blend[cell]];
    }
    CHECK(lower[0] == 4'736);
    CHECK(lower[13] == 4'608);
    CHECK(upper[0] == 3'510);
    CHECK(upper[255] == 16'384);
    CHECK(blend[0] == 1'280);
    CHECK(blend[255] == 128);
}

TEST_CASE(
    "[0010-CA-10] the first and the last cell of each layer are at the bytes that the file gives them") {
    const Bytes plain = PlainVectorGround();
    using Layer = std::vector<std::uint8_t> SourceGround::*;
    struct Example {
        std::size_t at;
        Layer layer;
        std::size_t cell;
    };
    for (const Example& example : {
             Example{.at = 2, .layer = &SourceGround::lower, .cell = 0},
             Example{.at = 65'537, .layer = &SourceGround::lower, .cell = 65'535},
             Example{.at = 65'538, .layer = &SourceGround::upper, .cell = 0},
             Example{.at = 131'073, .layer = &SourceGround::upper, .cell = 65'535},
             Example{.at = 131'074, .layer = &SourceGround::blend, .cell = 0},
             Example{.at = 196'609, .layer = &SourceGround::blend, .cell = 65'535},
             // The cell (200, 10), whose column and row are not the same.
             Example{.at = 2 + 2'760, .layer = &SourceGround::lower, .cell = 2'760},
             Example{.at = 65'538 + 2'760, .layer = &SourceGround::upper, .cell = 2'760},
             Example{.at = 131'074 + 2'760, .layer = &SourceGround::blend, .cell = 2'760},
         }) {
        CAPTURE(example.at);
        // The vector has no 27 in the first two layers, and none at these cells of the third.
        const SourceGround read = Read(With(plain, example.at, 27));
        CHECK((read.*example.layer)[example.cell] == 27);
        CHECK(WrongValues(read) == 1);
        CHECK(Lines(read.warnings).empty());
    }
}

TEST_CASE("[0010-CA-10] a ground file of any other size is refused with the reason, before anything else") {
    const std::string reason = ", and a ground file has 196610";
    Bytes more = EncryptedGround(PlainVectorGround());
    more.push_back(std::byte{0});
    const std::span<const std::byte> bytes(more);
    CHECK(ReadGroundFile(bytes.first(196'610), 1).has_value());
    CHECK(FileRefusal({}) == "the file has 0 bytes" + reason);
    CHECK(FileRefusal(bytes.first(1)) == "the file has 1 byte" + reason);
    // The header alone, and the file cut where each layer starts and before its last byte.
    CHECK(FileRefusal(bytes.first(2)) == "the file has 2 bytes" + reason);
    CHECK(FileRefusal(bytes.first(65'538)) == "the file has 65538 bytes" + reason);
    CHECK(FileRefusal(bytes.first(131'074)) == "the file has 131074 bytes" + reason);
    CHECK(FileRefusal(bytes.first(196'609)) == "the file has 196609 bytes" + reason);
    CHECK(FileRefusal(bytes) == "the file has 196611 bytes" + reason);
    // The size comes before the map number, which is not the one of the folder 7 either.
    CHECK(FileRefusal(bytes, 7) == "the file has 196611 bytes" + reason);
}

TEST_CASE("[0010-CA-10] a map number other than the one of the folder is refused with the reason") {
    const auto reason = [](const std::string& mapNumber, const std::string& folder) {
        return "the header gives the map number " + mapNumber + ", and the folder gives " + folder +
               ": the original game closes on this file";
    };
    const Bytes plain = PlainVectorGround();
    CHECK(Refusal(With(plain, 1, 2), 1) == reason("2", "1"));
    CHECK(Refusal(plain, 2) == reason("1", "2"));
    CHECK(WrongValues(Read(With(plain, 1, 82), 82)) == 0);
    CHECK(WrongValues(Read(With(plain, 1, 255), 255)) == 0);
    // The folder 300 does not fit in the byte of the header, and 44, which is 300 modulo 256, is not it.
    CHECK(Refusal(With(plain, 1, 44), 300) == reason("44", "300"));
    // It comes before the warnings: the version and a cell are wrong too.
    CHECK(Refusal(With(With(With(plain, 1, 2), 0, 1), kLowerLayerStart, 30), 1) == reason("2", "1"));
    // A file that is not encrypted: 01 XOR 73, minus the encrypted byte before it, 00, plus 3D, is 53.
    CHECK(FileRefusal(plain) == reason("53", "1"));
    // A file with the BUX of the attributes below the map cipher: 01 XOR CF is 206.
    Bytes mixed = plain;
    muimport::formats::ApplyBuxContinuous(mixed);
    CHECK(Refusal(mixed, 1) == reason("206", "1"));
}

TEST_CASE("[0010-CA-10] a version other than 0 gives a warning and changes no cell") {
    const Bytes plain = PlainVectorGround();
    const SourceGround read = Read(With(plain, 0, 1));
    CHECK(WrongValues(read) == 0);
    CHECK(Lines(read.warnings) == "byte 0 of the header, the version, is 1, and a ground file has 0: the "
                                  "original game ignores it\n");
    CHECK(Lines(Read(With(plain, 0, 255)).warnings) ==
          "byte 0 of the header, the version, is 255, and a ground file has 0: the original game ignores "
          "it\n");
}

TEST_CASE("[0010-CA-10] a number of the lower layer out of the list gives a warning with the first cell") {
    const Bytes plain = PlainVectorGround();
    CHECK(Lines(Read(With(plain, kLowerLayerStart + CellAt(3, 200), 29)).warnings).empty());
    const Bytes one = With(plain, kLowerLayerStart + CellAt(3, 200), 30);
    const SourceGround read = Read(one);
    CHECK(read.lower[CellAt(3, 200)] == 30);
    CHECK(WrongValues(read) == 1);
    CHECK(Lines(read.warnings) == "the lower layer has 1 cell with a number that is not a texture (0 to 29): "
                                  "the first is (3, 200), with 30\n");
    // 255 is "none" only in the upper layer. The first cell is the first of the file: the lowest row, and not
    // the lowest column nor the lowest number.
    const Bytes three =
        With(With(one, kLowerLayerStart + CellAt(200, 10), 255), kLowerLayerStart + 65'535, 30);
    const SourceGround more = Read(three);
    CHECK(more.lower[CellAt(200, 10)] == 255);
    CHECK(WrongValues(more) == 3);
    CHECK(Lines(more.warnings) ==
          "the lower layer has 3 cells with a number that is not a texture (0 to 29): "
          "the first is (200, 10), with 255\n");
}

TEST_CASE("[0010-CA-10] a number of the upper layer out of the list gives a warning, and 255 is none") {
    const Bytes plain = PlainVectorGround();
    for (const std::uint8_t good : {std::uint8_t{29}, std::uint8_t{255}}) {
        CAPTURE(good);
        CHECK(Lines(Read(With(plain, kUpperLayerStart + CellAt(3, 200), good)).warnings).empty());
    }
    const Bytes one = With(plain, kUpperLayerStart + CellAt(3, 200), 30);
    const SourceGround read = Read(one);
    CHECK(read.upper[CellAt(3, 200)] == 30);
    CHECK(WrongValues(read) == 1);
    CHECK(Lines(read.warnings) ==
          "the upper layer has 1 cell with a number that is not a texture (0 to 29) or "
          "none (255): the first is (3, 200), with 30\n");
    const SourceGround more = Read(With(one, kUpperLayerStart + CellAt(200, 10), 254));
    CHECK(WrongValues(more) == 2);
    CHECK(Lines(more.warnings) == "the upper layer has 2 cells with a number that is not a texture (0 to 29) "
                                  "or none (255): the first is (200, 10), with 254\n");
}

TEST_CASE("[0010-CA-10] every warning of a ground file comes in the order of its bytes") {
    Bytes plain = With(PlainVectorGround(), 0, 7);
    plain = With(std::move(plain), kUpperLayerStart, 100);
    plain = With(std::move(plain), kLowerLayerStart + 65'535, 30);
    // Any number of the blend is good, and none gives a warning.
    plain = With(std::move(plain), kBlendLayerStart, 30);
    const SourceGround read = Read(plain);
    CHECK(WrongValues(read) == 3);
    CHECK(
        Lines(read.warnings) ==
        "byte 0 of the header, the version, is 7, and a ground file has 0: the original game ignores it\n"
        "the lower layer has 1 cell with a number that is not a texture (0 to 29): the first is (255, 255), "
        "with 30\n"
        "the upper layer has 1 cell with a number that is not a texture (0 to 29) or none (255): the first "
        "is (0, 0), with 100\n");
}

} // namespace
