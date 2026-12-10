// The texture without transparency (CA-09 of slice 3), from docs/specs/formatos/texturas-ozj-ozt.md of the
// knowledge center ("Estrutura", "Marcador MUX", "Sentido do U e do V", "Ler a imagem", "Aumentar até
// potência de 2" and "Vetores"): the two prefixes of the knowledge center; the colors of a JPEG of the tests,
// with tolerance, because the knowledge center has no vector of pixels for a JPEG; the border, the mark and
// the limit of the sides; the most accurate calculations, the limits of the decoder and its stop at the first
// warning; and each refusal with its exact reason, and whether the original game refuses it too. The JPEG
// files are written by Tests/JpegWriter.hpp.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <numbers>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "JpegWriter.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::formats::JpegOfTexture;
using muimport::formats::OpenJpegTexture;
using muimport::formats::SourceTexture;
using muimport::formats::TextureSize;
using muimport::tests::BaselineJpeg;
using muimport::tests::FlatJpeg;
using muimport::tests::JpegBlock;
using muimport::tests::JpegColors;
using muimport::tests::JpegImage;
using muimport::tests::JpegWriter;
using muimport::tests::LevelBlock;
using muimport::tests::ProgressiveJpeg;
using nexum::core::Rgba8;
namespace jpeg = muimport::tests::jpeg;

constexpr std::size_t kPrefixSize = muimport::formats::kJpegTexturePrefixSize;
constexpr Rgba8 kBorder{0, 0, 0, 255};

// The prefixes of the tests. The files of the original game repeat in the prefix the first 24 bytes of the
// image; the knowledge center measured 13 with another prefix, and its content does not matter.
[[nodiscard]] Bytes WithUsualPrefix(const Bytes& jpeg) {
    REQUIRE(jpeg.size() >= kPrefixSize);
    Bytes file(jpeg.begin(), jpeg.begin() + static_cast<std::ptrdiff_t>(kPrefixSize));
    file.insert(file.end(), jpeg.begin(), jpeg.end());
    return file;
}

[[nodiscard]] Bytes WithPrefix(const Bytes& jpeg, std::vector<std::uint8_t> start) {
    start.resize(kPrefixSize, 0);
    Bytes file;
    for (const std::uint8_t value : start) {
        file.push_back(std::byte{value});
    }
    file.insert(file.end(), jpeg.begin(), jpeg.end());
    return file;
}

[[nodiscard]] Bytes WithMark(const Bytes& jpeg, std::uint8_t scale) {
    return WithPrefix(jpeg, {'M', 'U', 'X', scale});
}

[[nodiscard]] SourceTexture Opened(std::span<const std::byte> file) {
    auto opened = OpenJpegTexture(file);
    if (!opened) {
        FAIL_CHECK(opened.error().message);
    }
    REQUIRE(opened.has_value());
    return std::move(*opened);
}

[[nodiscard]] std::string Refusal(std::span<const std::byte> file) {
    const auto opened = OpenJpegTexture(file);
    REQUIRE_FALSE(opened.has_value());
    return opened.error().message;
}

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

[[nodiscard]] Bytes Joined(Bytes first, const Bytes& second) {
    first.insert(first.end(), second.begin(), second.end());
    return first;
}

[[nodiscard]] Bytes FirstBytes(const Bytes& bytes, std::size_t count) {
    return Bytes(bytes.begin(), bytes.begin() + static_cast<std::ptrdiff_t>(count));
}

[[nodiscard]] std::uint8_t Clamped(double value) {
    return static_cast<std::uint8_t>(std::clamp(std::lround(value), 0L, 255L));
}

// The levels of a block of three components: each sample is 128 plus its level (JpegWriter.hpp).
struct Levels {
    int y = 0;
    int cb = 0;
    int cr = 0;
};

