// The texture with transparency (CA-09 of slice 3), from docs/specs/formatos/texturas-ozj-ozt.md of the
// knowledge center ("Estrutura", "Marcador MUX", "Sentido do U e do V", "Ler a imagem", "Aumentar até
// potência de 2" and "Vetores"): the .OZT of 2 × 2 with its pixels and its four samples; the mark MUX and the
// enlargement, with the seven examples of the knowledge center and the one of the plan; the holes; the limit
// of the sides; and each refusal with its exact reason, and whether the original game refuses it too.
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "KnowledgeCenterTexture.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using Prefix = std::array<std::uint8_t, 4>;
using muimport::formats::OpenTgaTexture;
using muimport::formats::ReadMarkScale;
using muimport::formats::SourceTexture;
using muimport::formats::TextureSize;
using nexum::core::Image;
using nexum::core::Rgba8;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// The .OZT of 2 × 2 of the knowledge center ("Vetores", ".OZT de 2 × 2").
[[nodiscard]] Bytes KnowledgeCenterTexture() {
    return muimport::tests::KnowledgeCenterTgaTexture();
}

// Its pixels in RGBA, from the top row.
constexpr std::array<Rgba8, 4> kKnowledgeCenterPixels{
    Rgba8{0x09, 0x08, 0x07, 0x3F}, Rgba8{0x0C, 0x0B, 0x0A, 0x00}, Rgba8{0x03, 0x02, 0x01, 0xFF},
    Rgba8{0x06, 0x05, 0x04, 0x40}};

// The prefix of the files of the original game repeats the 4 bytes after it.
constexpr Prefix kUsualPrefix{0x00, 0x00, 0x02, 0x00};
constexpr Prefix kNoMark = kUsualPrefix;
constexpr Prefix kMarkOf2{'M', 'U', 'X', 2};
constexpr Prefix kMarkOf3{'M', 'U', 'X', 3};
constexpr Prefix kMarkOf4{'M', 'U', 'X', 4};

// An opaque pixel that tells its place, for the images of the tests.
[[nodiscard]] Rgba8 PlacePixel(std::uint32_t x, std::uint32_t y) {
    return Rgba8{static_cast<std::uint8_t>(x % 256U), static_cast<std::uint8_t>(y % 256U),
                 static_cast<std::uint8_t>(x / 256U), 0xFF};
}

// A .OZT of `width` × `height` with the prefix given and the header of the files of the original game. The
// pixels are given in RGBA, row by row from the top; the file keeps them from the bottom row, in BGRA.
template <typename PixelAt>
[[nodiscard]] Bytes TgaFile(std::uint16_t width, std::uint16_t height, const Prefix& prefix,
                            PixelAt pixelAt) {
    Bytes file;
    for (const std::uint8_t value : prefix) {
        file.push_back(std::byte{value});
    }
    const auto low = [](std::uint16_t value) { return static_cast<std::uint8_t>(value & 0xFFU); };
    const auto high = [](std::uint16_t value) { return static_cast<std::uint8_t>(value >> 8U); };
    const Bytes header = Make({0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                               low(width), high(width), low(height), high(height), 0x20, 0x08});
    file.insert(file.end(), header.begin(), header.end());
    for (std::uint32_t row = height; row > 0; --row) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const Rgba8 pixel = pixelAt(x, row - 1);
            for (const std::uint8_t value : {pixel.b, pixel.g, pixel.r, pixel.a}) {
                file.push_back(std::byte{value});
            }
        }
    }
    return file;
}

[[nodiscard]] Bytes TgaFile(std::uint16_t width, std::uint16_t height, const Prefix& prefix = kNoMark) {
    return TgaFile(width, height, prefix, PlacePixel);
}

// A .OZT of 1 × 1 with the alpha given.
[[nodiscard]] Bytes OnePixelFile(std::uint8_t alpha) {
    return TgaFile(1, 1, kNoMark, [alpha](std::uint32_t, std::uint32_t) { return Rgba8{1, 2, 3, alpha}; });
}

[[nodiscard]] Bytes With(Bytes bytes, std::size_t offset, std::uint8_t value) {
    bytes[offset] = std::byte{value};
    return bytes;
}

[[nodiscard]] Bytes WithPrefix(Bytes bytes, const Prefix& prefix) {
    for (std::size_t index = 0; index < prefix.size(); ++index) {
        bytes[index] = std::byte{prefix[index]};
    }
    return bytes;
}

[[nodiscard]] SourceTexture Opened(std::span<const std::byte> file) {
    auto opened = OpenTgaTexture(file);
    REQUIRE(opened.has_value());
    return std::move(*opened);
}

