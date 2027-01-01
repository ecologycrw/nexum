// Fuzz target of the ground of the maps of the original game (World{N}/EncTerrain{N}.map)
// (cmake/NexumFuzzing.cmake), for CA-10, CA-12 and CA-25 of slice 10: any bytes give the ground or a refusal
// with a reason, never a crash. The input goes through the conversion of a whole file, as the commands of the
// importer run it (FileConversion.hpp), which reads it, converts the ground and writes the tile grid of the
// engine; and the grid is read back from its bytes. So the reading and the conversion keep their promises
// (GroundFile.hpp and GroundConversion.hpp): they accept exactly the files with the right size and the map
// number of their folder; every byte of the three layers is in the grid as the file has it; the messages say
// how many cells have a number of no texture and which is the first; and the counts are the ones of a count
// made apart. A refusal is a failure with its reason, without a result.
//
// The reading refuses every size but one before anything else, and few of the bytes that the fuzzer makes
// have it. So an input of another size is refused, and then it is spread over the contents of a whole file,
// which is encrypted and read. The seeds of this second reading have only a few bytes.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertedFile;
using muimport::convert::ConvertGroundFile;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;

constexpr std::size_t kSize = 196'610;
constexpr std::size_t kSide = 256;
constexpr std::size_t kCells = 65'536;
// The first byte of each layer.
constexpr std::size_t kLowerStart = 2;
constexpr std::size_t kUpperStart = 65'538;
constexpr std::size_t kBlendStart = 131'074;

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// The number at `at` of the plain contents of a file.
[[nodiscard]] std::uint8_t NumberAt(const Bytes& plain, std::size_t at) {
    return std::to_integer<std::uint8_t>(plain[at]);
}

// The SHA-256 that the conversion is given and keeps in the grid. It is the one of the start of the file, and
// not of all of it, as the importer gives: the conversion never compares them, and the one of the whole file
// takes most of the time of a run.
[[nodiscard]] nexum::core::Sha256Digest SourceOf(std::span<const std::byte> file) {
    return nexum::core::Sha256Of(file.first(std::min<std::size_t>(file.size(), 64)));
}

// The file is refused with this reason: a failure, without a result.
void RequireRefused(std::span<const std::byte> file, std::uint32_t folder, const std::string& reason) {
    const ConvertedFile refused = ConvertGroundFile(file, folder, SourceOf(file));
    Require(refused.outcome == CacheOutcome::Failed && refused.resultKind == CacheResultKind::None);
    Require(refused.result.empty() && refused.counts.empty() && refused.messages == std::vector{reason});
}

// Every value of a layer is the byte of the file, from `start` on.
void RequireLayer(const std::vector<std::uint8_t>& layer, const Bytes& plain, std::size_t start) {
    Require(std::ranges::equal(std::as_bytes(std::span(layer)), std::span(plain).subspan(start, kCells)));
}

// The warning of the numbers of no texture in the layer from `start` on, written apart from the reader:
// nothing without one of them. `none` is the number that means no texture, in the only layer that has it.
[[nodiscard]] std::optional<std::string> ExpectedWarning(const Bytes& plain, std::size_t start,
                                                         const std::string& name,
                                                         std::optional<std::uint8_t> none) {
    std::size_t bad = 0;
    std::size_t first = 0;
    for (std::size_t cell = kCells; cell-- > 0;) {
        const std::uint8_t number = NumberAt(plain, start + cell);
        if (number >= 30 && number != none) {
            ++bad;
            first = cell;
        }
    }
    if (bad == 0) {
        return std::nullopt;
    }
    return "the " + name + " layer has " + std::to_string(bad) + (bad == 1 ? " cell" : " cells") +
           " with a number that is not a texture (0 to 29)" + (none ? " or none (255)" : "") +
           ": the first is (" + std::to_string(first % 256) + ", " + std::to_string(first / 256) +
           "), with " + std::to_string(NumberAt(plain, start + first));
}