// The color of YCbCr in RGB, as the JFIF defines it, from which the decoder may differ by 1.
[[nodiscard]] Rgba8 ColorOf(const Levels& levels) {
    const double luma = 128.0 + levels.y;
    return Rgba8{Clamped(luma + (1.402 * levels.cr)),
                 Clamped(luma - (0.344136 * levels.cb) - (0.714136 * levels.cr)),
                 Clamped(luma + (1.772 * levels.cb)), 255};
}

[[nodiscard]] bool Near(const Rgba8& actual, const Rgba8& expected, int tolerance) {
    const auto near = [tolerance](std::uint8_t first, std::uint8_t second) {
        return std::abs(static_cast<int>(first) - static_cast<int>(second)) <= tolerance;
    };
    return near(actual.r, expected.r) && near(actual.g, expected.g) && near(actual.b, expected.b) &&
           actual.a == expected.a;
}

// How many pixels of the texture are not where they should be: the image of the file, as `colorAt` gives it,
// within `tolerance` in the top-left corner, and the black and opaque border in the rest.
template <typename ColorAt>
[[nodiscard]] std::size_t MisplacedPixels(const SourceTexture& texture, ColorAt colorAt, int tolerance) {
    std::size_t misplaced = 0;
    for (std::uint32_t y = 0; y < texture.image.Height(); ++y) {
        for (std::uint32_t x = 0; x < texture.image.Width(); ++x) {
            const bool inside = x < texture.original.width && y < texture.original.height;
            const Rgba8 actual = texture.image.At(x, y);
            if (inside ? !Near(actual, colorAt(x, y), tolerance) : actual != kBorder) {
                ++misplaced;
            }
        }
    }
    return misplaced;
}

// A gray JPEG of `width` × `height` whose samples are all 128 + level.
[[nodiscard]] Bytes GrayJpeg(std::uint16_t width, std::uint16_t height, int level = 50) {
    return FlatJpeg(JpegImage{.width = width, .height = height, .colors = JpegColors::Gray}, level);
}

// The six colors of a JPEG of 3 × 2 blocks, row by row, none of them out of the range of RGB.
constexpr std::array<Levels, 6> kBlockLevels{Levels{20, -30, 40}, Levels{-40, 25, -15}, Levels{0, 0, 0},
                                             Levels{60, 10, -50}, Levels{-20, -45, 10}, Levels{35, 40, 30}};

[[nodiscard]] Bytes SixColorJpeg() {
    return BaselineJpeg(
        JpegImage{.width = 24, .height = 16}, [](std::size_t component, unsigned column, unsigned row) {
            const Levels& levels = kBlockLevels[(row * 3U) + column];
            return LevelBlock(component == 0 ? levels.y : component == 1 ? levels.cb : levels.cr);
        });
}

[[nodiscard]] Rgba8 SixColorAt(std::uint32_t x, std::uint32_t y) {
    return ColorOf(kBlockLevels[((y / 8U) * 3U) + (x / 8U)]);
}

TEST_CASE("[0003-CA-09] the two prefixes of .OZJ of the knowledge center give the same 40 bytes after them") {
    // "Prefixo do .OZJ": FF D8 FF E0 and then the values from 4 to 39. It is not a whole JPEG.
    Bytes content = Make({0xFF, 0xD8, 0xFF, 0xE0});
    for (std::uint8_t value = 4; value < 40; ++value) {
        content.push_back(std::byte{value});
    }
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(content)) ==
          "de25a7745ebda7dd89bcfcd42fea118fb0dc51cd2d9d098efa0f73e8d9d5f394");

    const Bytes repeated = WithUsualPrefix(content);
    const Bytes zeros = WithPrefix(content, {});
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(repeated)) ==
          "9a99380dd65792aef6c1964a6c456eff9de0511e9442fed4957e725d99e4822d");
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(zeros)) ==
          "166aad8751e42d3fd47d564ea3ecc8f98b0fb28cdee8478134f3e6158759905c");

    for (const Bytes& file : {repeated, zeros}) {
        const auto jpeg = JpegOfTexture(file);
        REQUIRE(jpeg.has_value());
        CHECK(Bytes(jpeg->begin(), jpeg->end()) == content);
        // The decoder gets the same bytes from both, and stops at the same place.
        CHECK(Refusal(file) ==
              "the JPEG decoder warned while reading the header: Premature end of JPEG file");
    }
}

