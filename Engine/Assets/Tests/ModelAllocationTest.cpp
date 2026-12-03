// CA-08 of slice 3: the reading of a model never asks memory for more data than the bytes that are left can
// hold. A count read from the data is checked against them before any memory is asked for it, so a count that
// would ask for megabytes in a file of a hundred bytes is refused with the memory of the reason and of the
// few parts read before it.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/Model.hpp"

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

// The header of a model of conversion version 0, with a SHA-256 of zeros: 52 bytes.
[[nodiscard]] Bytes Header() {
    Bytes bytes = Make({0x4E, 0x58, 0x4D, 0x4F, 0x44, 0x45, 0x4C, 0x1A, 0x01, 0x00, 0x00, 0x00});
    bytes.resize(48);
    Append(bytes, Make({0x04, 0x00, 0x00, 0x00}));
    return bytes;
}

// A block of a content shorter than 256 bytes.
[[nodiscard]] Bytes Block(std::string_view type, const Bytes& content) {
    Bytes bytes;
    for (const char letter : type) {
        bytes.push_back(static_cast<std::byte>(letter));
    }
    Append(bytes, Make({static_cast<std::uint8_t>(content.size()), 0x00, 0x00, 0x00}));
    Append(bytes, content);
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
        auto model = nexum::assets::ParseModel(bytes);
        reading.tally = counter.Tally();
        if (!model) {
            reading.reason = std::move(model.error().message);
        }
    }
    return reading;
}

} // namespace

TEST_CASE(
    "[0003-CA-08] a count of vertices larger than the data is refused before any memory is asked for it") {
    // A mesh of 100,000 vertices, 3.6 MB, in a file of 107 bytes.
    Bytes bytes = Header();
    Append(bytes, Block("SKEL", Make({0x00, 0x00})));
    Append(bytes, Block("CLIP", Make({0x00, 0x00})));
    Append(bytes, Block("MATL", Make({0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00})));
    Append(bytes,
           Block("MESH", Make({0x01, 0x00, 0x00, 0x00, 0xA0, 0x86, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00})));

    const Reading reading = Read(bytes);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "in the block MESH, the data is cut in the vertices of mesh 0: 100000 items of 36 bytes "
          "from byte 107, but the data ends at byte 107");
    CHECK(reading.tally.bytes < kMostBytes);
}

TEST_CASE("[0003-CA-08] a count of keys larger than the data is refused before any memory is asked for it") {
    // A clip of 65,535 keys for one bone, 2.6 MB, in a file of 99 bytes.
    Bytes bytes = Header();
    Append(bytes, Block("SKEL", Make({0x01, 0x00, 0x00, 0xFF, 0xFF, 0x00})));
    Append(bytes, Block("CLIP", Make({0x01, 0x00, 0x00, 0xFF, 0xFF})));
    Append(bytes, Block("MATL", Make({0x00, 0x00})));
    Append(bytes, Block("MESH", Make({0x00, 0x00})));

    const Reading reading = Read(bytes);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "in the block CLIP, the data is cut in the keys of clip 0: 65535 items of 40 bytes from "
          "byte 79, but the data ends at byte 79");
    CHECK(reading.tally.bytes < kMostBytes);
}