[[nodiscard]] std::string Refusal(std::span<const std::byte> file) {
    const auto opened = OpenTgaTexture(file);
    REQUIRE_FALSE(opened.has_value());
    return opened.error().message;
}

// The pixel without a filter, as the knowledge center samples it ("Sentido do U e do V").
[[nodiscard]] Rgba8 Sample(const Image& image, double u, double v) {
    const auto column = static_cast<std::uint32_t>(std::floor(u * image.Width()));
    const auto row = static_cast<std::uint32_t>(std::floor(v * image.Height()));
    return image.At(column, row);
}

// How many pixels of the texture are not where they should be: the image of the file, as `pixelAt` gives it,
// in the top-left corner, and the transparent border in the rest.
template <typename PixelAt>
[[nodiscard]] std::size_t MisplacedPixels(const SourceTexture& texture, PixelAt pixelAt) {
    std::size_t misplaced = 0;
    for (std::uint32_t y = 0; y < texture.image.Height(); ++y) {
        for (std::uint32_t x = 0; x < texture.image.Width(); ++x) {
            const bool inside = x < texture.original.width && y < texture.original.height;
            const Rgba8 expected = inside ? pixelAt(x, y) : Rgba8{0, 0, 0, 0};
            if (texture.image.At(x, y) != expected) {
                ++misplaced;
            }
        }
    }
    return misplaced;
}

TEST_CASE("[0003-CA-09] the .OZT of 2 × 2 of the knowledge center has 38 bytes and its SHA-256") {
    const Bytes file = KnowledgeCenterTexture();
    CHECK(file.size() == 38);
    CHECK(nexum::core::ToString(nexum::core::Sha256Of(file)) ==
          "d8318e93207d817224ebfe2d2dccd57b8360659bda0125074c3a9053e2cdbe62");
    // The files of the other tests are written in the same way.
    CHECK(TgaFile(2, 2, kUsualPrefix, [](std::uint32_t x, std::uint32_t y) {
              return kKnowledgeCenterPixels[(y * 2U) + x];
          }) == file);
}

TEST_CASE(
    "[0003-CA-09] the .OZT of 2 × 2 opens to the pixels of the knowledge center, from the top row, with "
    "holes") {
    const SourceTexture texture = Opened(KnowledgeCenterTexture());
    REQUIRE(texture.image.Width() == 2);
    REQUIRE(texture.image.Height() == 2);
    const auto pixels = texture.image.Pixels();
    CHECK(std::vector<Rgba8>(pixels.begin(), pixels.end()) ==
          std::vector<Rgba8>(kKnowledgeCenterPixels.begin(), kKnowledgeCenterPixels.end()));
    CHECK(texture.original == TextureSize{2, 2});
    CHECK(texture.logical == TextureSize{2, 2});
    CHECK(texture.hasAlpha);
    CHECK(texture.hasHoles);
}

TEST_CASE("[0003-CA-09] the four samples without filter of the .OZT of 2 × 2 are those of the knowledge "
          "center") {
    const SourceTexture texture = Opened(KnowledgeCenterTexture());
    // V = 0 is the top row: (0.25; 0.25) gives 03 02 01 FF when the rows are not turned over.
    CHECK(Sample(texture.image, 0.25, 0.25) == Rgba8{0x09, 0x08, 0x07, 0x3F});
    CHECK(Sample(texture.image, 0.75, 0.25) == Rgba8{0x0C, 0x0B, 0x0A, 0x00});
    CHECK(Sample(texture.image, 0.25, 0.75) == Rgba8{0x03, 0x02, 0x01, 0xFF});
    CHECK(Sample(texture.image, 0.75, 0.75) == Rgba8{0x06, 0x05, 0x04, 0x40});
}

TEST_CASE("[0003-CA-09] the mark is MUX and the scale 2 or 4; any other value counts as no mark") {
    CHECK(ReadMarkScale(Make({'M', 'U', 'X', 2})) == 2);
    CHECK(ReadMarkScale(Make({'M', 'U', 'X', 4, 0, 0, 2, 0})) == 4);
    for (const Bytes& file :
         {Bytes{}, Make({'M', 'U', 'X'}), Make({'M', 'U', 'X', 0}), Make({'M', 'U', 'X', 1}),
          Make({'M', 'U', 'X', 3}), Make({'M', 'U', 'X', 8}), Make({'m', 'u', 'x', 2}),
          Make({'X', 'M', 'U', 'X', 2}), Make({0x00, 0x00, 0x02, 0x00})}) {
        CAPTURE(file.size());
        CHECK(ReadMarkScale(file) == 1);
    }
}