TEST_CASE("[0003-CA-09] a .OZJ opens to the colors of its JPEG, from the top row, with an alpha of 255") {
    const SourceTexture texture = Opened(WithUsualPrefix(SixColorJpeg()));
    REQUIRE(texture.image.Width() == 32);
    REQUIRE(texture.image.Height() == 16);
    CHECK(texture.original == TextureSize{24, 16});
    CHECK(texture.logical == TextureSize{32, 16});
    CHECK_FALSE(texture.hasAlpha);
    CHECK_FALSE(texture.hasHoles);
    CHECK(MisplacedPixels(texture, SixColorAt, 1) == 0);
    // V = 0 is the top row: the first block of the file is at the top-left corner.
    CHECK(Near(texture.image.At(0, 0), ColorOf(kBlockLevels[0]), 1));
    CHECK(Near(texture.image.At(0, 15), ColorOf(kBlockLevels[3]), 1));
}

TEST_CASE("[0003-CA-09] a gray .OZJ gives the same red, green and blue") {
    const Bytes jpeg = BaselineJpeg(
        JpegImage{.width = 16, .height = 8, .colors = JpegColors::Gray},
        [](std::size_t, unsigned column, unsigned) { return LevelBlock(column == 0 ? -100 : 90); });
    const SourceTexture texture = Opened(WithUsualPrefix(jpeg));
    CHECK(MisplacedPixels(
              texture,
              [](std::uint32_t x, std::uint32_t) {
                  return x < 8 ? Rgba8{28, 28, 28, 255} : Rgba8{218, 218, 218, 255};
              },
              0) == 0);
}

TEST_CASE("[0003-CA-09] the enlargement and the mark of a .OZJ give the results of the examples of the "
          "knowledge center and of the plan, with a black and opaque border") {
    struct Example {
        TextureSize original;
        std::uint8_t scale;
        TextureSize enlarged;
        TextureSize logical;
    };
    // "Aumento e MUX", and the 3 × 2 of the plan of slice 3. The scale 0 is a prefix without the mark.
    for (const Example& example :
         {Example{{28, 28}, 0, {32, 32}, {32, 32}}, Example{{173, 39}, 0, {256, 64}, {256, 64}},
          Example{{2048, 100}, 2, {2048, 128}, {1024, 64}}, Example{{3, 64}, 4, {4, 64}, {1, 16}},
          Example{{2, 64}, 4, {2, 64}, {2, 64}}, Example{{3, 2}, 0, {4, 2}, {4, 2}}}) {
        CAPTURE(example.original.width);
        CAPTURE(example.original.height);
        const Bytes jpeg = GrayJpeg(static_cast<std::uint16_t>(example.original.width),
                                    static_cast<std::uint16_t>(example.original.height));
        const SourceTexture texture =
            Opened(example.scale == 0 ? WithUsualPrefix(jpeg) : WithMark(jpeg, example.scale));
        CHECK(TextureSize{texture.image.Width(), texture.image.Height()} == example.enlarged);
        CHECK(texture.original == example.original);
        CHECK(texture.logical == example.logical);
        CHECK(MisplacedPixels(
                  texture, [](std::uint32_t, std::uint32_t) { return Rgba8{178, 178, 178, 255}; }, 0) == 0);
        CHECK_FALSE(texture.hasHoles);
    }

    // 1,025 × 10, without the mark and with a scale that is not 2 or 4.
    const std::string refusal = "the width of the texture is 1025 pixels, more than the 1024 allowed without "
                                "the mark MUX of scale 2 or 4";
    CHECK(Refusal(WithUsualPrefix(GrayJpeg(1025, 10))) == refusal);
    CHECK(Refusal(WithMark(GrayJpeg(1025, 10), 3)) == refusal);
}

