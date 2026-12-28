// Fuzz target of the attributes of the maps of the original game (World{N}/EncTerrain{M}.att)
// (cmake/NexumFuzzing.cmake), [0008-CA-07] and [0008-CA-18]: any bytes, read in folders with and without a
// control cell, give the attributes or a refusal with a reason, never a crash. The reading keeps its promises
// (AttributeFile.hpp): it accepts exactly the files whose size, header and cells follow the description, each
// attribute is the low byte of its cell, and the numbers of its path change only the warnings, which say that
// the original game closes only on the files that it opens. The attributes are
// converted, written as the cell grid of the engine and read back, which must give the same grid. The
// conversion of the whole file, as the commands of the importer run it (FileConversion.hpp), gives the same
// grid with the warnings of the reading and its counts, the bytes per cell and the cells that each rule of
// walking of MU lets be walked on, or a failure with the reason of the refusal.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "MuImport/Convert/AttributeConversion.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/FileConversion.hpp"
#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using muimport::convert::ConvertedFile;
using muimport::formats::AttributeFileNumbers;
using muimport::formats::ReadAttributeFile;
using muimport::formats::SourceAttributes;
using nexum::assets::CacheCount;
using nexum::assets::CacheOutcome;
using nexum::assets::CacheResultKind;

// A path, and whether the original game opens its file.
struct FuzzedPath {
    AttributeFileNumbers numbers;
    bool opened = false;
};

// The bytes alone do not say which path they came from: the first five folders have a control cell, the 300
// does not fit in the byte of the header, and only the 312 is a file of a state that the original game opens.
constexpr std::array kPaths{
    FuzzedPath{.numbers = {.folder = 1, .file = 1}, .opened = true},
    FuzzedPath{.numbers = {.folder = 1, .file = 7}, .opened = false},
    FuzzedPath{.numbers = {.folder = 2, .file = 2}, .opened = true},
    FuzzedPath{.numbers = {.folder = 3, .file = 3}, .opened = true},
    FuzzedPath{.numbers = {.folder = 4, .file = 4}, .opened = true},
    FuzzedPath{.numbers = {.folder = 5, .file = 5}, .opened = true},
    FuzzedPath{.numbers = {.folder = 31, .file = 312}, .opened = true},
    FuzzedPath{.numbers = {.folder = 300, .file = 9}, .opened = false},
};
constexpr std::uint32_t kLastFolderWithControlCell = 5;

// A broken promise stops the program, which libFuzzer and the test of the seeds report as a failure.
void Require(bool promise) {
    if (!promise) {
        std::abort();
    }
}

// What the description gives for the bytes of a file, written apart from the reader.
struct Expected {
    std::uint8_t mapNumber = 0;
    std::uint8_t bytesPerCell = 1;
    std::vector<std::uint8_t> cells;
    std::uint64_t clientWalks = 0;
    std::uint64_t serverWalks = 0;
    bool highBytes = false;
};

// Nothing for a file that the reading refuses.
[[nodiscard]] std::optional<Expected> ExpectedOf(std::span<const std::byte> file) {
    if (file.size() != 65'540 && file.size() != 131'076) {
        return std::nullopt;
    }
    std::vector<std::byte> plain(file.begin(), file.end());
    muimport::formats::DecryptMapCipher(plain);
    muimport::formats::ApplyBuxContinuous(plain);
    if (plain[0] != std::byte{0} || plain[2] != std::byte{255} || plain[3] != std::byte{255}) {
        return std::nullopt;
    }
    Expected expected;
    expected.mapNumber = std::to_integer<std::uint8_t>(plain[1]);
    expected.bytesPerCell = file.size() == 65'540 ? 1 : 2;
    for (std::size_t at = 4; at < plain.size(); at += expected.bytesPerCell) {
        const auto low = std::to_integer<std::uint8_t>(plain[at]);
        if (low > 127) {
            return std::nullopt;
        }
        expected.cells.push_back(low);
        // Of the attributes of a file, only no passage (4), no ground (8) and water (16) stop the client, and
        // everything but the safe zone (1) stops the server.
        expected.clientWalks += (low & 0x1CU) == 0 ? 1U : 0U;
        expected.serverWalks += low <= 1 ? 1U : 0U;
        if (expected.bytesPerCell == 2 && plain[at + 1] != std::byte{0}) {
            expected.highBytes = true;
        }
    }
    return expected;
}

