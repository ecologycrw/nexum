// The heights of the maps (CA-05 of slice 7), from docs/specs/formatos/heightmap-ozb.md of the knowledge
// center ("Visão geral", "Estrutura", "Ordem das células", "Leitura passo a passo" and "Vetores") and the
// finding knowledge/formatos/2026-12-01-heightmap-ozb.md ("Pasta de cada mapa"): the two synthetic files of
// the knowledge center, with their SHA-256 and the heights of its examples and of the plan; the mode of each
// folder; each refusal by the size of the mode; and each warning, with its exact text. The files are written
// here, by the rules of the knowledge center, with the offsets written out and not taken from the reader.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "MuImport/Formats/Height/HeightFile.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::HeightBitsOf;
using muimport::formats::HeightMode;
using muimport::formats::HeightModeOfFolder;
using muimport::formats::ReadHeightFile;
using muimport::formats::SourceHeights;

// The sizes of the two kinds of file, the first byte of their heights and their cells ("Visão geral" and
// "Estrutura").
constexpr std::size_t kEightBitSize = 66'620;
constexpr std::size_t kEightBitStart = 1'084;
constexpr std::size_t kTwentyFourBitSize = 196'666;
constexpr std::size_t kTwentyFourBitStart = 58;
constexpr std::size_t kSide = 256;
constexpr std::size_t kCells = kSide * kSide;

// The first 4 bytes of the two files of the knowledge center ("Vetores").
constexpr std::array<std::uint8_t, 4> kVectorPrefix{0x42, 0x4D, 0x38, 0x04};

// The value of the cell (x, y) of the file of 8 bits of the knowledge center: (x + 3 × y) mod 256.
[[nodiscard]] std::uint8_t EightBitVectorValue(std::size_t cell) {
    const std::size_t x = cell % kSide;
    const std::size_t y = cell / kSide;
    return static_cast<std::uint8_t>((x + (3 * y)) % 256);
}

// The value of the cell k of the file of 24 bits of the knowledge center: k mod 2,048.
[[nodiscard]] std::uint32_t TwentyFourBitVectorValue(std::size_t cell) {
    return static_cast<std::uint32_t>(cell % 2'048);
}

// A file of `size` bytes, all 0 but the prefix of the files of the knowledge center.
[[nodiscard]] Bytes PrefixedFile(std::size_t size) {
    Bytes file(size);
    for (std::size_t at = 0; at < kVectorPrefix.size(); ++at) {
        file[at] = std::byte{kVectorPrefix[at]};
    }
    return file;
}

// The file of 8 bits of the knowledge center ("Vetores"): 66,620 bytes, and from byte 1,084 one byte for each
// cell. Every byte not given is 0.
[[nodiscard]] Bytes EightBitVectorFile() {
    Bytes file = PrefixedFile(kEightBitSize);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        file[kEightBitStart + cell] = std::byte{EightBitVectorValue(cell)};
    }
    return file;
}

// The file of 24 bits of the knowledge center ("Vetores"): 196,666 bytes, and from byte 58 three bytes for
// each cell, the highest first. Every byte not given is 0.
[[nodiscard]] Bytes TwentyFourBitVectorFile() {
    Bytes file = PrefixedFile(kTwentyFourBitSize);
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        const std::uint32_t value = TwentyFourBitVectorValue(cell);
        const std::size_t at = kTwentyFourBitStart + (3 * cell);
        file[at] = std::byte{static_cast<std::uint8_t>(value >> 16U)};
        file[at + 1] = std::byte{static_cast<std::uint8_t>((value >> 8U) & 0xFFU)};
        file[at + 2] = std::byte{static_cast<std::uint8_t>(value & 0xFFU)};
    }
    return file;
}

// The header of a BMP with `bits` per pixel, by the public format of the BMP, after the prefix of 4 bytes:
// the signature "BM" at byte 4, and the bits per pixel, a 16-bit number in little-endian at byte 32.
[[nodiscard]] Bytes WithBmpHeader(Bytes file, std::uint16_t bits) {
    file[4] = std::byte{'B'};
    file[5] = std::byte{'M'};
    file[32] = std::byte{static_cast<std::uint8_t>(bits & 0xFFU)};
    file[33] = std::byte{static_cast<std::uint8_t>(bits >> 8U)};
    return file;
}

