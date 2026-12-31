#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::render::TextureSize;
using nexum::render::TextureStack;

namespace {

constexpr Rgba8 kA{.r = 1, .g = 2, .b = 3, .a = 4};
constexpr Rgba8 kB{.r = 11, .g = 12, .b = 13, .a = 14};
constexpr Rgba8 kC{.r = 21, .g = 22, .b = 23, .a = 24};
constexpr Rgba8 kD{.r = 31, .g = 32, .b = 33, .a = 34};
constexpr Rgba8 kWhite{.r = 255, .g = 255, .b = 255, .a = 255};

Image ImageOf(std::uint32_t width, std::uint32_t height, std::vector<Rgba8> pixels) {
    auto image = Image::FromPixels(width, height, std::move(pixels));
    REQUIRE(image.has_value());
    return *image;
}

std::string ReasonOf(std::span<const Image> images) {
    const auto refused = TextureStack::Create(images);
    REQUIRE_FALSE(refused.has_value());
    return refused.error().message;
}

} // namespace

TEST_CASE("[0010-CA-16] a stack enlarges each texture to the largest by repeating its points, in both "
          "directions, and a missing one is white") {
    // The widest has 4 columns and the tallest 2 rows.
    const std::array images{ImageOf(2, 1, {kA, kB}), ImageOf(1, 2, {kC, kD}), Image{},
                            ImageOf(4, 1, {kA, kB, kC, kD}), ImageOf(4, 2, {kA, kB, kC, kD, kD, kC, kB, kA})};
    const auto stack = TextureStack::Create(images);
    REQUIRE_MESSAGE(stack.has_value(), (stack ? "" : stack.error().message));
    CHECK(stack->Size() == TextureSize{.width = 4, .height = 2});
    CHECK(stack->LayerCount() == 5);
    const std::vector<Rgba8> expected{
        kA,     kA,     kB,     kB,     kA,     kA,     kB,     kB,     // Two columns and one row.
        kC,     kC,     kC,     kC,     kD,     kD,     kD,     kD,     // One column and two rows.
        kWhite, kWhite, kWhite, kWhite, kWhite, kWhite, kWhite, kWhite, // Missing.
        kA,     kB,     kC,     kD,     kA,     kB,     kC,     kD,     // One row.
        kA,     kB,     kC,     kD,     kD,     kC,     kB,     kA};    // As it was.
    CHECK(std::vector<Rgba8>(stack->Pixels().begin(), stack->Pixels().end()) == expected);
}

TEST_CASE("[0010-CA-16] a stack of missing textures is white, with one point in each") {
    const std::array<Image, 2> images{};
    const auto stack = TextureStack::Create(images);
    REQUIRE_MESSAGE(stack.has_value(), (stack ? "" : stack.error().message));
    CHECK(stack->Size() == TextureSize{.width = 1, .height = 1});
    CHECK(std::vector<Rgba8>(stack->Pixels().begin(), stack->Pixels().end()) == std::vector{kWhite, kWhite});
}

TEST_CASE("[0010-CA-16] a stack takes from 1 to 256 textures") {
    CHECK(ReasonOf({}) == "a texture stack must have between 1 and 256 textures, not 0");
    const std::vector<Image> many(257, Image(1, 1, kA));
    CHECK(TextureStack::Create(std::span(many).first(256)).has_value());
    CHECK(TextureStack::Create(std::span(many).first(1)).has_value());
    CHECK(ReasonOf(many) == "a texture stack must have between 1 and 256 textures, not 257");
}

TEST_CASE("[0010-CA-16] a texture that does not fit a whole number of times in the largest is refused") {
    const std::array wide{Image(8, 8, kA), Image(3, 8, kA)};
    CHECK(ReasonOf(wide) ==
          "texture 1 of the stack has 3x8 pixels, which do not fit a whole number of times in the 8x8 of the "
          "largest");
    const std::array tall{Image(8, 5, kA), Image{}, Image(8, 8, kA)};
    CHECK(ReasonOf(tall) ==
          "texture 0 of the stack has 8x5 pixels, which do not fit a whole number of times in the 8x8 of the "
          "largest");
    // The largest side of each direction may come from different textures.
    const std::array crossed{Image(8, 4, kA), Image(4, 8, kA)};
    CHECK(TextureStack::Create(crossed).has_value());
}

TEST_CASE("[0010-CA-16] a stack that is too large is refused before its memory is asked for") {
    const std::array side{Image(16385, 1, kA)};
    CHECK(ReasonOf(side) == "texture 0 of the stack has 16385x1 pixels, more than 16384 on a side");
    const std::array otherSide{Image(1, 1, kA), Image(1, 16385, kA)};
    CHECK(ReasonOf(otherSide) == "texture 1 of the stack has 1x16385 pixels, more than 16384 on a side");
    // Four layers of 16384 x 16384 points, from two thin images: one byte more than an upload may have.
    const std::array bytes{Image(16384, 1, kA), Image(1, 16384, kA), Image{}, Image{}};
    CHECK(ReasonOf(bytes) == "a texture stack may have at most 4294967295 bytes, not 4294967296");
}
