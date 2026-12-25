// CA-05 of slice 8, with the rule of ADR 0044 for every format of the cache: the reading of a cell grid never
// asks memory for more cells than the bytes that are left can hold. A grid of the largest size, whose cells
// take 16 MiB, declared in a file without its cells is refused with the memory of the reason alone.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/CellField.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

// Far more than the reason, a few hundred bytes, and far less than the 16 MiB that the cells would ask for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

} // namespace

TEST_CASE("[0008-CA-05] a cell grid of 4096 by 4096 without its cells is refused before any memory is asked "
          "for them") {
    nexum::assets::CellField grid;
    grid.columns = 1;
    grid.rows = 1;
    grid.cells = {0};
    auto written = nexum::assets::WriteCellField(grid);
    REQUIRE(written.has_value());
    std::vector<std::byte> bytes = std::move(*written);
    // 4096 columns, at 48, and 4096 rows, at 50, in a file that ends with its header, at 52.
    bytes.at(48) = std::byte{0x00};
    bytes.at(49) = std::byte{0x10};
    bytes.at(50) = std::byte{0x00};
    bytes.at(51) = std::byte{0x10};
    bytes.resize(52);

    AllocationTally tally;
    std::string reason;
    {
        const AllocationCounter counter;
        auto read = nexum::assets::ParseCellField(bytes);
        tally = counter.Tally();
        if (!read) {
            reason = std::move(read.error().message);
        }
    }
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reason ==
          "the data is cut in the cells: 16777216 bytes from byte 52, but the data ends at byte 52");
    CHECK(tally.bytes < kMostBytes);
}
