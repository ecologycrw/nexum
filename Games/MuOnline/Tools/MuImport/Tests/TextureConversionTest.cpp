// The conversion of the textures (CA-10 of slice 3): each texture that a reading gives becomes the texture of
// the engine with the same image and sizes, the alpha channel of its kind of file, its holes, the conversion
// version of the importer and the SHA-256 of the whole file, and is written and read back the same. The .OZT
// of 2 × 2 is the one of the knowledge center (docs/specs/formatos/texturas-ozj-ozt.md, "Vetores"); the JPEG
// is written by Tests/JpegWriter.hpp.
#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "JpegWriter.hpp"
#include "KnowledgeCenterTexture.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/TextureConversion.hpp"
#include "MuImport/Formats/Texture/TextureFile.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace {

using Bytes = std::vector<std::byte>;
using muimport::convert::ConvertTexture;
using muimport::convert::kConversionVersion;
using muimport::formats::OpenJpegTexture;
using muimport::formats::OpenTgaTexture;
using muimport::formats::SourceTexture;
using nexum::assets::ParseTexture;
using nexum::assets::Texture;
using nexum::assets::TextureSize;
using nexum::assets::WriteTexture;
using nexum::core::Rgba8;
using nexum::core::Sha256Of;

[[nodiscard]] Bytes Make(std::initializer_list<std::uint8_t> values) {
    Bytes bytes;
    for (const std::uint8_t value : values) {
        bytes.push_back(std::byte{value});
    }
    return bytes;
}

// The .OZT of 2 × 2 of the knowledge center ("Vetores", ".OZT de 2 × 2"), with an alpha of 0x3F in its
// top-left pixel.
[[nodiscard]] Bytes KnowledgeCenterTexture() {
    return muimport::tests::KnowledgeCenterTgaTexture();
}

// Its pixels in RGBA, from the top row.
constexpr std::array<Rgba8, 4> kKnowledgeCenterPixels{
    Rgba8{0x09, 0x08, 0x07, 0x3F}, Rgba8{0x0C, 0x0B, 0x0A, 0x00}, Rgba8{0x03, 0x02, 0x01, 0xFF},
    Rgba8{0x06, 0x05, 0x04, 0x40}};

// A .OZT of `width` × `height` whose pixels are all `pixel`, after the prefix given and the header of the
// files of the original game.
[[nodiscard]] Bytes TgaFile(std::uint16_t width, std::uint16_t height,
                            const std::array<std::uint8_t, 4>& prefix, const Rgba8& pixel) {
    Bytes file;
    for (const std::uint8_t value : prefix) {
        file.push_back(std::byte{value});
    }
    const auto low = [](std::uint16_t value) { return static_cast<std::uint8_t>(value & 0xFFU); };
    const auto high = [](std::uint16_t value) { return static_cast<std::uint8_t>(value >> 8U); };
    const Bytes header = Make({0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                               low(width), high(width), low(height), high(height), 0x20, 0x08});
    file.insert(file.end(), header.begin(), header.end());
    const std::size_t pixelCount = static_cast<std::size_t>(width) * height;
    for (std::size_t index = 0; index < pixelCount; ++index) {
        for (const std::uint8_t value : {pixel.b, pixel.g, pixel.r, pixel.a}) {
            file.push_back(std::byte{value});
        }
    }
    return file;
}

constexpr std::array<std::uint8_t, 4> kNoMark{0x00, 0x00, 0x02, 0x00};
constexpr std::array<std::uint8_t, 4> kMarkOf4{'M', 'U', 'X', 4};

// A gray .OZJ of `width` × `height`, whose samples are all 178, after a prefix of zeros.
[[nodiscard]] Bytes GrayJpegFile(std::uint16_t width, std::uint16_t height) {
    Bytes file(muimport::formats::kJpegTexturePrefixSize, std::byte{0x00});
    const Bytes jpeg = muimport::tests::FlatJpeg(
        muimport::tests::JpegImage{
            .width = width, .height = height, .colors = muimport::tests::JpegColors::Gray},
        50);
    file.insert(file.end(), jpeg.begin(), jpeg.end());
    return file;
}

[[nodiscard]] SourceTexture OpenedTga(std::span<const std::byte> file) {
    auto opened = OpenTgaTexture(file);
    REQUIRE(opened.has_value());
    return std::move(*opened);
}

[[nodiscard]] SourceTexture OpenedJpeg(std::span<const std::byte> file) {
    auto opened = OpenJpegTexture(file);
    REQUIRE(opened.has_value());
    return std::move(*opened);
}

// The texture written in the format of the engine, which reads back the same, and the size of its file.
[[nodiscard]] std::size_t WrittenSize(const Texture& texture) {
    const auto written = WriteTexture(texture);
    REQUIRE(written.has_value());
    const auto readBack = ParseTexture(*written);
    REQUIRE(readBack.has_value());
    CHECK(*readBack == texture);
    return written->size();
}

TEST_CASE("[0003-CA-10] the .OZT of 2 × 2 of the knowledge center becomes a texture of the engine of 332 "
          "bytes, with an alpha channel and holes") {
    const Bytes file = KnowledgeCenterTexture();
    const Texture texture = ConvertTexture(OpenedTga(file), Sha256Of(file));
    REQUIRE(texture.image.Width() == 2);
    REQUIRE(texture.image.Height() == 2);
    const auto pixels = texture.image.Pixels();
    CHECK(std::vector<Rgba8>(pixels.begin(), pixels.end()) ==
          std::vector<Rgba8>(kKnowledgeCenterPixels.begin(), kKnowledgeCenterPixels.end()));
    CHECK(texture.original == TextureSize{2, 2});
    CHECK(texture.logical == TextureSize{2, 2});
    CHECK(texture.hasAlpha);
    CHECK(texture.hasHoles);
    CHECK(texture.conversionVersion == kConversionVersion);
    CHECK(nexum::core::ToString(texture.source) ==
          "d8318e93207d817224ebfe2d2dccd57b8360659bda0125074c3a9053e2cdbe62");
    CHECK(WrittenSize(texture) == 332);
}