TEST_CASE(
    "[0003-CA-09] the prefix of a .OZJ does not change the image, and the mark changes only the logical "
    "size") {
    const Bytes jpeg = SixColorJpeg();
    const SourceTexture expected = Opened(WithUsualPrefix(jpeg));
    for (const Bytes& file : {WithPrefix(jpeg, {}), WithPrefix(jpeg, {'A', 'B', 'C', 'D', 'E'}),
                              WithMark(jpeg, 3), WithMark(jpeg, 2), WithMark(jpeg, 4)}) {
        const SourceTexture texture = Opened(file);
        CHECK(texture.image == expected.image);
        CHECK(texture.original == expected.original);
        CHECK_FALSE(texture.hasHoles);
    }
    CHECK(Opened(WithMark(jpeg, 3)).logical == TextureSize{32, 16});
    CHECK(Opened(WithMark(jpeg, 2)).logical == TextureSize{16, 8});
    CHECK(Opened(WithMark(jpeg, 4)).logical == TextureSize{8, 4});
}

TEST_CASE("[0003-CA-09] each side of a .OZJ goes from 1 to 1024 pixels, times the scale of the mark") {
    SUBCASE("without the mark") {
        CHECK(Opened(WithUsualPrefix(GrayJpeg(1024, 1))).original == TextureSize{1024, 1});
        CHECK(Opened(WithUsualPrefix(GrayJpeg(1, 1024))).original == TextureSize{1, 1024});
        CHECK(Refusal(WithUsualPrefix(GrayJpeg(1025, 1))) ==
              "the width of the texture is 1025 pixels, more than the 1024 allowed without the mark MUX of "
              "scale 2 or 4");
        CHECK(Refusal(WithUsualPrefix(GrayJpeg(1, 1025))) ==
              "the height of the texture is 1025 pixels, more than the 1024 allowed without the mark MUX of "
              "scale 2 or 4");
    }

    SUBCASE("with the scale 2") {
        CHECK(Opened(WithMark(GrayJpeg(2048, 1), 2)).original == TextureSize{2048, 1});
        CHECK(Opened(WithMark(GrayJpeg(1, 2048), 2)).original == TextureSize{1, 2048});
        CHECK(
            Refusal(WithMark(GrayJpeg(2049, 1), 2)) ==
            "the width of the texture is 2049 pixels, more than the 2048 allowed by the mark MUX of scale 2");
        CHECK(Refusal(WithMark(GrayJpeg(1, 2049), 2)) == "the height of the texture is 2049 pixels, more "
                                                         "than the 2048 allowed by the mark MUX of scale 2");
    }

    SUBCASE("with the scale 4") {
        CHECK(Opened(WithMark(GrayJpeg(4096, 1), 4)).original == TextureSize{4096, 1});
        CHECK(Opened(WithMark(GrayJpeg(1, 4096), 4)).original == TextureSize{1, 4096});
        CHECK(
            Refusal(WithMark(GrayJpeg(4097, 1), 4)) ==
            "the width of the texture is 4097 pixels, more than the 4096 allowed by the mark MUX of scale 4");
        CHECK(Refusal(WithMark(GrayJpeg(1, 4097), 4)) == "the height of the texture is 4097 pixels, more "
                                                         "than the 4096 allowed by the mark MUX of scale 4");
    }
}