// The counts of the cells of each number of the layer from `start` on, written apart from the conversion.
void AddExpectedCounts(std::vector<CacheCount>& counts, const Bytes& plain, std::size_t start,
                       const std::string& name) {
    std::array<std::uint64_t, 256> cells{};
    for (std::size_t cell = 0; cell < kCells; ++cell) {
        ++cells[NumberAt(plain, start + cell)];
    }
    for (std::size_t number = 0; number < cells.size(); ++number) {
        if (cells[number] > 0) {
            // Three digits: the number after 1000, without its first digit.
            const std::string digits = std::to_string(1'000 + number).substr(1);
            counts.push_back({.name = name + digits, .value = cells[number]});
        }
    }
}

// The cells where the original game draws the upper texture over the lower one, written apart from the
// conversion: the cell has an upper texture, and its four corners are neither all 0 nor all 255.
[[nodiscard]] std::uint64_t ExpectedMixedCells(const Bytes& plain) {
    std::uint64_t mixed = 0;
    for (std::size_t cell = 0; cell < kCells - kSide; ++cell) {
        if (cell % kSide == kSide - 1 || NumberAt(plain, kUpperStart + cell) == 255) {
            continue;
        }
        const std::size_t corner = kBlendStart + cell;
        const std::array corners{plain[corner], plain[corner + 1], plain[corner + kSide],
                                 plain[corner + kSide + 1]};
        const auto zeros = std::ranges::count(corners, std::byte{0});
        const auto wholes = std::ranges::count(corners, std::byte{255});
        mixed += zeros != 4 && wholes != 4 ? 1U : 0U;
    }
    return mixed;
}

[[nodiscard]] std::vector<CacheCount> ExpectedCounts(const Bytes& plain) {
    std::vector<CacheCount> counts;
    AddExpectedCounts(counts, plain, kLowerStart, "lower texture ");
    counts.push_back({.name = "mixed cells", .value = ExpectedMixedCells(plain)});
    AddExpectedCounts(counts, plain, kUpperStart, "upper texture ");
    return counts;
}

// The warnings of a file whose plain contents are `plain`, in their order.
[[nodiscard]] std::vector<std::string> ExpectedWarnings(const Bytes& plain) {
    std::vector<std::string> warnings;
    if (const std::uint8_t version = NumberAt(plain, 0); version != 0) {
        warnings.push_back("byte 0 of the header, the version, is " + std::to_string(version) +
                           ", and a ground file has 0: the original game ignores it");
    }
    if (const auto lower = ExpectedWarning(plain, kLowerStart, "lower", std::nullopt); lower) {
        warnings.push_back(*lower);
    }
    if (const auto upper = ExpectedWarning(plain, kUpperStart, "upper", std::uint8_t{255}); upper) {
        warnings.push_back(*upper);
    }
    return warnings;
}

// A file whose plain contents are `plain`, in its own folder and in another: the next one, or one whose
// number has the same lowest byte, as the version of the file says.
void RequireConverted(std::span<const std::byte> file, const Bytes& plain) {
    const std::uint32_t mapNumber = NumberAt(plain, 1);
    const std::uint32_t other = mapNumber + (NumberAt(plain, 0) % 2 == 0 ? 256 : 1);
    RequireRefused(file, other,
                   "the header gives the map number " + std::to_string(mapNumber) +
                       ", and the folder gives " + std::to_string(other) +
                       ": the original game closes on this file");

    const ConvertedFile converted = ConvertGroundFile(file, mapNumber, SourceOf(file));
    Require(converted.outcome == CacheOutcome::Converted);
    Require(converted.resultKind == CacheResultKind::TileField);
    Require(converted.messages == ExpectedWarnings(plain));
    Require(converted.counts == ExpectedCounts(plain));

    const auto grid = nexum::assets::ParseTileField(converted.result);
    Require(grid.has_value());
    Require(grid->conversionVersion == muimport::convert::kConversionVersion);
    Require(grid->source == SourceOf(file));
    Require(grid->columns == kSide && grid->rows == kSide);
    RequireLayer(grid->lower, plain, kLowerStart);
    RequireLayer(grid->upper, plain, kUpperStart);
    RequireLayer(grid->blend, plain, kBlendStart);
}

// The plain contents of a whole file: the first two bytes of the input are the header, and the others go
// again and again over the three layers. The input has at least three bytes.
[[nodiscard]] Bytes Spread(std::span<const std::byte> input) {
    Bytes plain(kSize);
    std::ranges::copy(input.first(2), plain.begin());
    const auto values = input.subspan(2);
    for (std::size_t at = 2; at < kSize; at += values.size()) {
        std::ranges::copy(values.first(std::min(values.size(), kSize - at)),
                          plain.begin() + static_cast<std::ptrdiff_t>(at));
    }
    return plain;
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto input = std::as_bytes(std::span<const std::uint8_t>(data, size));
    if (size == kSize) {
        Bytes plain(input.begin(), input.end());
        muimport::formats::DecryptMapCipher(plain);
        RequireConverted(input, plain);
        return 0;
    }
    RequireRefused(input, 1,
                   "the file has " + std::to_string(size) + (size == 1 ? " byte" : " bytes") +
                       ", and a ground file has 196610");
    if (size > 2) {
        const Bytes plain = Spread(input);
        Bytes file = plain;
        muimport::formats::EncryptMapCipher(file);
        RequireConverted(file, plain);
    }
    return 0;
}
