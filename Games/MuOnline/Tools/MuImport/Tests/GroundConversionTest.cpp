// The conversion of the ground of a map (CA-12 of slice 10, the plan of slice 10, "O chão no cache"): the
// three parts that the reading gives become the tile grid of the engine, of 256 × 256, with no number
// changed, the conversion version of the importer and the SHA-256 of the whole file, and the grid written in
// the cache is read again the same. The converted file counts the cells of each texture in the two layers and
// the ones where the original game draws the upper texture over the lower one, its messages are the warnings
// of the reading, and a refused reading is a failure. The file is the synthetic one of the knowledge center
// (KnowledgeCenterGround.hpp).
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterGround.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/GroundConversion.hpp"
#include "MuImport/Formats/Ground/GroundFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "TableFiles.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertedFile;
using muimport::convert::ConvertGround;
using muimport::convert::ConvertGroundFile;
using muimport::convert::CountGround;
using muimport::convert::GroundLayer;
using muimport::convert::GroundTexture;
using muimport::convert::GroundTextureCountName;
using muimport::convert::GroundTextureOfCount;
using muimport::convert::kConversionVersion;
using muimport::tests::EncryptedGround;
using muimport::tests::kBlendLayerStart;
using muimport::tests::kGroundCells;
using muimport::tests::kLowerLayerStart;
using muimport::tests::kUpperLayerStart;
using muimport::tests::Lines;
using muimport::tests::PlainGroundOfMap;
using muimport::tests::PlainVectorGround;
using muimport::tests::VectorBlend;
using muimport::tests::VectorGroundCounts;
using muimport::tests::VectorLower;
using muimport::tests::VectorUpper;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::assets::TileField;
using nexum::core::Sha256Of;

// The bytes of a grid of 256 × 256: the header of 52 bytes and 3 for each cell.
constexpr std::size_t kGridFileSize = 196'660;

[[nodiscard]] ConvertedFile Converted(const Bytes& file, std::uint32_t folderNumber) {
    return ConvertGroundFile(file, folderNumber, Sha256Of(file));
}

// The grid that a converted file keeps, read again from its bytes, which have a single way to be written.
[[nodiscard]] TileField GridOf(const ConvertedFile& converted) {
    REQUIRE(converted.outcome == CacheOutcome::Converted);
    REQUIRE(converted.resultKind == CacheResultKind::TileField);
    CHECK(converted.result.size() == kGridFileSize);
    auto grid = nexum::assets::ParseTileField(converted.result);
    REQUIRE(grid.has_value());
    CHECK((nexum::assets::WriteTileField(*grid).value() == converted.result));
    return std::move(*grid);
}

// How many cells of a grid are not the ones of the file of the knowledge center.
[[nodiscard]] std::size_t WrongCells(const TileField& grid) {
    REQUIRE(grid.lower.size() == kGroundCells);
    REQUIRE(grid.upper.size() == kGroundCells);
    REQUIRE(grid.blend.size() == kGroundCells);
    std::size_t wrong = 0;
    for (std::size_t cell = 0; cell < kGroundCells; ++cell) {
        if (grid.lower[cell] != VectorLower(cell) || grid.upper[cell] != VectorUpper(cell) ||
            grid.blend[cell] != VectorBlend(cell)) {
            ++wrong;
        }
    }
    return wrong;
}

TEST_CASE("[0010-CA-12] the ground read becomes a grid of 256 × 256, each part in its place, with the "
          "conversion version and the SHA-256 of the file") {
    const Bytes file = EncryptedGround(PlainVectorGround());
    const nexum::core::Sha256Digest source = Sha256Of(file);
    auto read = muimport::formats::ReadGroundFile(file, 1);
    REQUIRE(read.has_value());

    const TileField grid = ConvertGround(std::move(*read), source);
    CHECK(grid.columns == 256);
    CHECK(grid.rows == 256);
    CHECK(grid.conversionVersion == kConversionVersion);
    CHECK(grid.source == source);
    CHECK(WrongCells(grid) == 0);
    // The cell (17, 33) of the table of the knowledge center is the cell y × columns + x of each part.
    const std::size_t cell = (std::size_t{33} * grid.columns) + 17;
    CHECK(grid.lower[cell] == 4);
    CHECK(grid.upper[cell] == 13);
    CHECK(grid.blend[cell] == 49);
}

