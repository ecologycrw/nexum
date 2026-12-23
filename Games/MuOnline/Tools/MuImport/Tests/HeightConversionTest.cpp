// The conversion of the heights of a map (CA-06 of slice 7, the plan of slice 7, "As alturas no muimport"):
// the heights that the reading gives become the height grid of the engine, of 256 × 256, with the conversion
// version of the importer and the SHA-256 of the whole file, and the grid written in the cache is read again
// the same. Each mode of the folder has its kind of file, whose converted file counts the bits of the mode,
// and a refused reading is a failure. The files are the two synthetic files of the knowledge center
// (KnowledgeCenterHeights.hpp).
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterHeights.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertedFile;
using muimport::convert::ConvertFile;
using muimport::convert::ConvertHeights;
using muimport::convert::HeightKindOf;
using muimport::convert::HeightModeOf;
using muimport::convert::kConversionVersion;
using muimport::convert::SourceKind;
using muimport::formats::HeightMode;
using muimport::formats::ReadHeightFile;
using muimport::formats::SourceHeights;
using muimport::tests::EightBitVectorFile;
using muimport::tests::kCells;
using muimport::tests::kEightBitSize;
using muimport::tests::TwentyFourBitVectorFile;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;
using nexum::assets::HeightField;
using nexum::core::Sha256Of;

// The bytes of a grid of 256 × 256: the header of 52 bytes and 4 for each height.
constexpr std::size_t kGridFileSize = 262'196;

// The warning of the files of the knowledge center, whose bytes 4 and 5 are not "BM".
constexpr std::string_view kNotBmpWarning = "the header is not the one of a BMP: the bytes 4 and 5 are not "
                                            "\"BM\", and the folder alone decides how the file is read";

// The SHA-256 of the two files of the knowledge center ("Vetores").
constexpr std::string_view kEightBitHash = "3a018726f32e2a44ecba1799369b28539f8ba0c732bd398be2708ff8a3aa6883";
constexpr std::string_view kTwentyFourBitHash =
    "0af2dbce45effff133294d58c0d3f78ac0d1f6f27b7f0c80309113740cb741c0";

[[nodiscard]] SourceHeights Read(const Bytes& file, HeightMode mode) {
    auto read = ReadHeightFile(file, mode);
    REQUIRE(read.has_value());
    return std::move(*read);
}

[[nodiscard]] ConvertedFile Converted(const Bytes& file, HeightMode mode) {
    return ConvertFile(HeightKindOf(mode), file, Sha256Of(file));
}

// The grid that a converted file keeps, read again from its bytes, which have a single way to be written.
[[nodiscard]] HeightField GridOf(const ConvertedFile& converted) {
    REQUIRE(converted.outcome == CacheOutcome::Converted);
    REQUIRE(converted.resultKind == CacheResultKind::HeightField);
    auto grid = nexum::assets::ParseHeightField(converted.result);
    REQUIRE(grid.has_value());
    CHECK(nexum::assets::WriteHeightField(*grid).value() == converted.result);
    return std::move(*grid);
}

struct Example {
    Bytes file;
    HeightMode mode;
    std::string_view hash;
    // The bits per cell of the mode, the count of the converted file.
    std::uint64_t bits;
};

[[nodiscard]] std::array<Example, 3> KnowledgeCenterExamples() {
    return {
        Example{
            .file = EightBitVectorFile(), .mode = HeightMode::EightBits, .hash = kEightBitHash, .bits = 8},
        Example{.file = EightBitVectorFile(),
                .mode = HeightMode::EightBitsTimesThree,
                .hash = kEightBitHash,
                .bits = 8},
        Example{.file = TwentyFourBitVectorFile(),
                .mode = HeightMode::TwentyFourBits,
                .hash = kTwentyFourBitHash,
                .bits = 24}};
}

TEST_CASE("[0007-CA-06] the heights read become a grid of 256 × 256, in their order, with the conversion "
          "version and the SHA-256 of the file") {
    const Bytes file = EightBitVectorFile();
    const nexum::core::Sha256Digest source = Sha256Of(file);
    const SourceHeights read = Read(file, HeightMode::EightBits);

    const HeightField grid = ConvertHeights(read, source);
    CHECK(grid.columns == 256);
    CHECK(grid.rows == 256);
    CHECK(grid.conversionVersion == kConversionVersion);
    CHECK(grid.source == source);
    CHECK(grid.heights == read.heights);
    // The cell (1, 1) of the plan, 6.0 in the reading, is the cell y × columns + x of the grid.
    CHECK(grid.heights[(1 * grid.columns) + 1] == 6.0F);
    CHECK(grid.heights[kCells - 1] == 378.0F);
}

