// Fuzz target of the heights of the maps of the original game (World{N}/TerrainHeight.OZB)
// (cmake/NexumFuzzing.cmake), [0007-CA-05] and [0007-CA-10]: any bytes, read in each of the three modes that
// a folder may give, give the heights or a refusal with a reason, never a crash. The heights keep the
// promises of the reading (HeightFile.hpp), and are converted, written as the height grid of the engine and
// read back, which must give the same grid. The conversion of the whole file, as the commands of the importer
// run it (FileConversion.hpp), gives the same grid with the warnings of the reading, or a failure with the
// reason of the refusal.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Convert/HeightConversion.hpp"
#include "MuImport/Formats/Height/HeightFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using muimport::formats::HeightMode;
using muimport::formats::SourceHeights;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;

// Every mode: the bytes alone do not say which folder they came from.
constexpr std::array kModes{HeightMode::EightBits, HeightMode::EightBitsTimesThree,
                            HeightMode::TwentyFourBits};

// The most warnings a reading gives: the bytes after the heights, the header and the single height.
constexpr std::size_t kMostWarnings = 3;

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// The lowest and the highest height of a mode (HeightFile.hpp): a byte from 0 to 255, times 1.5 or 3.0; or a
// number of 24 bits, minus 500.
struct HeightRange {
    float lowest = 0.0F;
    float highest = 0.0F;
};

[[nodiscard]] HeightRange RangeOf(HeightMode mode) {
    switch (mode) {
    case HeightMode::EightBitsTimesThree:
        return {.lowest = 0.0F, .highest = 255.0F * 3.0F};
    case HeightMode::TwentyFourBits:
        return {.lowest = -500.0F, .highest = 16'777'215.0F - 500.0F};
    case HeightMode::EightBits:
        break;
    }
    return {.lowest = 0.0F, .highest = 255.0F * 1.5F};
}

[[nodiscard]] std::size_t FileSizeOf(HeightMode mode) {
    return mode == HeightMode::TwentyFourBits ? muimport::formats::kTwentyFourBitHeightFileSize
                                              : muimport::formats::kEightBitHeightFileSize;
}

// What a reading that `mode` accepted promises: the mode, one height for each cell of the grid, each between
// the lowest and the highest of the mode, and at most kMostWarnings warnings, each with its text, of which
// there is at least one when bytes follow the heights.
void RequireReadingPromises(const SourceHeights& read, HeightMode mode, std::size_t fileSize) {
    Require(read.mode == mode);
    Require(read.heights.size() == muimport::formats::kHeightCellCount);
    const HeightRange range = RangeOf(mode);
    Require(std::ranges::all_of(
        read.heights, [range](float height) { return height >= range.lowest && height <= range.highest; }));
    Require(read.warnings.size() <= kMostWarnings);
    Require(std::ranges::none_of(read.warnings, [](const std::string& warning) { return warning.empty(); }));
    Require(fileSize == FileSizeOf(mode) || !read.warnings.empty());
}

// Reads `file` in `mode`; converts, writes and reads back the heights it gives; and checks the conversion of
// the whole file against them.
void CheckMode(std::span<const std::byte> file, HeightMode mode, const nexum::core::Sha256Digest& source) {
    auto read = muimport::formats::ReadHeightFile(file, mode);
    const muimport::convert::ConvertedFile whole =
        muimport::convert::ConvertFile(muimport::convert::HeightKindOf(mode), file, source);
    // Only a file smaller than the size of its mode is refused, and the conversion fails with the reason.
    Require(read.has_value() == (file.size() >= FileSizeOf(mode)));
    if (!read) {
        Require(!read.error().message.empty());
        Require(whole.outcome == CacheOutcome::Failed && whole.resultKind == CacheResultKind::None &&
                whole.result.empty() && whole.messages == std::vector{read.error().message});
        return;
    }
    RequireReadingPromises(*read, mode, file.size());

    const std::vector<std::string> warnings = read->warnings;
    const std::vector<float> heights = read->heights;
    const nexum::assets::HeightField converted = muimport::convert::ConvertHeights(std::move(*read), source);
    Require(converted.conversionVersion == muimport::convert::kConversionVersion &&
            converted.source == source);
    Require(std::size_t{converted.columns} == muimport::formats::kHeightGridSide &&
            std::size_t{converted.rows} == muimport::formats::kHeightGridSide &&
            converted.heights == heights);
    const auto written = nexum::assets::WriteHeightField(converted);
    Require(written.has_value());
    const auto readBack = nexum::assets::ParseHeightField(*written);
    Require(readBack.has_value() && *readBack == converted);
    Require(whole.outcome == CacheOutcome::Converted && whole.resultKind == CacheResultKind::HeightField &&
            whole.result == *written && whole.messages == warnings);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const nexum::core::Sha256Digest source = nexum::core::Sha256Of(file);
    for (const HeightMode mode : kModes) {
        CheckMode(file, mode, source);
    }
    return 0;
}
