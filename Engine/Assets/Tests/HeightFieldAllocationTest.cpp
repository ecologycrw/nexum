// CA-03 of slice 7, with the rule of ADR 0044 for every format of the cache: the reading of a height grid
// never asks memory for more heights than the bytes that are left can hold. A grid of the largest size, whose
// heights take 64 MiB, declared in a file without its heights is refused with the memory of the reason alone.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/HeightField.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;

// Far more than the reason, a few hundred bytes, and far less than the 64 MiB that the heights would ask for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The column count and the row count, and where the heights start.
constexpr std::size_t kColumnsAt = 48;
constexpr std::size_t kHeightsAt = 52;

void Patch(Bytes& bytes, std::size_t at, std::initializer_list<std::uint8_t> values) {
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
}

} // namespace

TEST_CASE("[0007-CA-03] a grid of 4096 by 4096 without its heights is refused before any memory is asked for "
          "them") {
    nexum::assets::HeightField grid;
    grid.columns = 1;
    grid.rows = 1;
    grid.heights = {0.0F};
    auto written = nexum::assets::WriteHeightField(grid);
    REQUIRE(written.has_value());
    Bytes bytes = std::move(*written);
    // 4096 columns and 4096 rows, 64 MiB of heights, in a file of 52 bytes.
    Patch(bytes, kColumnsAt, {0x00, 0x10, 0x00, 0x10});
    bytes.resize(kHeightsAt);

    AllocationTally tally;
    std::string reason;
    {
        const AllocationCounter counter;
        auto read = nexum::assets::ParseHeightField(bytes);
        tally = counter.Tally();
        if (!read) {
            reason = std::move(read.error().message);
        }
    }
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reason == "the data is cut in the heights: 16777216 items of 4 bytes from byte 52, but the data "
                    "ends at byte 52");
    CHECK(tally.bytes < kMostBytes);
}