TEST_CASE("[0003-CA-09] the largest .OZJ, of 4096 × 4096 pixels with three colors at full resolution, opens "
          "progressive within the limit of memory of the decoder") {
    // A progressive JPEG keeps the coefficients of the whole image, 96 MiB at this size.
    const Bytes jpeg =
        ProgressiveJpeg(JpegImage{.width = 4096, .height = 4096}, 1,
                        [](std::size_t component, unsigned, unsigned) { return component == 0 ? 40 : 0; });
    const SourceTexture texture = Opened(WithMark(jpeg, 4));
    CHECK(texture.original == TextureSize{4096, 4096});
    CHECK(texture.logical == TextureSize{1024, 1024});
    CHECK(texture.image.At(0, 0) == Rgba8{168, 168, 168, 255});
    CHECK(texture.image.At(4095, 4095) == Rgba8{168, 168, 168, 255});
}

// The exact inverse DCT of the norm, of a block quantized with 1: the sample of each place, from 0 to 255.
[[nodiscard]] std::array<std::uint8_t, 64> ExactSamples(const JpegBlock& block) {
    const auto factor = [](int frequency) { return frequency == 0 ? std::numbers::sqrt2 / 2.0 : 1.0; };
    std::array<std::uint8_t, 64> samples{};
    for (int y = 0; y < 8; ++y) {
        for (int x = 0; x < 8; ++x) {
            double sum = 0.0;
            for (int v = 0; v < 8; ++v) {
                for (int u = 0; u < 8; ++u) {
                    sum += factor(u) * factor(v) * block[static_cast<std::size_t>((v * 8) + u)] *
                           std::cos(((2 * x) + 1) * u * std::numbers::pi / 16.0) *
                           std::cos(((2 * y) + 1) * v * std::numbers::pi / 16.0);
                }
            }
            samples[static_cast<std::size_t>((y * 8) + x)] = Clamped((sum / 4.0) + 128.0);
        }
    }
    return samples;
}

TEST_CASE("[0003-CA-09] the decoder of the .OZJ uses its most accurate inverse DCT") {
    // Every frequency, with the quantization 1, where the fast calculation loses the most.
    JpegBlock block{};
    for (std::size_t index = 1; index < block.size(); ++index) {
        block[index] = ((static_cast<int>(index) * 37) % 61) - 30;
    }
    const Bytes jpeg = BaselineJpeg(JpegImage{.colors = JpegColors::Gray, .quantization = 1},
                                    [&block](std::size_t, unsigned, unsigned) { return block; });
    const SourceTexture texture = Opened(WithUsualPrefix(jpeg));
    const std::array<std::uint8_t, 64> exact = ExactSamples(block);
    int largestError = 0;
    for (std::uint32_t y = 0; y < 8; ++y) {
        for (std::uint32_t x = 0; x < 8; ++x) {
            const int sample = texture.image.At(x, y).r;
            largestError = std::max(largestError, std::abs(sample - exact[(y * 8U) + x]));
        }
    }
    CHECK(largestError <= 1);
}

TEST_CASE("[0003-CA-09] the decoder of the .OZJ upsamples the colors smoothly") {
    // The colors have half the width of the image: a block of blue on the left and one of yellow on the
    // right.
    const Bytes jpeg = BaselineJpeg(JpegImage{.width = 32, .height = 8, .firstHorizontal = 2},
                                    [](std::size_t component, unsigned column, unsigned) {
                                        return LevelBlock(component == 1 ? (column == 0 ? 40 : -40) : 0);
                                    });
    const SourceTexture texture = Opened(WithUsualPrefix(jpeg));
    const int left = texture.image.At(0, 0).b;
    const int right = texture.image.At(31, 0).b;
    CHECK(std::abs(left - 199) <= 1);
    CHECK(std::abs(right - 57) <= 1);
    // At the edge between the two, the smooth upsampling mixes them; repeating each sample would not.
    for (const std::uint32_t x : {15U, 16U}) {
        CAPTURE(x);
        const int blue = texture.image.At(x, 0).b;
        CHECK(blue < left - 10);
        CHECK(blue > right + 10);
    }
}