// The file with every byte from byte `from` to its end set to `value`.
[[nodiscard]] Bytes Filled(Bytes file, std::size_t from, std::uint8_t value) {
    for (std::size_t at = from; at < file.size(); ++at) {
        file[at] = std::byte{value};
    }
    return file;
}

[[nodiscard]] Bytes WithMore(Bytes file, std::size_t count) {
    file.resize(file.size() + count, std::byte{0x7E});
    return file;
}

[[nodiscard]] SourceHeights Read(std::span<const std::byte> file, HeightMode mode) {
    auto read = ReadHeightFile(file, mode);
    REQUIRE(read.has_value());
    REQUIRE(read->heights.size() == kCells);
    CHECK(read->mode == mode);
    return std::move(*read);
}

[[nodiscard]] std::string Refusal(std::span<const std::byte> file, HeightMode mode) {
    const auto read = ReadHeightFile(file, mode);
    REQUIRE_FALSE(read.has_value());
    return read.error().message;
}

// The warnings of a reading, one per line, so a failure shows them.
[[nodiscard]] std::string Lines(const std::vector<std::string>& warnings) {
    std::string lines;
    for (const std::string& warning : warnings) {
        lines += warning;
        lines += '\n';
    }
    return lines;
}

[[nodiscard]] std::string Expected(std::initializer_list<std::string_view> warnings) {
    std::string lines;
    for (const std::string_view warning : warnings) {
        lines += warning;
        lines += '\n';
    }
    return lines;
}

[[nodiscard]] std::string WarningsOf(std::span<const std::byte> file, HeightMode mode) {
    return Lines(Read(file, mode).warnings);
}

// The warning of the files of the knowledge center and of every file whose bytes 4 and 5 are not "BM".
constexpr std::string_view kNotBmpWarning = "the header is not the one of a BMP: the bytes 4 and 5 are not "
                                            "\"BM\", and the folder alone decides how the "
                                            "file is read";

// How many cells of `heights` are not `heightAt(cell)`.
template <typename HeightAt>
[[nodiscard]] std::size_t WrongCells(const std::vector<float>& heights, HeightAt heightAt) {
    std::size_t wrong = 0;
    for (std::size_t cell = 0; cell < heights.size(); ++cell) {
        if (heights[cell] != heightAt(cell)) {
            ++wrong;
        }
    }
    return wrong;
}

TEST_CASE("[0007-CA-05] the two synthetic files of the knowledge center have their sizes and SHA-256") {
    const Bytes eightBits = EightBitVectorFile();
    CHECK(eightBits.size() == 66'620);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(eightBits)) ==
          "3a018726f32e2a44ecba1799369b28539f8ba0c732bd398be2708ff8a3aa6883");
    const Bytes twentyFourBits = TwentyFourBitVectorFile();
    CHECK(twentyFourBits.size() == 196'666);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(twentyFourBits)) ==
          "0af2dbce45effff133294d58c0d3f78ac0d1f6f27b7f0c80309113740cb741c0");
}

