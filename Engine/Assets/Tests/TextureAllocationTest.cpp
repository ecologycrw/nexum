// CA-10 of slice 3, with the rule of ADR 0044 for every format of the cache: the reading of a texture never
// asks memory for more pixels than the bytes that are left can hold. An image of the largest size, 1 GiB of
// pixels, declared in a file without its pixels is refused with the memory of the reason and of the few parts
// read before it.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;

// Far more than the reason and the parts read before the pixels, a few hundred bytes, and far less than the
// gigabyte that the pixels would ask for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The size of the image, the size of the level twice, and where the pixels start (KTX 2.0, sections 3.4 and
// 3.9.7).
constexpr std::size_t kWidthAt = 20;
constexpr std::size_t kLevelLengthAt = 88;
constexpr std::size_t kLevelUncompressedAt = 96;
constexpr std::size_t kPixelsAt = 316;

void Patch(Bytes& bytes, std::size_t at, std::initializer_list<std::uint8_t> values) {
    for (const std::uint8_t value : values) {
        bytes.at(at++) = std::byte{value};
    }
}

} // namespace

TEST_CASE("[0003-CA-10] an image of 16384 by 16384 without its pixels is refused before any memory is asked "
          "for them") {
    nexum::assets::Texture texture;
    texture.image = nexum::core::Image(1, 1);
    texture.original = nexum::assets::TextureSize{.width = 1, .height = 1};
    texture.logical = texture.original;
    auto written = nexum::assets::WriteTexture(texture);
    REQUIRE(written.has_value());
    Bytes bytes = std::move(*written);
    // 16384 by 16384 pixels, 1 GiB, in a file of 316 bytes.
    Patch(bytes, kWidthAt, {0x00, 0x40, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00});
    Patch(bytes, kLevelLengthAt, {0x00, 0x00, 0x00, 0x40});
    Patch(bytes, kLevelUncompressedAt, {0x00, 0x00, 0x00, 0x40});
    bytes.resize(kPixelsAt);

    AllocationTally tally;
    std::string reason;
    {
        const AllocationCounter counter;
        auto read = nexum::assets::ParseTexture(bytes);
        tally = counter.Tally();
        if (!read) {
            reason = std::move(read.error().message);
        }
    }
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reason ==
          "the data is cut in the pixels: 1073741824 bytes from byte 316, but the data ends at byte 316");
    CHECK(tally.bytes < kMostBytes);
}