TEST_CASE("[0007-CA-06] each mode converts the file of its folder to the grid of its heights, which is read "
          "again the same") {
    for (const Example& example : KnowledgeCenterExamples()) {
        CAPTURE(static_cast<int>(example.mode));
        const ConvertedFile converted = Converted(example.file, example.mode);
        CHECK(converted.result.size() == kGridFileSize);
        CHECK(converted.messages == std::vector<std::string>{std::string(kNotBmpWarning)});
        // The bits of the mode, the one count of the heights in the index.
        CHECK(converted.counts == std::vector<CacheCount>{CacheCount{.name = "bits", .value = example.bits}});

        const HeightField grid = GridOf(converted);
        CHECK(grid.conversionVersion == kConversionVersion);
        CHECK(nexum::core::ToString(grid.source) == example.hash);
        CHECK(grid.columns == 256);
        CHECK(grid.rows == 256);
        CHECK(grid.heights == Read(example.file, example.mode).heights);

        // The start of the file is enough to know where the grid came from.
        const auto origin = nexum::assets::ParseHeightFieldOrigin(converted.result);
        REQUIRE(origin.has_value());
        CHECK(origin->conversionVersion == kConversionVersion);
        CHECK(nexum::core::ToString(origin->source) == example.hash);
    }

    // The heights of the examples of the knowledge center and of the plan, in the grid read again.
    const HeightField eightBits = GridOf(Converted(EightBitVectorFile(), HeightMode::EightBits));
    CHECK(eightBits.heights[1] == 1.5F);
    CHECK(eightBits.heights[257] == 6.0F);
    CHECK(eightBits.heights[65'535] == 378.0F);
    const HeightField timesThree = GridOf(Converted(EightBitVectorFile(), HeightMode::EightBitsTimesThree));
    CHECK(timesThree.heights[1] == 3.0F);
    CHECK(timesThree.heights[257] == 12.0F);
    CHECK(timesThree.heights[65'535] == 756.0F);
    const HeightField twentyFourBits =
        GridOf(Converted(TwentyFourBitVectorFile(), HeightMode::TwentyFourBits));
    CHECK(twentyFourBits.heights[0] == -500.0F);
    CHECK(twentyFourBits.heights[1'000] == 500.0F);
    CHECK(twentyFourBits.heights[65'535] == 1'547.0F);
}

TEST_CASE("[0007-CA-06] the warnings of the reading are the messages of the converted file, in their order") {
    // Two bytes after the heights, a header that is not the one of a BMP and a single height: every warning.
    const Bytes file(kEightBitSize + 2);
    const ConvertedFile converted = Converted(file, HeightMode::EightBits);
    CHECK(converted.messages == Read(file, HeightMode::EightBits).warnings);
    CHECK(converted.messages ==
          std::vector<std::string>{
              "the file has 2 bytes after the heights, from byte 66620, which the reading ignores",
              std::string(kNotBmpWarning), "every one of the 65536 cells has the height 0"});
    const HeightField grid = GridOf(converted);
    CHECK(grid.heights == std::vector<float>(kCells, 0.0F));
    CHECK(grid.source == Sha256Of(file));
}

TEST_CASE("[0007-CA-06] a height file that the reading refuses fails, with the reason and no result") {
    for (const Example& example : KnowledgeCenterExamples()) {
        CAPTURE(static_cast<int>(example.mode));
        Bytes cut = example.file;
        cut.pop_back();
        const ConvertedFile converted = Converted(cut, example.mode);
        // Never refused as the original game refuses: the report of the heights has no such outcome.
        CHECK(converted.outcome == CacheOutcome::Failed);
        CHECK(converted.resultKind == CacheResultKind::None);
        CHECK(converted.result.empty());
        CHECK(converted.messages ==
              std::vector<std::string>{ReadHeightFile(cut, example.mode).error().message});
        CHECK(converted.counts.empty());
    }
    CHECK(Converted(Bytes{}, HeightMode::EightBits).messages ==
          std::vector<std::string>{"the file has 0 bytes, and a height file of 8 bits needs at least 66620: "
                                   "1084 before the heights and 1 for each of the 65536 cells"});
    // A file of 8 bits in a folder of 24 bits is too small.
    CHECK(Converted(EightBitVectorFile(), HeightMode::TwentyFourBits).outcome == CacheOutcome::Failed);
}

TEST_CASE("[0007-CA-06] each mode of the folder has its kind of heights, and the other kinds have no mode") {
    for (const HeightMode mode :
         {HeightMode::EightBits, HeightMode::EightBitsTimesThree, HeightMode::TwentyFourBits}) {
        CAPTURE(static_cast<int>(mode));
        CHECK(HeightModeOf(HeightKindOf(mode)) == std::optional<HeightMode>(mode));
    }
    CHECK(HeightKindOf(HeightMode::EightBits) == SourceKind::EightBitHeights);
    CHECK(HeightKindOf(HeightMode::EightBitsTimesThree) == SourceKind::EightBitHeightsTimesThree);
    CHECK(HeightKindOf(HeightMode::TwentyFourBits) == SourceKind::TwentyFourBitHeights);
    for (const SourceKind other : {SourceKind::Model, SourceKind::JpegTexture, SourceKind::TgaTexture}) {
        CAPTURE(static_cast<int>(other));
        CHECK_FALSE(HeightModeOf(other).has_value());
    }
}

} // namespace