TEST_CASE(
    "[0007-CA-05] the file of 8 bits gives the heights of the knowledge center, times 1.5, with the first "
    "row of the file at y = 0") {
    const SourceHeights read = Read(EightBitVectorFile(), HeightMode::EightBits);
    // The examples of the knowledge center ("Vetores") and, at 257, the cell (1, 1) of the plan.
    CHECK(read.heights[1] == 1.5F);
    CHECK(read.heights[256] == 4.5F);
    CHECK(read.heights[511] == 3.0F);
    CHECK(read.heights[65'535] == 378.0F);
    CHECK(read.heights[257] == 6.0F);
    CHECK(WrongCells(read.heights, [](std::size_t cell) {
              return static_cast<float>(EightBitVectorValue(cell) * 1.5);
          }) == 0);
}

TEST_CASE("[0007-CA-05] the file of 8 bits gives the heights times 3.0 in the folder of the map 55") {
    const SourceHeights read = Read(EightBitVectorFile(), HeightMode::EightBitsTimesThree);
    CHECK(read.heights[1] == 3.0F);
    CHECK(read.heights[256] == 9.0F);
    CHECK(read.heights[511] == 6.0F);
    CHECK(read.heights[65'535] == 756.0F);
    CHECK(read.heights[257] == 12.0F);
    CHECK(WrongCells(read.heights, [](std::size_t cell) {
              return static_cast<float>(EightBitVectorValue(cell) * 3.0);
          }) == 0);
}

TEST_CASE("[0007-CA-05] the file of 24 bits gives the value of each cell, from its highest byte, minus 500") {
    const SourceHeights read = Read(TwentyFourBitVectorFile(), HeightMode::TwentyFourBits);
    CHECK(read.heights[0] == -500.0F);
    CHECK(read.heights[500] == 0.0F);
    CHECK(read.heights[1'000] == 500.0F);
    CHECK(read.heights[65'535] == 1'547.0F);
    CHECK(read.heights[2'048] == -500.0F);
    CHECK(WrongCells(read.heights, [](std::size_t cell) {
              return static_cast<float>(static_cast<double>(TwentyFourBitVectorValue(cell)) - 500.0);
          }) == 0);
}

TEST_CASE("[0007-CA-05] a value of 24 bits uses its three bytes, the highest first") {
    Bytes file = PrefixedFile(kTwentyFourBitSize);
    // The cell 0 has the value 0x123456, and the last one the largest value of 24 bits.
    file[kTwentyFourBitStart] = std::byte{0x12};
    file[kTwentyFourBitStart + 1] = std::byte{0x34};
    file[kTwentyFourBitStart + 2] = std::byte{0x56};
    file[kTwentyFourBitSize - 3] = std::byte{0xFF};
    file[kTwentyFourBitSize - 2] = std::byte{0xFF};
    file[kTwentyFourBitSize - 1] = std::byte{0xFF};
    const SourceHeights read = Read(file, HeightMode::TwentyFourBits);
    CHECK(read.heights[0] == 1'193'046.0F - 500.0F);
    CHECK(read.heights[1] == -500.0F);
    CHECK(read.heights[kCells - 1] == 16'776'715.0F);
}

TEST_CASE("[0007-CA-05] the folder gives the mode, without case: World43, World64 and World67 keep 24 bits, "
          "World56 times 3.0, and every other World{N} 8 bits times 1.5") {
    struct Example {
        std::string_view folder;
        HeightMode mode;
    };
    const std::array examples{
        Example{"World43", HeightMode::TwentyFourBits},
        Example{"World64", HeightMode::TwentyFourBits},
        Example{"World67", HeightMode::TwentyFourBits},
        Example{"world43", HeightMode::TwentyFourBits},
        Example{"WORLD64", HeightMode::TwentyFourBits},
        Example{"wOrLd67", HeightMode::TwentyFourBits},
        Example{"World56", HeightMode::EightBitsTimesThree},
        Example{"world56", HeightMode::EightBitsTimesThree},
        Example{"World1", HeightMode::EightBits},
        Example{"world55", HeightMode::EightBits},
        Example{"World11", HeightMode::EightBits},
        Example{"World42", HeightMode::EightBits},
        Example{"World44", HeightMode::EightBits},
        Example{"World63", HeightMode::EightBits},
        Example{"World66", HeightMode::EightBits},
        Example{"World68", HeightMode::EightBits},
        Example{"World100", HeightMode::EightBits},
        Example{"World430", HeightMode::EightBits},
        // The folders that several maps share ("Pasta de cada mapa") hold only maps of 8 bits times 1.5.
        Example{"World10", HeightMode::EightBits},
        Example{"World12", HeightMode::EightBits},
        Example{"World19", HeightMode::EightBits},
        Example{"World25", HeightMode::EightBits},
        Example{"World47", HeightMode::EightBits},
    };
    for (const Example& example : examples) {
        CAPTURE(example.folder);
        CHECK(HeightModeOfFolder(example.folder) == std::optional<HeightMode>(example.mode));
    }
    CHECK(HeightBitsOf(HeightMode::EightBits) == 8);
    CHECK(HeightBitsOf(HeightMode::EightBitsTimesThree) == 8);
    CHECK(HeightBitsOf(HeightMode::TwentyFourBits) == 24);
}

TEST_CASE("[0007-CA-05] a folder that is not World and the number N as the game writes it has no mode") {
    for (const std::string_view folder :
         {"", "World", "world", "Worlds1", "World1a", "World 1", "World-1", "World+1", "World043", "World01",
          "World0", "Wor1d1", "1World", "XWorld1", "World1/", "Data", "TerrainHeight", "World4\xD9\xA3"}) {
        CAPTURE(folder);
        CHECK_FALSE(HeightModeOfFolder(folder).has_value());
    }
}

TEST_CASE("[0007-CA-05] the mode comes from the folder and never from the header of the file") {
    // A header of a BMP of 24 bits in a folder of 8 bits, and one of 8 bits in a folder of 24 bits: each file
    // is read as its folder says, with a warning.
    const SourceHeights eight = Read(WithBmpHeader(EightBitVectorFile(), 24), HeightMode::EightBits);
    CHECK(WrongCells(eight.heights, [](std::size_t cell) {
              return static_cast<float>(EightBitVectorValue(cell) * 1.5);
          }) == 0);
    CHECK(Lines(eight.warnings) ==
          Expected({"the header of the BMP says 24 bits per pixel, and the folder reads the file "
                    "with 8: the header is ignored"}));
    const SourceHeights twentyFour =
        Read(WithBmpHeader(TwentyFourBitVectorFile(), 8), HeightMode::TwentyFourBits);
    CHECK(twentyFour.heights[1'000] == 500.0F);
    CHECK(Lines(twentyFour.warnings) ==
          Expected({"the header of the BMP says 8 bits per pixel, and the folder reads the "
                    "file with 24: the header is ignored"}));
}

TEST_CASE(
    "[0007-CA-05] a file smaller than the size of its mode is refused with the reason, also in 24 bits") {
    const std::string eightBitReason = " before the heights and 1 for each of the 65536 cells";
    CHECK(Refusal({}, HeightMode::EightBits) ==
          "the file has 0 bytes, and a height file of 8 bits needs at least 66620: 1084" + eightBitReason);
    CHECK(Refusal(Bytes(1), HeightMode::EightBits) ==
          "the file has 1 byte, and a height file of 8 bits needs at least 66620: 1084" + eightBitReason);
    Bytes cut = EightBitVectorFile();
    cut.pop_back();
    CHECK(Refusal(cut, HeightMode::EightBits) ==
          "the file has 66619 bytes, and a height file of 8 bits needs at least 66620: 1084" +
              eightBitReason);
    CHECK(Refusal(cut, HeightMode::EightBitsTimesThree) ==
          "the file has 66619 bytes, and a height file of 8 bits needs at least 66620: 1084" +
              eightBitReason);

    // The original game does not check the size of a file of 24 bits, and reads past its end.
    const std::string twentyFourBitReason =
        " before the heights and 3 for each of the 65536 cells (the original "
        "game does not check this size, and reads past the end of the file)";
    Bytes cutTwentyFour = TwentyFourBitVectorFile();
    cutTwentyFour.pop_back();
    CHECK(Refusal(cutTwentyFour, HeightMode::TwentyFourBits) ==
          "the file has 196665 bytes, and a height file of 24 bits needs at least 196666: 58" +
              twentyFourBitReason);
    // A file of the size of 8 bits, in a folder of 24 bits.
    CHECK(Refusal(EightBitVectorFile(), HeightMode::TwentyFourBits) ==
          "the file has 66620 bytes, and a height file of 24 bits needs at least 196666: 58" +
              twentyFourBitReason);
    CHECK(Refusal({}, HeightMode::TwentyFourBits) ==
          "the file has 0 bytes, and a height file of 24 bits needs at least 196666: 58" +
              twentyFourBitReason);
}

TEST_CASE("[0007-CA-05] the bytes after the heights give a warning and change no height") {
    const SourceHeights eight = Read(WithMore(EightBitVectorFile(), 2), HeightMode::EightBits);
    CHECK(eight.heights == Read(EightBitVectorFile(), HeightMode::EightBits).heights);
    CHECK(Lines(eight.warnings) ==
          Expected({"the file has 2 bytes after the heights, from byte 66620, which the reading "
                    "ignores",
                    kNotBmpWarning}));
    const SourceHeights twentyFour = Read(WithMore(TwentyFourBitVectorFile(), 1), HeightMode::TwentyFourBits);
    CHECK(twentyFour.heights == Read(TwentyFourBitVectorFile(), HeightMode::TwentyFourBits).heights);
    CHECK(Lines(twentyFour.warnings) ==
          Expected({"the file has 1 byte after the heights, from byte 196666, which the "
                    "reading ignores",
                    kNotBmpWarning}));
    // A file of the size of 24 bits in a folder of 8 bits has many bytes after the heights of 8 bits.
    const SourceHeights large = Read(WithBmpHeader(TwentyFourBitVectorFile(), 8), HeightMode::EightBits);
    CHECK(Lines(large.warnings) ==
          Expected({"the file has 130046 bytes after the heights, from byte 66620, which the "
                    "reading ignores"}));
}

TEST_CASE("[0007-CA-05] a header that is not the one of a BMP of the bits of the mode gives a warning") {
    // The files of the knowledge center have "BM" only in the prefix, at byte 0.
    CHECK(WarningsOf(EightBitVectorFile(), HeightMode::EightBits) == Expected({kNotBmpWarning}));
    CHECK(WarningsOf(TwentyFourBitVectorFile(), HeightMode::TwentyFourBits) == Expected({kNotBmpWarning}));
    Bytes onlyB = WithBmpHeader(EightBitVectorFile(), 8);
    onlyB[5] = std::byte{'m'};
    CHECK(WarningsOf(onlyB, HeightMode::EightBits) == Expected({kNotBmpWarning}));

    // The header of a BMP of the bits of the mode gives no warning.
    CHECK(WarningsOf(WithBmpHeader(EightBitVectorFile(), 8), HeightMode::EightBits) == Expected({}));
    CHECK(WarningsOf(WithBmpHeader(EightBitVectorFile(), 8), HeightMode::EightBitsTimesThree) ==
          Expected({}));
    CHECK(WarningsOf(WithBmpHeader(TwentyFourBitVectorFile(), 24), HeightMode::TwentyFourBits) ==
          Expected({}));

    // The bits per pixel are a 16-bit number: 0x0108 is not 8.
    CHECK(
        WarningsOf(WithBmpHeader(EightBitVectorFile(), 0x0108), HeightMode::EightBits) ==
        Expected({"the header of the BMP says 264 bits per pixel, and the folder reads the file with 8: the "
                  "header is ignored"}));
    CHECK(WarningsOf(WithBmpHeader(EightBitVectorFile(), 32), HeightMode::EightBitsTimesThree) ==
          Expected({"the header of the BMP says 32 bits per pixel, and the folder reads the file with 8: the "
                    "header is ignored"}));
}

TEST_CASE("[0007-CA-05] a grid whose cells all have the same height gives a warning") {
    // A file of zeros, as the knowledge center measured in one real file ("Medições nos arquivos reais").
    CHECK(WarningsOf(Bytes(kEightBitSize), HeightMode::EightBits) ==
          Expected({kNotBmpWarning, "every one of the 65536 cells has the height 0"}));
    // A header of 24 bits, read as 8, and every byte from byte 58 on the same, as in another real file.
    const Bytes same = Filled(WithBmpHeader(PrefixedFile(kEightBitSize), 24), kTwentyFourBitStart, 0xBE);
    CHECK(Read(same, HeightMode::EightBits).heights[0] == 285.0F);
    CHECK(WarningsOf(same, HeightMode::EightBits) ==
          Expected({"the header of the BMP says 24 bits per pixel, and the folder reads the file with 8: the "
                    "header is ignored",
                    "every one of the 65536 cells has the height 285"}));

    const Bytes ones = Filled(WithBmpHeader(PrefixedFile(kEightBitSize), 8), kEightBitStart, 0x01);
    CHECK(WarningsOf(ones, HeightMode::EightBitsTimesThree) ==
          Expected({"every one of the 65536 cells has the height 3"}));
    const Bytes threes = Filled(WithBmpHeader(PrefixedFile(kEightBitSize), 8), kEightBitStart, 0x03);
    CHECK(WarningsOf(threes, HeightMode::EightBits) ==
          Expected({"every one of the 65536 cells has the height 4.5"}));
    CHECK(WarningsOf(WithBmpHeader(PrefixedFile(kTwentyFourBitSize), 24), HeightMode::TwentyFourBits) ==
          Expected({"every one of the 65536 cells has the height -500"}));

    // One cell apart is enough: the last one.
    Bytes lastApart = threes;
    lastApart.back() = std::byte{0x04};
    CHECK(WarningsOf(lastApart, HeightMode::EightBits) == Expected({}));
}

TEST_CASE("[0007-CA-05] the warnings come in order: the bytes after the heights, the header and the single "
          "height") {
    CHECK(WarningsOf(WithMore(Bytes(kEightBitSize), 3), HeightMode::EightBits) ==
          Expected({"the file has 3 bytes after the heights, from byte 66620, which the reading ignores",
                    kNotBmpWarning, "every one of the 65536 cells has the height 0"}));
}

} // namespace
