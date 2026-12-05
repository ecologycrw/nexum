#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/Png.hpp"
#include "Nexum/TestSupport/Utf8Path.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::platform::DecodePng;
using nexum::platform::EncodePng;
using nexum::platform::kMaxPngSide;
using nexum::platform::LoadPng;
using nexum::platform::ReadPngSize;
using nexum::platform::SavePng;
using nexum::test_support::Utf8;

namespace {

// A folder of its own inside the build folder, where CTest runs the tests, emptied at the start of each test.
std::filesystem::path FreshFolder(const char* name) {
    const std::filesystem::path folder = std::filesystem::current_path() / "png_test_output" / name;
    std::error_code ignored;
    std::filesystem::remove_all(folder, ignored);
    std::filesystem::create_directories(folder);
    return folder;
}

// Every pixel different, and every channel used, the alpha included, so a swapped channel or a lost row
// shows.
Image MakeTestImage() {
    Image image(3, 2);
    image.At(0, 0) = Rgba8{.r = 255, .g = 0, .b = 0, .a = 255};
    image.At(1, 0) = Rgba8{.r = 0, .g = 255, .b = 0, .a = 128};
    image.At(2, 0) = Rgba8{.r = 0, .g = 0, .b = 255, .a = 1};
    image.At(0, 1) = Rgba8{.r = 10, .g = 20, .b = 30, .a = 40};
    image.At(1, 1) = Rgba8{.r = 250, .g = 240, .b = 230, .a = 0};
    image.At(2, 1) = Rgba8{.r = 1, .g = 2, .b = 3, .a = 254};
    return image;
}

// A PNG file of 2x1 pixels made outside the Nexum, with the zlib of Python: an opaque red pixel and a blue
// one with half of the alpha. The round trip below would not see the red and blue channels swapped in both
// directions; this file would.
constexpr std::array<unsigned char, 71> kKnownPng = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44,
    0x52, 0x00, 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x01, 0x08, 0x06, 0x00, 0x00, 0x00, 0xF4,
    0x22, 0x7F, 0x8A, 0x00, 0x00, 0x00, 0x0E, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0xF8,
    0xCF, 0xC0, 0x00, 0x42, 0x0D, 0x00, 0x0F, 0x7A, 0x03, 0x7E, 0x6A, 0x81, 0x31, 0xE1, 0x00,
    0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82,
};

// The input found by the fuzzing of the PNG reader (also the seed
// FuzzSeeds/LoadPng/chunk-longer-than-file.bin): 1x9 pixels and an IDAT chunk, then, at byte 59, a second
// IDAT chunk that declares 1 GiB (0x40000000) and has only 17 bytes. SDL asked for 2 GiB before it saw that
// the data was missing.
constexpr std::array<unsigned char, 84> kChunkLongerThanFile = {
    0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00,
    0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x09, 0x08, 0x06, 0x00, 0x00, 0x00, 0xF4, 0x22, 0x7F, 0x8A, 0x00,
    0x00, 0x00, 0x0E, 0x49, 0x44, 0x41, 0x54, 0x78, 0xDA, 0x63, 0xF8, 0xCF, 0xC0, 0x42, 0x0D, 0x00, 0x00,
    0x43, 0x00, 0x03, 0x7E, 0x6A, 0x81, 0x32, 0xE1, 0x40, 0x00, 0x00, 0x00, 0x49, 0x44, 0x41, 0x54, 0x78,
    0xDA, 0x63, 0xF8, 0xCF, 0xC0, 0x42, 0x0D, 0x00, 0x00, 0x43, 0x00, 0x03, 0x7E, 0x45, 0x4E, 0x44,
};

// Where the IEND chunk of kKnownPng starts: its length, its type and its CRC take the last 12 bytes.
constexpr std::size_t kKnownPngEndChunk = 59;

void WriteBytes(const std::filesystem::path& file, std::span<const unsigned char> bytes) {
    std::ofstream output(file, std::ios::binary);
    for (const unsigned char byte : bytes) {
        output.put(static_cast<char>(byte));
    }
}

std::vector<std::byte> ReadBytes(const std::filesystem::path& file) {
    std::ifstream input(file, std::ios::binary);
    std::vector<std::byte> bytes;
    for (char byte = 0; input.get(byte);) {
        bytes.push_back(static_cast<std::byte>(byte));
    }
    return bytes;
}

} // namespace

TEST_CASE("[0000-CA-07] a PNG file made elsewhere is read with its channels in order") {
    const std::filesystem::path file = FreshFolder("known") / "known.png";
    {
        std::ofstream output(file, std::ios::binary);
        for (const unsigned char byte : kKnownPng) {
            output.put(static_cast<char>(byte));
        }
    }

    const auto read = LoadPng(file);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    REQUIRE(read->Width() == 2);
    REQUIRE(read->Height() == 1);
    CHECK(read->At(0, 0) == Rgba8{.r = 255, .g = 0, .b = 0, .a = 255});
    CHECK(read->At(1, 0) == Rgba8{.r = 0, .g = 0, .b = 255, .a = 128});
}

