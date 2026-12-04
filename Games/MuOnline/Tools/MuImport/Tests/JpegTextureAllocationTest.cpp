// CA-09 of slice 3: the reading of a texture without transparency checks the size that the header of its JPEG
// gives before any memory is asked for its image. A header of 65,500 × 65,500 pixels, the largest a JPEG
// allows, about 12 GiB in RGBA, in a file of less than 400 bytes, is refused with the memory of the reason
// alone. The decoder itself asks its memory from the C library, which the counter does not see.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "AllocationCounter.hpp"
#include "JpegWriter.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"

using frame_allocations::AllocationCounter;
using frame_allocations::AllocationTally;

namespace {

using Bytes = std::vector<std::byte>;
namespace jpeg = muimport::tests::jpeg;

// Far more than the reason, about a hundred bytes, and far less than the image the header asks for.
constexpr std::uint64_t kMostBytes = 16U * 1024U;

// The mark MUX of scale 4 and a JPEG of 65,500 × 65,500 pixels that ends right after the header of its scan.
[[nodiscard]] Bytes LargestHeaderAlone() {
    muimport::tests::JpegWriter writer;
    writer.Marker(jpeg::kStartOfImage);
    writer.Quantization(8);
    writer.HuffmanTables();
    writer.Frame(jpeg::kBaselineFrame, 65500, 65500, {muimport::tests::JpegComponent{}});
    writer.Scan({1});
    writer.Marker(jpeg::kEndOfImage);
    Bytes file{std::byte{'M'}, std::byte{'U'}, std::byte{'X'}, std::byte{4}};
    file.resize(muimport::formats::kJpegTexturePrefixSize);
    const Bytes jpegBytes = writer.Bytes();
    file.insert(file.end(), jpegBytes.begin(), jpegBytes.end());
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
        auto texture = muimport::formats::OpenJpegTexture(file);
        reading.tally = counter.Tally();
        if (!texture) {
            reading.reason = std::move(texture.error().message);
        }
    }
    return reading;
}

} // namespace

TEST_CASE("[0003-CA-09] a .OZJ whose header is larger than the limit is refused before any memory is asked "
          "for its image") {
    const Bytes file = LargestHeaderAlone();
    CHECK(file.size() < 400);
    const Reading reading = Read(file);
    INFO(frame_allocations::DescribeCountedRequests());
    CHECK(reading.reason ==
          "the width of the texture is 65500 pixels, more than the 4096 allowed by the mark MUX of scale 4");
    CHECK(reading.tally.bytes < kMostBytes);
}