TEST_CASE("[0010-CA-12] the file of the knowledge center is converted to a grid that is read again the same, "
          "with the cells of each texture and the ones where they mix") {
    const Bytes file = EncryptedGround(PlainVectorGround());
    const ConvertedFile converted = Converted(file, 1);
    CHECK(Lines(converted.messages).empty());
    CHECK(converted.counts == VectorGroundCounts());

    const TileField grid = GridOf(converted);
    CHECK(grid.conversionVersion == kConversionVersion);
    CHECK(grid.source == Sha256Of(file));
    CHECK(grid.columns == 256);
    CHECK(grid.rows == 256);
    CHECK(WrongCells(grid) == 0);

    // The start of the file is enough to know where the grid came from.
    const auto origin = nexum::assets::ParseTileFieldOrigin(converted.result);
    REQUIRE(origin.has_value());
    CHECK(origin->conversionVersion == kConversionVersion);
    CHECK(origin->source == Sha256Of(file));
}

TEST_CASE("[0010-CA-12] the warnings of the reading are the messages of the converted file, in their order, "
          "and every number stays in the grid and in the counts") {
    // Another version, a texture that is not in the list in each layer, and "none" in the lower one.
    Bytes plain = PlainGroundOfMap(7);
    plain[0] = std::byte{1};
    plain[kLowerLayerStart + 5] = std::byte{30};
    plain[kLowerLayerStart + 6] = std::byte{255};
    plain[kUpperLayerStart + 9] = std::byte{254};
    const ConvertedFile converted = Converted(EncryptedGround(plain), 7);
    CHECK(Lines(converted.messages) ==
          "byte 0 of the header, the version, is 1, and a ground file has 0: the original game ignores it\n"
          "the lower layer has 2 cells with a number that is not a texture (0 to 29): the first is (5, 0), "
          "with 30\n"
          "the upper layer has 1 cell with a number that is not a texture (0 to 29) or none (255): the first "
          "is (9, 0), with 254\n");
    const TileField grid = GridOf(converted);
    CHECK(grid.lower[5] == 30);
    CHECK(grid.lower[6] == 255);
    CHECK(grid.upper[9] == 254);
    // The two cells of the lower layer were of the texture 0, and the one of the upper layer, of the 9.
    std::vector<CacheCount> counts = VectorGroundCounts();
    REQUIRE(counts[0].name == "lower texture 000");
    counts[0].value -= 2;
    REQUIRE(counts[24].name == "upper texture 009");
    counts[24].value -= 1;
    counts.insert(counts.begin() + 29, {.name = "upper texture 254", .value = 1});
    counts.insert(counts.begin() + 14,
                  {{.name = "lower texture 030", .value = 1}, {.name = "lower texture 255", .value = 1}});
    CHECK(converted.counts == counts);
}

TEST_CASE("[0010-CA-12] a ground file that the reading refuses fails, with the reason and no result") {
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
    checkFailed({}, "the file has 0 bytes, and a ground file has 196610");
    // The warning of the version does not come with the reason of a refused reading.
    Bytes ofAnother = PlainGroundOfMap(2);
    ofAnother[0] = std::byte{1};
    checkFailed(EncryptedGround(ofAnother),
                "the header gives the map number 2, and the folder gives 1: the original game closes on this "
                "file");
}