TEST_CASE("[0000-CA-07] a PNG file gives back the exact pixels that were written") {
    const std::filesystem::path file = FreshFolder("round_trip") / "image.png";
    const Image written = MakeTestImage();

    const auto saved = SavePng(written, file);
    REQUIRE_MESSAGE(saved.has_value(), (saved ? "" : saved.error().message));
    const auto read = LoadPng(file);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));

    CHECK(read->Width() == 3);
    CHECK(read->Height() == 2);
    CHECK(*read == written);
}

TEST_CASE("[0000-CA-07] writing a PNG file replaces the file that was there") {
    const std::filesystem::path file = FreshFolder("replace") / "image.png";
    REQUIRE(SavePng(Image(8, 8, Rgba8{.r = 9, .g = 9, .b = 9, .a = 9}), file).has_value());
    const Image second = MakeTestImage();
    REQUIRE(SavePng(second, file).has_value());

    const auto read = LoadPng(file);
    REQUIRE(read.has_value());
    CHECK(*read == second);
}

TEST_CASE("reading a PNG file that does not exist gives an error") {
    const std::filesystem::path file = FreshFolder("missing") / "nothing.png";
    const auto read = LoadPng(file);
    REQUIRE_FALSE(read.has_value());
    MESSAGE(read.error().message);
    // After the file, the reason is the text of the system, which changes from one system to another.
    CHECK(read.error().message.starts_with("could not read the PNG file " + Utf8(file) + ": "));
}

TEST_CASE("reading a file that is not a PNG gives an error") {
    const std::filesystem::path file = FreshFolder("not_png") / "text.png";
    std::ofstream(file) << "this is not a PNG file";
    const auto read = LoadPng(file);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().message == "could not read the PNG file " + Utf8(file) +
                                      ": it has 22 bytes, fewer than the 24 of a PNG header");
}

TEST_CASE("writing a PNG file into a folder that does not exist gives an error") {
    const std::filesystem::path file = FreshFolder("no_folder") / "missing" / "image.png";
    const auto saved = SavePng(MakeTestImage(), file);
    REQUIRE_FALSE(saved.has_value());
    MESSAGE(saved.error().message);
    // After the file, the reason is the text of the system, which changes from one system to another.
    CHECK(saved.error().message.starts_with("could not write the PNG file " + Utf8(file) + ": "));
}

TEST_CASE("an empty image or one above the size limit is not written") {
    const std::filesystem::path folder = FreshFolder("limits");
    for (const auto& [width, height] : {std::pair<std::uint32_t, std::uint32_t>{0, 0},
                                        std::pair<std::uint32_t, std::uint32_t>{kMaxPngSide + 1, 1}}) {
        CAPTURE(width);
        CAPTURE(height);
        const auto saved = SavePng(Image(width, height), folder / "image.png");
        REQUIRE_FALSE(saved.has_value());
        CHECK(saved.error().message == "cannot write the PNG file " + Utf8(folder / "image.png") +
                                           ": the image is " + std::to_string(width) + "x" +
                                           std::to_string(height) +
                                           " pixels, and it must be between 1 and 16384 pixels on each side");
    }
    CHECK_FALSE(std::filesystem::exists(folder / "image.png"));
}

TEST_CASE("[0003-CA-13] a PNG written in memory gives back the exact pixels") {
    // The reading is checked against a file made outside the Nexum (kKnownPng), so a channel swapped on the
    // way out would show here.
    const Image written = MakeTestImage();

    const auto encoded = EncodePng(written);
    REQUIRE_MESSAGE(encoded.has_value(), (encoded ? "" : encoded.error().message));
    const auto size = ReadPngSize(*encoded);
    REQUIRE(size.has_value());
    CHECK(size->width == 3);
    CHECK(size->height == 2);
    const auto read = DecodePng(*encoded);
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(*read == written);
}

TEST_CASE("[0003-CA-13] a PNG written in memory has the bytes of the PNG file") {
    const std::filesystem::path file = FreshFolder("in_memory") / "image.png";
    const Image image = MakeTestImage();
    REQUIRE(SavePng(image, file).has_value());

    const auto encoded = EncodePng(image);
    REQUIRE(encoded.has_value());
    const std::vector<std::byte> saved = ReadBytes(file);
    CHECK(encoded->size() == saved.size());
    CHECK(std::ranges::equal(*encoded, saved));
}

