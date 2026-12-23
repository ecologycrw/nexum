// Fuzz target of the attributes of the maps of the original game (World{N}/EncTerrain{M}.att)
// (cmake/NexumFuzzing.cmake), [0008-CA-07] and [0008-CA-18]: any bytes, read in folders with and without a
// control cell, give the attributes or a refusal with a reason, never a crash. The reading keeps its promises
// (AttributeFile.hpp): it accepts exactly the files whose size, header and cells follow the description, each
// attribute is the low byte of its cell, and the folder changes only the warnings.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "MuImport/Formats/Crypto/Bux.hpp"
#include "MuImport/Formats/Crypto/MapCipher.hpp"

namespace {

using muimport::formats::ReadAttributeFile;
using muimport::formats::SourceAttributes;

// The bytes alone do not say which folder they came from: the first five have a control cell, and the last
// one does not fit in the byte of the header.
constexpr std::array<std::uint32_t, 7> kFolders{1, 2, 3, 4, 5, 31, 300};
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
        if (expected.bytesPerCell == 2 && plain[at + 1] != std::byte{0}) {
            expected.highBytes = true;
        }
    }
    return expected;
}

// The grid and the warnings of a reading: one for the high bytes and one for the map number, where the file
// has them, and at most one more for the control cell, which only the first folders have.
void RequireReadingPromises(const SourceAttributes& read, const Expected& expected, std::uint32_t folder) {
    Require(read.bytesPerCell == expected.bytesPerCell);
    Require(read.cells.size() == muimport::formats::kAttributeCellCount && read.cells == expected.cells);
    Require(std::ranges::none_of(read.warnings, [](const std::string& warning) { return warning.empty(); }));
    const std::size_t sure = (expected.highBytes ? 1U : 0U) + (expected.mapNumber != folder ? 1U : 0U);
    const std::size_t most = sure + (folder <= kLastFolderWithControlCell ? 1U : 0U);
    Require(read.warnings.size() >= sure && read.warnings.size() <= most);
}

} // namespace

extern "C" int LLVMFuzzerTestOneInput(const std::uint8_t* data, std::size_t size) {
    const auto file = std::as_bytes(std::span<const std::uint8_t>(data, size));
    const std::optional<Expected> expected = ExpectedOf(file);
    for (const std::uint32_t folder : kFolders) {
        const auto read = ReadAttributeFile(file, folder);
        Require(read.has_value() == expected.has_value());
        if (read) {
            RequireReadingPromises(*read, *expected, folder);
        } else {
            Require(!read.error().message.empty());
        }
    }
    return 0;
}