TEST_CASE("[0003-CA-09] a progressive .OZJ of 500 scans opens, and one of 501 is refused") {
    const auto level = [](std::size_t, unsigned, unsigned) { return 10; };
    const JpegImage image{.colors = JpegColors::Gray};
    const SourceTexture texture = Opened(WithUsualPrefix(ProgressiveJpeg(image, 500, level)));
    CHECK(texture.image.At(0, 0) == Rgba8{138, 138, 138, 255});
    CHECK(Refusal(WithUsualPrefix(ProgressiveJpeg(image, 501, level))) ==
          "the JPEG decoder failed while reading the image: Progressive JPEG image has more than 500 scans");
}

TEST_CASE(
    "[0003-CA-09] a .OZJ cut before the start of its JPEG, or with no JPEG after the prefix, is refused") {
    const Bytes file = WithUsualPrefix(GrayJpeg(8, 8));
    for (const auto& [count, reason] :
         {std::pair<std::size_t, std::string>{0,
                                              "the data is cut in the prefix: 24 bytes from byte 0, but the "
                                              "data ends at byte 0"},
          std::pair<std::size_t, std::string>{23,
                                              "the data is cut in the prefix: 24 bytes from byte 0, but the "
                                              "data ends at byte 23"},
          std::pair<std::size_t, std::string>{24,
                                              "the data is cut in the start of the JPEG: 2 bytes from byte "
                                              "24, but the data ends at byte 24"},
          std::pair<std::size_t, std::string>{25,
                                              "the data is cut in the start of the JPEG: 2 bytes from byte "
                                              "24, but the data ends at byte 25"}}) {
        CAPTURE(count);
        const Bytes cut = FirstBytes(file, count);
        CHECK(Refusal(cut) == reason);
        const auto jpeg = JpegOfTexture(cut);
        REQUIRE_FALSE(jpeg.has_value());
        CHECK(jpeg.error().message == reason);
    }

    // Eight files of the original game have a TGA after the prefix.
    const Bytes tga = Joined(WithPrefix({}, {}), Make({0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00}));
    CHECK(Refusal(tga) ==
          "the bytes after the prefix are not a JPEG: they start with 00 00, and a JPEG starts "
          "with FF D8");
    const Bytes endOfImage = Joined(WithPrefix({}, {}), Make({0xFF, 0xD9, 0xFF, 0xD8}));
    CHECK(Refusal(endOfImage) ==
          "the bytes after the prefix are not a JPEG: they start with FF D9, and a JPEG "
          "starts with FF D8");
}

TEST_CASE("[0003-CA-09] a warning of the decoder of the .OZJ counts as a failure") {
    const Bytes jpeg = SixColorJpeg();
    SUBCASE("a header cut") {
        CHECK(Refusal(WithUsualPrefix(FirstBytes(jpeg, 30))) ==
              "the JPEG decoder warned while reading the header: Premature end of JPEG file");
    }
    SUBCASE("an image cut") {
        CHECK(Refusal(WithUsualPrefix(FirstBytes(jpeg, jpeg.size() - 12))) ==
              "the JPEG decoder warned while reading the image: Premature end of JPEG file");
    }
    SUBCASE("an image without its end") {
        CHECK(Refusal(WithUsualPrefix(FirstBytes(jpeg, jpeg.size() - 2))) ==
              "the JPEG decoder warned while reading the image: Premature end of JPEG file");
    }
}

TEST_CASE("[0003-CA-09] the decoder of the .OZJ stops at its first warning") {
    // A sequential JPEG of three components in two scans: the first has the luma and no data, which gives a
    // warning, and the second names a component that the frame does not have, an error. A decoder that went
    // on after the warning would stop at the error. (A missing Huffman table would not do: libjpeg-turbo
    // puts the tables of the norm in its place.)
    const JpegImage image{};
    JpegWriter writer;
    muimport::tests::WriteJpegStart(writer, image, jpeg::kBaselineFrame);
    writer.Scan({1});
    writer.Scan({2, 9});
    writer.Marker(jpeg::kEndOfImage);
    CHECK(
        Refusal(WithUsualPrefix(writer.Bytes())) ==
        "the JPEG decoder warned while reading the image: Corrupt JPEG data: premature end of data segment");
}

