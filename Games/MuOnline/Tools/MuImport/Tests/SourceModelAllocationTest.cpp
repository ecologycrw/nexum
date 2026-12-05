// CA-05 of slice 3: the reading of the body of a model reserves nothing for a count before checking it
// against the bytes that are left. A count that would ask for hundreds of kilobytes in a body of 398 bytes is
// refused with the memory of the reason and of the few parts read before it.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "MuImport/Formats/Model/SourceModel.hpp"
#include "SyntheticModel.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;

// Far more than the reason and the parts read before the count, a few hundred bytes, and far less than what
// the counts below would ask for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The synthetic body with the 2 bytes at `offset` changed to `value`, the lowest first.
[[nodiscard]] Bytes SyntheticWith(std::size_t offset, std::uint16_t value) {
    Bytes body = muimport::tests::SyntheticModelBody();
    body[offset] = static_cast<std::byte>(value & 0xFFU);
    body[offset + 1] = static_cast<std::byte>(value >> 8U);
    return body;
}

struct Reading {
    AllocationTally tally;
    std::string reason;
};

[[nodiscard]] Reading Read(const Bytes& body) {
    Reading reading;
    {
        const AllocationCounter counter;
        auto model = muimport::formats::ReadModelBody(body);
        reading.tally = counter.Tally();
        if (!model) {
            reading.reason = std::move(model.error().message);
        }
    }
    return reading;
}

} // namespace

TEST_CASE(
    "[0003-CA-05] a count of vertices larger than the body is refused before any memory is asked for it") {
    // 15,000 vertices of 16 bytes, the limit of the original game, from the byte 48 of a body of 398 bytes.
    const Reading reading = Read(SyntheticWith(38, 15'000));
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "in the body, the data is cut in the vertices of mesh 0: 15000 items of 16 bytes from byte 48, "
          "but the data ends at byte 398");
    CHECK(reading.tally.bytes < kMostBytes);
}

TEST_CASE("[0003-CA-05] a count of keys larger than the body is refused before any memory is asked for it") {
    // 32,767 keys in the first action, and 2 in the second: 32,769 keys of 24 bytes for the bone 0.
    const Reading reading = Read(SyntheticWith(236, 32'767));
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "in the body, the data is cut in the keys of bone 0: 32769 items of 24 bytes from byte 301, "
          "but the data ends at byte 398");
    CHECK(reading.tally.bytes < kMostBytes);
}