TEST_CASE("[0003-CA-10] a .OZT whose pixels are all opaque keeps its alpha channel, without holes") {
    const Bytes file = TgaFile(3, 2, kNoMark, Rgba8{10, 20, 30, 255});
    const Texture texture = ConvertTexture(OpenedTga(file), Sha256Of(file));
    REQUIRE(texture.image.Width() == 4);
    REQUIRE(texture.image.Height() == 2);
    CHECK(texture.image.At(2, 1) == Rgba8{10, 20, 30, 255});
    // The border of a texture with transparency is black and transparent.
    CHECK(texture.image.At(3, 0) == Rgba8{0, 0, 0, 0});
    CHECK(texture.original == TextureSize{3, 2});
    CHECK(texture.logical == TextureSize{4, 2});
    CHECK(texture.hasAlpha);
    CHECK_FALSE(texture.hasHoles);
    CHECK(texture.source == Sha256Of(file));
    // 316 bytes before the pixels, and 4 × 2 pixels of 4 bytes.
    CHECK(WrittenSize(texture) == 348);
}

TEST_CASE("[0003-CA-10] a .OZJ becomes a texture without an alpha channel, with an alpha of 255") {
    const Bytes file = GrayJpegFile(3, 2);
    const Texture texture = ConvertTexture(OpenedJpeg(file), Sha256Of(file));
    REQUIRE(texture.image.Width() == 4);
    REQUIRE(texture.image.Height() == 2);
    CHECK(texture.image.At(2, 1) == Rgba8{178, 178, 178, 255});
    // The border of a texture without transparency is black and opaque.
    CHECK(texture.image.At(3, 0) == Rgba8{0, 0, 0, 255});
    CHECK(texture.original == TextureSize{3, 2});
    CHECK(texture.logical == TextureSize{4, 2});
    CHECK_FALSE(texture.hasAlpha);
    CHECK_FALSE(texture.hasHoles);
    CHECK(texture.conversionVersion == kConversionVersion);
    CHECK(texture.source == Sha256Of(file));
    CHECK(WrittenSize(texture) == 348);
}

// The SHA-256 of the whole file of the engine that the texture gives with the conversion version 1, of commit
// 99ec8aa. A new conversion version changes only its 4 bytes in the key NexumTexture, as it changes every
// cache; the version that the conversion gives is checked first.
[[nodiscard]] std::string DigestWithVersionOne(Texture texture) {
    CHECK(texture.conversionVersion == kConversionVersion);
    texture.conversionVersion = 1;
    const auto written = WriteTexture(texture);
    REQUIRE(written.has_value());
    return nexum::core::ToString(Sha256Of(*written));
}

// The mark of the low alphas changed its name in slice 4, from the cutout to the holes, and kept its bit
// (decision 8 of the spec of slice 4). The SHA-256 of each file was taken from the conversion before the new
// name, at commit 99ec8aa, so the caches written before stay valid.
TEST_CASE("[0004-CA-22] the mark of the holes keeps every byte of the cache written before its new name") {
    SUBCASE("the .OZT of 2 × 2 of the knowledge center, with holes") {
        const Bytes file = KnowledgeCenterTexture();
        const Texture texture = ConvertTexture(OpenedTga(file), Sha256Of(file));
        CHECK(texture.hasHoles);
        CHECK(DigestWithVersionOne(texture) ==
              "a4b322dc2e684657e527723abebe5109662b9b4fa219a4d1041b8e85bf251310");
    }
    SUBCASE("a .OZT whose pixels are all opaque, without holes") {
        const Bytes file = TgaFile(3, 2, kNoMark, Rgba8{10, 20, 30, 255});
        const Texture texture = ConvertTexture(OpenedTga(file), Sha256Of(file));
        CHECK_FALSE(texture.hasHoles);
        CHECK(DigestWithVersionOne(texture) ==
              "b009300b637a0247df465d7a0b5a4123381624dd43680b1bbc6ce802a2e772a6");
    }
    SUBCASE("a .OZJ, without an alpha channel") {
        const Bytes file = GrayJpegFile(3, 2);
        const Texture texture = ConvertTexture(OpenedJpeg(file), Sha256Of(file));
        CHECK_FALSE(texture.hasHoles);
        CHECK(DigestWithVersionOne(texture) ==
              "9ea0f555d1446ef1ceeef094d984c8797a7c43a24a968ff4f37662abd7968a73");
    }
}

TEST_CASE("[0003-CA-10] the size in the file and the logical size of a texture with the mark go to the "
          "texture of the engine") {
    // 3 × 64 with the mark of scale 4 ("Aumento e MUX"): enlarged to 4 × 64, with the logical size 1 × 16.
    const Bytes file = TgaFile(3, 64, kMarkOf4, Rgba8{1, 2, 3, 200});
    const Texture texture = ConvertTexture(OpenedTga(file), Sha256Of(file));
    CHECK(texture.image.Width() == 4);
    CHECK(texture.image.Height() == 64);
    CHECK(texture.original == TextureSize{3, 64});
    CHECK(texture.logical == TextureSize{1, 16});
    CHECK(WrittenSize(texture) == 316 + (4 * 64 * 4));
}

} // namespace