TEST_CASE("[0003-CA-13] an empty image or one above the size limit is not written in memory") {
    for (const auto& [width, height] : {std::pair<std::uint32_t, std::uint32_t>{0, 0},
                                        std::pair<std::uint32_t, std::uint32_t>{kMaxPngSide + 1, 1},
                                        std::pair<std::uint32_t, std::uint32_t>{1, kMaxPngSide + 1}}) {
        CAPTURE(width);
        CAPTURE(height);
        const auto encoded = EncodePng(Image(width, height));
        REQUIRE_FALSE(encoded.has_value());
        CHECK(encoded.error().message ==
              "cannot write the PNG file in memory: the image is " + std::to_string(width) + "x" +
                  std::to_string(height) + " pixels, and it must be between 1 and 16384 pixels on each side");
    }

    // The largest side is still written.
    const auto widest = EncodePng(Image(kMaxPngSide, 1));
    REQUIRE_MESSAGE(widest.has_value(), (widest ? "" : widest.error().message));
    const auto size = ReadPngSize(*widest);
    REQUIRE(size.has_value());
    CHECK(size->width == kMaxPngSide);
    CHECK(size->height == 1);
}

TEST_CASE("[0001-CA-10] a small PNG file that declares a huge image is refused by its header") {
    // The signature and the IHDR chunk of 60000x60000 pixels, then nothing: SDL would ask for about 14 GB
    // before seeing that the rest is missing, as it did before slice 1 (specs/0001-rede-ate-o-mundo/spec.md).
    std::array<unsigned char, 33> huge{};
    std::copy_n(kKnownPng.begin(), huge.size(), huge.begin());
    for (const std::size_t offset : {std::size_t{16}, std::size_t{20}}) {
        huge[offset + 2] = 0xEA; // 60000 = 0x0000EA60, big-endian
        huge[offset + 3] = 0x60;
    }
    const std::filesystem::path file = FreshFolder("huge") / "huge.png";
    {
        std::ofstream output(file, std::ios::binary);
        for (const unsigned char byte : huge) {
            output.put(static_cast<char>(byte));
        }
    }
    const auto read = LoadPng(file);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().message ==
          "the PNG file " + Utf8(file) +
              " is 60000x60000 pixels; an image must be between 1 and 16384 pixels on "
              "each side");

    const auto decoded = DecodePng(std::as_bytes(std::span(huge)));
    REQUIRE_FALSE(decoded.has_value());
    CHECK(decoded.error().message ==
          "the PNG file in memory is 60000x60000 pixels; an image must be between 1 "
          "and 16384 pixels on each side");
}

TEST_CASE("[0001-CA-10] the size of a PNG comes from its first 24 bytes") {
    const auto bytes = std::as_bytes(std::span(kKnownPng));
    const auto size = ReadPngSize(bytes);
    REQUIRE(size.has_value());
    CHECK(size->width == 2);
    CHECK(size->height == 1);

    CHECK(ReadPngSize(bytes.first(23)).error().message ==
          "it has 23 bytes, fewer than the 24 of a PNG header");
    auto wrong = kKnownPng;
    wrong[1] = 'X';
    CHECK(ReadPngSize(std::as_bytes(std::span(wrong))).error().message ==
          "it does not start with the PNG signature");
    wrong = kKnownPng;
    wrong[12] = 'X';
    CHECK(ReadPngSize(std::as_bytes(std::span(wrong))).error().message ==
          "its first chunk is not the 13 bytes of IHDR");
}

TEST_CASE("[0001-CA-10] a PNG in memory is read like a file") {
    const auto read = DecodePng(std::as_bytes(std::span(kKnownPng)));
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    CHECK(read->Width() == 2);
    CHECK(read->Height() == 1);
    CHECK(read->At(0, 0) == Rgba8{.r = 255, .g = 0, .b = 0, .a = 255});
}

TEST_CASE("a PNG chunk that declares more bytes than the file has is refused before SDL reads it") {
    const auto decoded = DecodePng(std::as_bytes(std::span(kChunkLongerThanFile)));
    REQUIRE_FALSE(decoded.has_value());
    CHECK(decoded.error().message == "the PNG file in memory has a chunk at byte 59 that declares 1073741824 "
                                     "bytes, but only 17 bytes follow its type, the CRC of 4 bytes included");

    const std::filesystem::path file = FreshFolder("long_chunk") / "long.png";
    WriteBytes(file, kChunkLongerThanFile);
    const auto read = LoadPng(file);
    REQUIRE_FALSE(read.has_value());
    CHECK(read.error().message == "the PNG file " + Utf8(file) +
                                      " has a chunk at byte 59 that declares 1073741824 bytes, but only 17 "
                                      "bytes follow its type, the CRC of 4 bytes included");
}

TEST_CASE("a PNG file must reach its IEND chunk, with every byte of it") {
    const auto bytes = std::as_bytes(std::span(kKnownPng));

    const auto without_end = DecodePng(bytes.first(kKnownPngEndChunk));
    REQUIRE_FALSE(without_end.has_value());
    CHECK(without_end.error().message == "the PNG file in memory ends before its IEND chunk");

    // IEND has no data: only its CRC follows the type, and here it lacks its last byte.
    const auto cut_crc = DecodePng(bytes.first(kKnownPng.size() - 1));
    REQUIRE_FALSE(cut_crc.has_value());
    CHECK(cut_crc.error().message ==
          "the PNG file in memory has a chunk at byte 59 that declares 0 bytes, but "
          "only 3 bytes follow its type, the CRC of 4 bytes included");
}