TEST_CASE(
    "[0003-CA-09] the enlargement and the mark give the results of the examples of the knowledge center "
    "and of the plan") {
    struct Example {
        TextureSize original;
        Prefix prefix;
        TextureSize enlarged;
        TextureSize logical;
    };
    // "Aumento e MUX", and the 3 × 2 of the plan of slice 3. With the scale 4, a side of 2 enlarged stays
    // smaller than the scale, and the logical size uses 1.
    for (const Example& example :
         {Example{{28, 28}, kNoMark, {32, 32}, {32, 32}}, Example{{173, 39}, kNoMark, {256, 64}, {256, 64}},
          Example{{2048, 100}, kMarkOf2, {2048, 128}, {1024, 64}},
          Example{{3, 64}, kMarkOf4, {4, 64}, {1, 16}}, Example{{2, 64}, kMarkOf4, {2, 64}, {2, 64}},
          Example{{3, 2}, kNoMark, {4, 2}, {4, 2}}}) {
        CAPTURE(example.original.width);
        CAPTURE(example.original.height);
        const SourceTexture texture =
            Opened(TgaFile(static_cast<std::uint16_t>(example.original.width),
                           static_cast<std::uint16_t>(example.original.height), example.prefix));
        CHECK(TextureSize{texture.image.Width(), texture.image.Height()} == example.enlarged);
        CHECK(texture.original == example.original);
        CHECK(texture.logical == example.logical);
        CHECK(MisplacedPixels(texture, PlacePixel) == 0);
        // Every pixel is opaque, and the texture still has its alpha channel.
        CHECK(texture.hasAlpha);
        CHECK_FALSE(texture.hasHoles);
    }

    // 1,025 × 10, without the mark and with a scale that is not 2 or 4.
    const std::string refusal = "the width of the texture is 1025 pixels, more than the 1024 allowed without "
                                "the mark MUX of scale 2 or 4";
    CHECK(Refusal(TgaFile(1025, 10)) == refusal);
    CHECK(Refusal(TgaFile(1025, 10, kMarkOf3)) == refusal);
}

TEST_CASE("[0003-CA-09] the image of the file stays in the top-left corner, with a black and transparent "
          "border") {
    const auto pixelAt = [](std::uint32_t x, std::uint32_t y) {
        return Rgba8{static_cast<std::uint8_t>(10U + x), static_cast<std::uint8_t>(20U + y), 30, 200};
    };
    const SourceTexture texture = Opened(TgaFile(3, 2, kNoMark, pixelAt));
    REQUIRE(texture.image.Width() == 4);
    REQUIRE(texture.image.Height() == 2);
    CHECK(texture.image.At(0, 0) == Rgba8{10, 20, 30, 200});
    CHECK(texture.image.At(2, 0) == Rgba8{12, 20, 30, 200});
    CHECK(texture.image.At(0, 1) == Rgba8{10, 21, 30, 200});
    CHECK(texture.image.At(3, 0) == Rgba8{0, 0, 0, 0});
    CHECK(texture.image.At(3, 1) == Rgba8{0, 0, 0, 0});
    CHECK(MisplacedPixels(texture, pixelAt) == 0);
}

TEST_CASE("[0003-CA-09] the texture has holes with an alpha from 0 to 63, and not with alphas from 64") {
    CHECK(Opened(OnePixelFile(0)).hasHoles);
    CHECK(Opened(OnePixelFile(1)).hasHoles);
    CHECK(Opened(OnePixelFile(63)).hasHoles);
    CHECK_FALSE(Opened(OnePixelFile(64)).hasHoles);
    CHECK_FALSE(Opened(OnePixelFile(255)).hasHoles);

    // One pixel of 63 among opaque ones is enough.
    const auto onePixelOf63 = [](std::uint32_t x, std::uint32_t y) {
        return Rgba8{1, 2, 3, static_cast<std::uint8_t>(x == 2 && y == 1 ? 63 : 255)};
    };
    CHECK(Opened(TgaFile(3, 2, kNoMark, onePixelOf63)).hasHoles);
}

TEST_CASE("[0003-CA-09] the transparent border does not make holes") {
    // 3 × 2 opaque, enlarged to 4 × 2 with a column of alpha 0.
    const SourceTexture texture = Opened(TgaFile(3, 2));
    REQUIRE(texture.image.Width() == 4);
    CHECK(texture.image.At(3, 0).a == 0);
    CHECK_FALSE(texture.hasHoles);
}

