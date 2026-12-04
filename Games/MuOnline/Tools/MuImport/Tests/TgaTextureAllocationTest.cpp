// CA-09 of slice 3: the reading of a texture with transparency asks no memory for its image before finding
// the pixels in the file. A header that declares 4,096 × 4,096 pixels, 64 MiB, in a file of 22 bytes is
// refused with the memory of the reason alone.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;

// Far more than the reason, about a hundred bytes, and far less than the image the header asks for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The mark MUX of scale 4 and the header of a TGA of 4,096 × 4,096 pixels of 32 bits, without the pixels.
[[nodiscard]] Bytes LargestHeaderAlone() {
    Bytes file;
    for (const std::uint8_t value : std::initializer_list<std::uint8_t>{
             'M',  'U',  'X',  4,    0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00,
             0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x00, 0x10, 0x20, 0x08}) {
        file.push_back(std::byte{value});
    }
    return file;
}

struct Reading {
    AllocationTally tally;
    std::string reason;
};

[[nodiscard]] Reading Read(const Bytes& file) {
    Reading reading;
    {
        const AllocationCounter counter;
        auto texture = muimport::formats::OpenTgaTexture(file);
        reading.tally = counter.Tally();
        if (!texture) {
            reading.reason = std::move(texture.error().message);
        }
    }
    return reading;
}

} // namespace

TEST_CASE(
    "[0003-CA-09] a .OZT whose pixels are not in the file is refused before any memory is asked for its "
    "image") {
    const Reading reading = Read(LargestHeaderAlone());
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "the data is cut in the pixels: 67108864 bytes from byte 22, but the data ends at byte 22");
    CHECK(reading.tally.bytes < kMostBytes);
}
