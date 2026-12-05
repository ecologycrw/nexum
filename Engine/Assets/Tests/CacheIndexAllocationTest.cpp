// CA-11 of slice 3, with the rule of ADR 0044 for every format of the cache: the reading of an index never
// asks memory for more data than the bytes that are left can hold. A count read from the data is checked
// against them before any memory is asked for it, so a count that would ask for megabytes in a file of a few
// dozen bytes is refused with the memory of the reason and of the few parts read before it.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/CacheIndex.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;

// Far more than the reason and the parts read before the count, a few hundred bytes, and far less than the
// megabytes that the counts below would ask for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

void Append(Bytes& bytes, const Bytes& more) {
    bytes.insert(bytes.end(), more.begin(), more.end());
}

// The header of an index of conversion version 0 with this entry count.
[[nodiscard]] Bytes Header(std::initializer_list<std::uint8_t> entryCount) {
    Bytes bytes = Make(
        {0x4E, 0x58, 0x43, 0x41, 0x43, 0x48, 0x45, 0x1A, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00});
    Append(bytes, Make(entryCount));
    return bytes;
}

// An entry that failed, with the path "a" and a SHA-256 of zeros, up to its number of counts: 55 bytes, from
// byte 20 to byte 74.
[[nodiscard]] Bytes EntryUpToItsCounts() {
    Bytes bytes = Make({0x01, 0x00, 0x61});
    bytes.resize(bytes.size() + 8 + 32);
    Append(bytes, Make({0x04, 0x00, 0x00, 0x00}));
    bytes.resize(bytes.size() + 8);
    return bytes;
}

struct Reading {
    AllocationTally tally;
    std::string reason;
};

[[nodiscard]] Reading Read(const Bytes& bytes) {
    Reading reading;
    {
        const AllocationCounter counter;
        auto index = nexum::assets::ParseCacheIndex(bytes);
        reading.tally = counter.Tally();
        if (!index) {
            reading.reason = std::move(index.error().message);
        }
    }
    return reading;
}

} // namespace

TEST_CASE(
    "[0003-CA-11] a count of entries larger than the data is refused before any memory is asked for it") {
    // 4,294,967,295 entries, hundreds of gigabytes in memory, in a file of 20 bytes.
    const Reading reading = Read(Header({0xFF, 0xFF, 0xFF, 0xFF}));
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "the data is cut in the entries: 4294967295 items of 58 bytes from byte 20, but the "
          "data ends at byte 20");
    CHECK(reading.tally.bytes < kMostBytes);
}

TEST_CASE("[0003-CA-11] a number of counts or of messages larger than the data is refused before any memory "
          "is asked for them") {
    // 65,535 counts or messages, megabytes in memory, in a file of 79 bytes: the smallest entry, of 58 bytes,
    // with the numbers of counts and of messages at the bytes 75 and 77.
    Bytes counts = Header({0x01, 0x00, 0x00, 0x00});
    Append(counts, EntryUpToItsCounts());
    Append(counts, Make({0xFF, 0xFF, 0x00, 0x00}));
    Reading reading = Read(counts);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "the data is cut in the counts of entry 0: 65535 items of 9 bytes from byte 77, but "
          "the data ends at byte 79");
    CHECK(reading.tally.bytes < kMostBytes);

    Bytes messages = Header({0x01, 0x00, 0x00, 0x00});
    Append(messages, EntryUpToItsCounts());
    Append(messages, Make({0x00, 0x00, 0xFF, 0xFF}));
    reading = Read(messages);
    CHECK(reading.reason ==
          "the data is cut in the messages of entry 0: 65535 items of 2 bytes from byte 79, "
          "but the data ends at byte 79");
    CHECK(reading.tally.bytes < kMostBytes);
}