TEST_CASE("[0003-CA-09] each side goes from 1 to 1024 pixels, times the scale of the mark") {
    SUBCASE("without the mark") {
        CHECK(Opened(TgaFile(1024, 1)).original == TextureSize{1024, 1});
        CHECK(Opened(TgaFile(1, 1024)).original == TextureSize{1, 1024});
        CHECK(Refusal(TgaFile(1025, 1)) ==
              "the width of the texture is 1025 pixels, more than the 1024 allowed "
              "without the mark MUX of scale 2 or 4");
        CHECK(Refusal(TgaFile(1, 1025)) ==
              "the height of the texture is 1025 pixels, more than the 1024 allowed "
              "without the mark MUX of scale 2 or 4");
        CHECK(Refusal(TgaFile(1025, 1, kMarkOf3)) == "the width of the texture is 1025 pixels, more than the "
                                                     "1024 allowed without the mark MUX of scale 2 or 4");
    }

    SUBCASE("with the scale 2") {
        CHECK(Opened(TgaFile(2048, 1, kMarkOf2)).original == TextureSize{2048, 1});
        CHECK(Opened(TgaFile(1, 2048, kMarkOf2)).original == TextureSize{1, 2048});
        CHECK(
            Refusal(TgaFile(2049, 1, kMarkOf2)) ==
            "the width of the texture is 2049 pixels, more than the 2048 allowed by the mark MUX of scale 2");
        CHECK(Refusal(TgaFile(1, 2049, kMarkOf2)) == "the height of the texture is 2049 pixels, more than "
                                                     "the 2048 allowed by the mark MUX of scale 2");
    }

    SUBCASE("with the scale 4") {
        CHECK(Opened(TgaFile(4096, 1, kMarkOf4)).original == TextureSize{4096, 1});
        CHECK(Opened(TgaFile(1, 4096, kMarkOf4)).original == TextureSize{1, 4096});
        CHECK(
            Refusal(TgaFile(4097, 1, kMarkOf4)) ==
            "the width of the texture is 4097 pixels, more than the 4096 allowed by the mark MUX of scale 4");
        CHECK(Refusal(TgaFile(1, 4097, kMarkOf4)) == "the height of the texture is 4097 pixels, more than "
                                                     "the 4096 allowed by the mark MUX of scale 4");
    }

    SUBCASE("a side of 0") {
        CHECK(Refusal(TgaFile(0, 2)) == "the width of the texture is 0 pixels");
        CHECK(Refusal(TgaFile(2, 0)) == "the height of the texture is 0 pixels");
    }
}

TEST_CASE("[0003-CA-09] a .OZT cut before the end of its header or of its pixels is refused") {
    const Bytes file = KnowledgeCenterTexture();
    const auto first = [&file](std::size_t count) {
        return Bytes(file.begin(), file.begin() + static_cast<std::ptrdiff_t>(count));
    };
    CHECK(Refusal(Bytes{}) ==
          "the data is cut in the prefix: 4 bytes from byte 0, but the data ends at byte 0");
    CHECK(Refusal(Make({'M', 'U', 'X'})) ==
          "the data is cut in the prefix: 4 bytes from byte 0, but the data ends at byte 3");
    CHECK(Refusal(first(4)) ==
          "the data is cut in the header of the TGA: 18 bytes from byte 4, but the data ends at byte 4");
    CHECK(Refusal(first(21)) ==
          "the data is cut in the header of the TGA: 18 bytes from byte 4, but the data ends at byte 21");
    CHECK(Refusal(first(22)) ==
          "the data is cut in the pixels: 16 bytes from byte 22, but the data ends at byte 22");
    CHECK(Refusal(first(37)) ==
          "the data is cut in the pixels: 16 bytes from byte 22, but the data ends at byte 37");
}

TEST_CASE("[0003-CA-09] the prefix and the bytes after the pixels do not change the texture") {
    const SourceTexture expected = Opened(KnowledgeCenterTexture());

    Bytes bytesAfter = KnowledgeCenterTexture();
    bytesAfter.insert(bytesAfter.end(), 3, std::byte{0x2A});

    for (const Bytes& file : {WithPrefix(KnowledgeCenterTexture(), Prefix{'A', 'B', 'C', 'D'}),
                              WithPrefix(KnowledgeCenterTexture(), kMarkOf3), bytesAfter}) {
        const SourceTexture texture = Opened(file);
        CHECK(texture.image == expected.image);
        CHECK(texture.original == expected.original);
        CHECK(texture.logical == expected.logical);
        CHECK(texture.hasHoles == expected.hasHoles);
    }

    // The mark changes only the logical size: 2 × 2 with the scale 2 gives 1 × 1.
    const SourceTexture marked = Opened(WithPrefix(KnowledgeCenterTexture(), kMarkOf2));
    CHECK(marked.image == expected.image);
    CHECK(marked.original == expected.original);
    CHECK(marked.logical == TextureSize{1, 1});
    CHECK(marked.hasHoles);
}

