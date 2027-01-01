// CA-11 of slice 10, with the rule of ADR 0044 for every format of the cache: the reading of a tile grid
// never asks memory for more than the bytes that are left can hold. A grid of the largest size, whose three
// parts take 48 MiB, declared in a file without them is refused with the memory of the reason alone, and so
// is a file cut in a later part or with bytes left over: the parts before it ask for none.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/TileField.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

// Far more than the reason, a few hundred bytes, and far less than one part of the grids below.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The bytes of a grid of 256 by 256, whose parts have 65,536 bytes each.
constexpr std::size_t kCells = std::size_t{256} * 256;

[[nodiscard]] std::vector<std::byte> LargeGridBytes() {
    nexum::assets::TileField grid;
    grid.columns = 256;
    grid.rows = 256;
    grid.lower.assign(kCells, 1);
    grid.upper.assign(kCells, nexum::assets::kNoUpperTile);
    grid.blend.assign(kCells, 0);
    auto written = nexum::assets::WriteTileField(grid);
    REQUIRE(written.has_value());
    return std::move(*written);
}

struct Reading {
    // Empty if the grid is read.
    std::string reason;
    AllocationTally tally;
};

[[nodiscard]] Reading ReadCounted(std::span<const std::byte> bytes) {
    Reading reading;
    const AllocationCounter counter;
    auto read = nexum::assets::ParseTileField(bytes);
    reading.tally = counter.Tally();
    if (!read) {
        reading.reason = std::move(read.error().message);
    }
    return reading;
}

void CheckRefusedWithoutMemory(std::span<const std::byte> bytes, const std::string& reason) {
    const Reading reading = ReadCounted(bytes);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason == reason);
    CHECK(reading.tally.bytes < kMostBytes);
}

} // namespace

TEST_CASE("[0010-CA-11] a tile grid of 4096 by 4096 without its layers is refused before any memory is asked "
          "for them") {
    std::vector<std::byte> bytes = LargeGridBytes();
    // 4096 columns, at 48, and 4096 rows, at 50, in a file that ends with its header, at 52.
    bytes.at(49) = std::byte{0x10};
    bytes.at(51) = std::byte{0x10};
    bytes.resize(52);
    CheckRefusedWithoutMemory(
        bytes,
        "the data is cut in the lower layer: 16777216 bytes from byte 52, but the data ends at byte 52");
}

TEST_CASE("[0010-CA-11] a tile grid cut in a later part, or with bytes left over, asks for no memory for the "
          "parts before it") {
    std::vector<std::byte> bytes = LargeGridBytes();
    constexpr std::size_t kUpperAt = 52 + kCells;
    constexpr std::size_t kBlendAt = kUpperAt + kCells;
    constexpr std::size_t kEnd = kBlendAt + kCells;
    REQUIRE(bytes.size() == kEnd);
    const auto cut = [](const std::string& part, std::size_t at) {
        return "the data is cut in " + part + ": " + std::to_string(kCells) + " bytes from byte " +
               std::to_string(at) + ", but the data ends at byte " + std::to_string(at + kCells - 1);
    };
    CheckRefusedWithoutMemory(std::span(bytes).first(kBlendAt - 1), cut("the upper layer", kUpperAt));
    CheckRefusedWithoutMemory(std::span(bytes).first(kEnd - 1), cut("the blend", kBlendAt));
    bytes.push_back(std::byte{0});
    CheckRefusedWithoutMemory(bytes, "the data has 1 byte too many, from byte " + std::to_string(kEnd));
}

TEST_CASE("[0010-CA-11] a whole tile grid asks for the memory of its three parts, and not for more than its "
          "file has") {
    const std::vector<std::byte> bytes = LargeGridBytes();
    const Reading reading = ReadCounted(bytes);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason.empty());
    // The counter sees the parts, so the refusals above say something.
    CHECK(reading.tally.bytes >= 3 * kCells);
    CHECK(reading.tally.bytes < bytes.size() + kMostBytes);
}