TEST_CASE("[0003-CA-09] an error of the decoder of the .OZJ is refused with its reason") {
    SUBCASE("a frame of no pixels") {
        CHECK(Refusal(WithUsualPrefix(GrayJpeg(0, 8))) ==
              "the JPEG decoder failed while reading the header: Empty JPEG image (DNL not supported)");
    }
    SUBCASE("only the tables, without an image") {
        JpegWriter writer;
        writer.Marker(jpeg::kStartOfImage);
        writer.Quantization(8);
        writer.HuffmanTables();
        writer.Marker(jpeg::kEndOfImage);
        CHECK(Refusal(WithUsualPrefix(writer.Bytes())) == "the JPEG has no image, only tables");
    }
}

TEST_CASE("[0003-CA-09] a .OZJ in CMYK or YCCK is refused") {
    CHECK(Refusal(WithUsualPrefix(FlatJpeg(JpegImage{.colors = JpegColors::Cmyk}))) ==
          "the JPEG has its colors in CMYK, which the decoder does not turn into RGB");
    CHECK(Refusal(WithUsualPrefix(FlatJpeg(JpegImage{.colors = JpegColors::Ycck}))) ==
          "the JPEG has its colors in YCCK, which the decoder does not turn into RGB");
}

TEST_CASE(
    "[0003-CA-12] of the refusals of a .OZJ, only a file without a JPEG after its prefix and a side larger "
    "than the limit are those of the original game") {
    struct Case {
        Bytes file;
        std::string_view reasonStart;
        bool originalRefusesToo = false;
    };
    const Bytes jpeg = SixColorJpeg();
    const Bytes tga = Joined(WithPrefix({}, {}), Make({0x00, 0x00, 0x02, 0x00}));
    for (const Case& refused : {
             Case{Bytes(kPrefixSize - 1, std::byte{0}), "the data is cut in the prefix", true},
             Case{WithPrefix({}, {}), "the data is cut in the start of the JPEG", true},
             Case{tga, "the bytes after the prefix are not a JPEG", true},
             Case{WithUsualPrefix(GrayJpeg(1025, 1)), "the width of the texture is 1025 pixels, more than",
                  true},
             Case{WithMark(GrayJpeg(1, 2049), 2), "the height of the texture is 2049 pixels, more than",
                  true},
             Case{WithUsualPrefix(FirstBytes(jpeg, 30)), "the JPEG decoder warned while reading the header",
                  false},
             Case{WithUsualPrefix(FirstBytes(jpeg, jpeg.size() - 12)),
                  "the JPEG decoder warned while reading the "
                  "image",
                  false},
             Case{WithUsualPrefix(GrayJpeg(0, 8)), "the JPEG decoder failed while reading the header", false},
             Case{WithUsualPrefix(FlatJpeg(JpegImage{.colors = JpegColors::Cmyk})),
                  "the JPEG has its colors in "
                  "CMYK",
                  false},
         }) {
        CAPTURE(refused.reasonStart);
        const auto opened = OpenJpegTexture(refused.file);
        REQUIRE_FALSE(opened.has_value());
        CHECK(opened.error().message.starts_with(refused.reasonStart));
        CHECK(opened.error().originalRefusesToo == refused.originalRefusesToo);
    }

    // The JPEG of a file, which the reading of the decoder starts with, refuses the same files the same way.
    const auto cut = JpegOfTexture(WithPrefix({}, {}));
    REQUIRE_FALSE(cut.has_value());
    CHECK(cut.error().originalRefusesToo);
}

} // namespace