TEST_CASE("[0003-CA-09] a .OZT with an identification, a palette, another type or other bits per pixel is "
          "refused") {
    const Bytes file = KnowledgeCenterTexture();
    CHECK(Refusal(With(file, 4, 1)) ==
          "the TGA has an identification of 1 byte, which the files of the original game do not have");
    CHECK(Refusal(With(file, 4, 12)) ==
          "the TGA has an identification of 12 bytes, which the files of the original game do not have");
    CHECK(Refusal(With(file, 5, 1)) ==
          "the TGA has a palette of type 1, which the files of the original game do not have");
    for (const std::uint8_t type : std::initializer_list<std::uint8_t>{0, 1, 3, 10}) {
        CAPTURE(type);
        CHECK(
            Refusal(With(file, 6, type)) ==
            "the TGA has the type of image " + std::to_string(type) +
                ": the Nexum reads only the type 2, true color without compression, the one of the files of "
                "the original game");
    }
    // Monster/wolfa02.OZT, of 24 bits, is the case the knowledge center measured.
    CHECK(Refusal(With(file, 20, 24)) ==
          "the TGA has 24 bits per pixel, and the original game reads only 32");
    CHECK(Refusal(With(file, 20, 16)) ==
          "the TGA has 16 bits per pixel, and the original game reads only 32");
}

TEST_CASE("[0003-CA-09] a .OZT whose first pixel is not the bottom-left one is refused") {
    const Bytes file = KnowledgeCenterTexture();
    CHECK(Refusal(With(file, 21, 0x28)) == "the first pixel of the TGA is in the top-left corner, and in the "
                                           "files of the original game it is in the bottom-left one");
    CHECK(Refusal(With(file, 21, 0x18)) == "the first pixel of the TGA is in the bottom-right corner, and in "
                                           "the files of the original game it is in the bottom-left one");
    CHECK(Refusal(With(file, 21, 0x38)) ==
          "the first pixel of the TGA is in the top-right corner, and in the "
          "files of the original game it is in the bottom-left one");

    // The bits of the alpha in the descriptor do not change the reading: the fourth byte is always the alpha.
    const SourceTexture expected = Opened(file);
    CHECK(Opened(With(file, 21, 0x00)).image == expected.image);
    CHECK(Opened(With(file, 21, 0x0F)).image == expected.image);
}

TEST_CASE(
    "[0003-CA-12] of the refusals of a .OZT, only the bits per pixel and a side larger than the limit are "
    "those of the original game") {
    struct Case {
        Bytes file;
        std::string_view reasonStart;
        bool originalRefusesToo = false;
    };
    const Bytes file = KnowledgeCenterTexture();
    const Bytes cut(file.begin(), file.begin() + 37);
    for (const Case& refused : {
             Case{With(file, 20, 24), "the TGA has 24 bits per pixel", true},
             Case{With(file, 20, 16), "the TGA has 16 bits per pixel", true},
             Case{TgaFile(1025, 1), "the width of the texture is 1025 pixels, more than", true},
             Case{TgaFile(1, 2049, kMarkOf2), "the height of the texture is 2049 pixels, more than", true},
             // What the original game refuses comes first, even with a field that it ignores and that the
             // Nexum refuses (the review of slice 3).
             Case{With(With(file, 6, 10), 20, 24), "the TGA has 24 bits per pixel", true},
             Case{With(TgaFile(1025, 1), 4, 1), "the width of the texture is 1025 pixels, more than", true},
             Case{Make({'M', 'U', 'X'}), "the data is cut in the prefix", false},
             Case{Bytes(file.begin(), file.begin() + 21), "the data is cut in the header of the TGA", false},
             Case{cut, "the data is cut in the pixels", false},
             Case{With(file, 4, 1), "the TGA has an identification", false},
             Case{With(file, 5, 1), "the TGA has a palette", false},
             Case{With(file, 6, 10), "the TGA has the type of image 10", false},
             Case{With(file, 21, 0x28), "the first pixel of the TGA is in the top-left corner", false},
             Case{TgaFile(0, 2), "the width of the texture is 0 pixels", false},
         }) {
        CAPTURE(refused.reasonStart);
        const auto opened = OpenTgaTexture(refused.file);
        REQUIRE_FALSE(opened.has_value());
        CHECK(opened.error().message.starts_with(refused.reasonStart));
        CHECK(opened.error().originalRefusesToo == refused.originalRefusesToo);
    }
}

} // namespace