// The grid and the warnings of a reading: one for the high bytes and one for the map number, where the file
// has them, and at most one more for the control cell, which only the first folders have. The last two end
// with what the original game does with the file.
void RequireReadingPromises(const SourceAttributes& read, const Expected& expected, const FuzzedPath& path) {
    const std::uint32_t folder = path.numbers.folder;
    Require(read.bytesPerCell == expected.bytesPerCell);
    Require(read.cells.size() == muimport::formats::kAttributeCellCount && read.cells == expected.cells);
    Require(std::ranges::none_of(read.warnings, [](const std::string& warning) { return warning.empty(); }));
    const std::size_t sure = (expected.highBytes ? 1U : 0U) + (expected.mapNumber != folder ? 1U : 0U);
    const std::size_t most = sure + (folder <= kLastFolderWithControlCell ? 1U : 0U);
    Require(read.warnings.size() >= sure && read.warnings.size() <= most);
    const std::string_view end =
        path.opened ? "the original game closes on this file" : "the original game never opens this file";
    Require(std::all_of(read.warnings.begin() + (expected.highBytes ? 1 : 0), read.warnings.end(),
                        [end](const std::string& warning) { return warning.ends_with(end); }));
}

// The attributes of a reading, converted, written and read back: the bytes of the cell grid of the engine,
// with the cells that the description gives.
[[nodiscard]] std::vector<std::byte> WrittenGrid(SourceAttributes read, const Expected& expected,
                                                 const nexum::core::Sha256Digest& source) {
    const nexum::assets::CellField grid = muimport::convert::ConvertAttributes(std::move(read), source);
    Require(grid.conversionVersion == muimport::convert::kConversionVersion && grid.source == source);
    Require(grid.columns == 256 && grid.rows == 256 && grid.cells == expected.cells);
    auto written = nexum::assets::WriteCellField(grid);
    Require(written.has_value());
    const auto readBack = nexum::assets::ParseCellField(*written);
    Require(readBack.has_value() && *readBack == grid);
    return std::move(*written);
}

// The conversion of the whole file at a path whose reading gave `warnings`: the bytes of the same grid and
// its three counts.
void RequireConverted(const ConvertedFile& whole, const std::vector<std::byte>& grid,
                      const std::vector<std::string>& warnings, const Expected& expected) {
    Require(whole.outcome == CacheOutcome::Converted && whole.resultKind == CacheResultKind::CellField);
    Require(whole.result == grid && whole.messages == warnings);
    Require(whole.counts ==
            std::vector<CacheCount>{{.name = "bytes per cell", .value = expected.bytesPerCell},
                                    {.name = "client walks", .value = expected.clientWalks},
                                    {.name = "server walks", .value = expected.serverWalks}});
}

// The conversion of a file that the reading refuses with `reason`: a failure, without a result.
void RequireFailed(const ConvertedFile& whole, const std::string& reason) {
    Require(!reason.empty());
    Require(whole.outcome == CacheOutcome::Failed && whole.resultKind == CacheResultKind::None);
    Require(whole.result.empty() && whole.counts.empty() && whole.messages == std::vector{reason});
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const nexum::core::Sha256Digest source = nexum::core::Sha256Of(file);
    const std::optional<Expected> expected = ExpectedOf(file);
    // The grid does not depend on the path, so it is converted apart only once.
    std::optional<std::vector<std::byte>> grid;
    for (const FuzzedPath& path : kPaths) {
        const auto read = ReadAttributeFile(file, path.numbers);
        const ConvertedFile whole = muimport::convert::ConvertAttributeFile(file, path.numbers, source);
        Require(read.has_value() == expected.has_value());
        if (!read) {
            RequireFailed(whole, read.error().message);
            continue;
        }
        RequireReadingPromises(*read, *expected, path);
        if (!grid) {
            grid = WrittenGrid(*read, *expected, source);
        }
        RequireConverted(whole, *grid, read->warnings, *expected);
    }
    return 0;
}