// The count of the cells that mix in a grid of 3 × 3 with these upper textures and this blend.
[[nodiscard]] std::uint64_t MixedCells(const std::vector<std::uint8_t>& upper,
                                       const std::vector<std::uint8_t>& blend) {
    TileField grid;
    grid.columns = 3;
    grid.rows = 3;
    grid.lower.assign(9, 0);
    grid.upper = upper;
    grid.blend = blend;
    for (const CacheCount& count : CountGround(grid)) {
        if (count.name == "mixed cells") {
            return count.value;
        }
    }
    FAIL("the counts have no mixed cells");
    return 0;
}

TEST_CASE("[0010-CA-12] the two textures of a cell mix when the upper one covers something at a corner and "
          "not everything at the four, by the knowledge center") {
    constexpr std::uint8_t kNone = 255;
    // Only the first cell has an upper texture. Its corners are the values 0, 1, 3 and 4 of the blend.
    const std::vector<std::uint8_t> first{7, kNone, kNone, kNone, kNone, kNone, kNone, kNone, kNone};
    CHECK(MixedCells(first, {0, 0, 0, 0, 0, 0, 0, 0, 0}) == 0);
    CHECK(MixedCells(first, {255, 255, 0, 255, 255, 0, 0, 0, 0}) == 0);
    // One corner is enough, each of the four, and with the smallest and the largest value.
    for (const std::size_t corner : {0U, 1U, 3U, 4U}) {
        CAPTURE(corner);
        std::vector<std::uint8_t> blend(9, 0);
        blend[corner] = 1;
        CHECK(MixedCells(first, blend) == 1);
        blend.assign(9, 255);
        blend[corner] = 254;
        CHECK(MixedCells(first, blend) == 1);
    }
    // The other values are not of the cell.
    CHECK(MixedCells(first, {0, 0, 9, 0, 0, 9, 9, 9, 9}) == 0);
    CHECK(MixedCells(first, {255, 255, 9, 255, 255, 9, 9, 9, 9}) == 0);

    // Without an upper texture, no cell mixes, whatever the blend.
    CHECK(MixedCells(std::vector<std::uint8_t>(9, kNone), std::vector<std::uint8_t>(9, 100)) == 0);
    // The last column and the last row are not drawn: of the nine cells, four.
    CHECK(MixedCells(std::vector<std::uint8_t>(9, 7), std::vector<std::uint8_t>(9, 100)) == 4);
}

TEST_CASE("[0010-CA-12] the name of the count of a texture gives its layer and its number back, in the order "
          "of the numbers, and any other name gives nothing") {
    CHECK(GroundTextureCountName({.layer = GroundLayer::Lower, .number = 5}) == "lower texture 005");
    CHECK(GroundTextureCountName({.layer = GroundLayer::Upper, .number = 13}) == "upper texture 013");
    CHECK(GroundTextureCountName({.layer = GroundLayer::Upper, .number = 255}) == "upper texture 255");
    std::string before;
    for (const GroundLayer layer : {GroundLayer::Lower, GroundLayer::Upper}) {
        for (std::uint32_t number = 0; number < 256; ++number) {
            const GroundTexture texture{.layer = layer, .number = static_cast<std::uint8_t>(number)};
            const std::string name = GroundTextureCountName(texture);
            CAPTURE(name);
            CHECK(before < name);
            CHECK(GroundTextureOfCount(name) == texture);
            before = name;
        }
    }
    for (const std::string other : {"",
                                    "5",
                                    "005",
                                    "mixed cells",
                                    "lower texture",
                                    "lower texture ",
                                    "lower texture 5",
                                    "lower texture 05",
                                    "lower texture 0005",
                                    "lower texture 256",
                                    "lower texture 300",
                                    "lower texture  05",
                                    "lower texture +05",
                                    "lower texture -05",
                                    "lower texture 0x5",
                                    "Lower texture 005",
                                    "lower texture 005 ",
                                    " lower texture 005",
                                    "middle texture 005",
                                    "upper lower texture 005",
                                    "bits 005"}) {
        CAPTURE(other);
        CHECK(GroundTextureOfCount(other) == std::nullopt);
    }
}

} // namespace
