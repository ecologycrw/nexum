// The light of the ground with the numbers of the MU (Mu/Ground/GroundNumbers.hpp and GroundLight.hpp), in
// the two choices of the light on the slopes, against the examples of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md, sections 6.4 and 11.3). The calculation itself is proved in the
// kit, with other numbers (Kit/GridRpg/Tests/LightGridTest.cpp).
//
// The margins: the knowledge center writes the parts with five decimals, or with three, so each one is right
// up to half of its last one. The colors are whole numbers and have no margin: worked out again from the
// description alone, with 40 digits, the light nearest to another color is the 95.99537 of the edge of the
// bridge, 0.0046 of a level away. The rounding of a float is hundreds of times smaller.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "GroundOfTests.hpp"
#include "Mu/Ground/GroundLight.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"

namespace {

using ground_of_tests::kMapSize;
using ground_of_tests::MapOfTests;
using mu::ground::CornerLightsOf;
using mu::ground::kBattleCastleFolder;
using mu::ground::kDefaultSlopeLight;
using mu::ground::SlopeLight;
using mu::ground::SlopeLightNamed;
using mu::ground::SlopeRuleOf;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec3;
using nexum::gridrpg::CornerColor;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::LightGrid;
using nexum::gridrpg::SlopeFactorAt;
using nexum::gridrpg::SlopeRule;

constexpr std::uint32_t kLorenciaFolder = 1;

// The heights of the four corners of a cell, in the order of the examples: around it, from (x, y).
struct Corners {
    float corner;
    float alongX;
    float across;
    float alongY;
};

// An example of the section 6.4: a corner of Lorencia, its light and its color in the two choices.
struct Example {
    std::string_view place;
    GridCell corner;
    Corners heights;
    Rgba8 image;
    double part2021;
    Rgba8 color2021;
};

constexpr std::array<Example, 4> kExamples{{
    {.place = "level ground",
     .corner = {.x = 143, .y = 123},
     .heights = {165.0F, 165.0F, 165.0F, 165.0F},
     .image = {.r = 161, .g = 159, .b = 162, .a = 255},
     .part2021 = 1.0,
     .color2021 = {.r = 161, .g = 159, .b = 162, .a = 255}},
    {.place = "a gentle slope",
     .corner = {.x = 184, .y = 121},
     .heights = {219.0F, 223.5F, 208.5F, 202.5F},
     .image = {.r = 92, .g = 97, .b = 101, .a = 255},
     .part2021 = 0.88994,
     .color2021 = {.r = 81, .g = 86, .b = 89, .a = 255}},
    {.place = "the edge of the bridge",
     .corner = {.x = 160, .y = 130},
     .heights = {165.0F, 165.0F, 22.5F, 22.5F},
     .image = {.r = 254, .g = 249, .b = 243, .a = 255},
     .part2021 = 0.37793,
     .color2021 = {.r = 95, .g = 94, .b = 91, .a = 255}},
    {.place = "the bank of the river",
     .corner = {.x = 171, .y = 122},
     .heights = {22.5F, 165.0F, 165.0F, 22.5F},
     .image = {.r = 71, .g = 94, .b = 86, .a = 255},
     .part2021 = 0.37793,
     .color2021 = {.r = 26, .g = 35, .b = 32, .a = 255}},
}};

void CheckNear(double number, double expected, double margin) {
    CAPTURE(number);
    CAPTURE(expected);
    CHECK(std::abs(number - expected) <= margin);
}

// The four examples in one map, level elsewhere.
[[nodiscard]] HeightGrid HeightsOfExamples() {
    MapOfTests map(165.0F);
    for (const Example& example : kExamples) {
        const Corners& heights = example.heights;
        map.SetCell(example.corner, heights.corner, heights.alongX, heights.across, heights.alongY);
    }
    return map.Read();
}

// The image of the light of that map: the pixel of the corner (x, y) is in the column x and in the row
// 255 - y from the top (the spec, section 6.1).
[[nodiscard]] Image ImageOfExamples() {
    Image image(256, 256, {.r = 10, .g = 20, .b = 30, .a = 255});
    for (const Example& example : kExamples) {
        image.At(static_cast<std::uint32_t>(example.corner.x),
                 static_cast<std::uint32_t>(255 - example.corner.y)) = example.image;
    }
    return image;
}

[[nodiscard]] LightGrid LightOf(const HeightGrid& heights, const Image& image, SlopeLight choice,
                                std::uint32_t folder = kLorenciaFolder) {
    auto lights = CornerLightsOf(image, heights.Size());
    REQUIRE(lights.has_value());
    auto light = LightGrid::FromColors(heights, *std::move(lights), SlopeRuleOf(choice, folder));
    REQUIRE(light.has_value());
    return *std::move(light);
}

[[nodiscard]] Rgba8 ColorAt(const LightGrid& light, GridCell corner) {
    return CornerColor(light.BaseAt(corner).value_or(Vec3{}));
}

// The part of the light that the first corner of a cell keeps in the choice of 2021.
[[nodiscard]] double PartOf(const Corners& heights, std::uint32_t folder = kLorenciaFolder) {
    constexpr GridCell kCell{.x = 40, .y = 50};
    MapOfTests map(100.0F);
    map.SetCell(kCell, heights.corner, heights.alongX, heights.across, heights.alongY);
    const std::optional<SlopeRule> rule = SlopeRuleOf(SlopeLight::Source2021, folder);
    REQUIRE(rule.has_value());
    return SlopeFactorAt(map.Read(), rule.value_or(SlopeRule{}), kCell);
}

} // namespace

TEST_CASE("[0010-CA-14] as MuMain shows Lorencia, the slopes have just the light of the image") {
    const LightGrid light = LightOf(HeightsOfExamples(), ImageOfExamples(), SlopeLight::MuMain);
    for (const Example& example : kExamples) {
        CAPTURE(example.place);
        CHECK(ColorAt(light, example.corner) == example.image);
    }
}

TEST_CASE("[0010-CA-14] with the light of 2021, the slopes of the examples have their colors") {
    const HeightGrid heights = HeightsOfExamples();
    const LightGrid light = LightOf(heights, ImageOfExamples(), SlopeLight::Source2021);
    for (const Example& example : kExamples) {
        CAPTURE(example.place);
        const std::optional<SlopeRule> rule = SlopeRuleOf(SlopeLight::Source2021, kLorenciaFolder);
        REQUIRE(rule.has_value());
        CheckNear(SlopeFactorAt(heights, rule.value_or(SlopeRule{}), example.corner), example.part2021,
                  0.000'005);
        CHECK(ColorAt(light, example.corner) == example.color2021);
    }
    // The ground around them is level, and keeps its light.
    CHECK(ColorAt(light, {.x = 20, .y = 20}) == Rgba8{.r = 10, .g = 20, .b = 30, .a = 255});
}

TEST_CASE("[0010-CA-14] with the light of 2021, a slope is darker on the sides away from the sun") {
    // The table of the section 11.3.
    CHECK(PartOf({0.0F, 0.0F, 0.0F, 0.0F}) == 1.0);
    CheckNear(PartOf({0.0F, 100.0F, 100.0F, 0.0F}), 0.5, 0.000'000'001);
    CheckNear(PartOf({100.0F, 100.0F, 0.0F, 0.0F}), 0.5, 0.000'000'001);
    CHECK(PartOf({100.0F, 0.0F, 0.0F, 100.0F}) == 1.0);
    CheckNear(PartOf({165.0F, 165.0F, 22.5F, 22.5F}), 0.378, 0.0005);
    // Worked out by hand: a wall that turns its back to the sun would have 0.5 - 450 / 714, and is dark.
    CHECK(PartOf({500.0F, 1'000.0F, 500.0F, 0.0F}) == 0.0);
}

TEST_CASE("[0010-CA-14] the last column and the last row of a map take their slope from the first ones") {
    MapOfTests map(100.0F);
    // The first column is lower beside the corner (255, 30), and the first row, beside the corner (30, 255).
    map.SetHeight({.x = 0, .y = 30}, 0.0F);
    map.SetHeight({.x = 0, .y = 31}, 0.0F);
    map.SetHeight({.x = 30, .y = 0}, 0.0F);
    map.SetHeight({.x = 31, .y = 0}, 0.0F);
    // The other way around: the ground rises into the first column beside the corner (255, 60).
    map.SetHeight({.x = 0, .y = 60}, 200.0F);
    map.SetHeight({.x = 0, .y = 61}, 200.0F);
    const LightGrid light =
        LightOf(map.Read(), Image(256, 256, {.r = 200, .g = 100, .b = 50, .a = 255}), SlopeLight::Source2021);
    constexpr Rgba8 kWhole{.r = 200, .g = 100, .b = 50, .a = 255};
    constexpr Rgba8 kHalf{.r = 100, .g = 50, .b = 25, .a = 255};
    // Down to +y and up to +x keep half; down to +x keeps everything.
    CHECK(ColorAt(light, {.x = 30, .y = 255}) == kHalf);
    CHECK(ColorAt(light, {.x = 255, .y = 60}) == kHalf);
    CHECK(ColorAt(light, {.x = 255, .y = 30}) == kWhole);
    CHECK(ColorAt(light, {.x = 255, .y = 90}) == kWhole);
}

TEST_CASE("[0010-CA-14] the Battle Castle, the map 30, has another sun in the light of 2021") {
    REQUIRE(mu::world::MapFolderOf(30) == kBattleCastleFolder);
    const std::optional<SlopeRule> castle = SlopeRuleOf(SlopeLight::Source2021, kBattleCastleFolder);
    REQUIRE(castle.has_value());
    // Worked out by hand from the sun (0.5; -1; 1): up to +x, 0.5 × 0.7071 + 0.5; down to +y, -0.7071 and
    // 0.7071 + 0.5.
    CHECK(PartOf({0.0F, 0.0F, 0.0F, 0.0F}, kBattleCastleFolder) == 1.0);
    CheckNear(PartOf({0.0F, 100.0F, 100.0F, 0.0F}, kBattleCastleFolder), 0.853'553'391, 0.000'000'001);
    CheckNear(PartOf({100.0F, 100.0F, 0.0F, 0.0F}, kBattleCastleFolder), 0.5, 0.000'000'001);
    // Of its own: the ground beside it in the list of the maps has the common one.
    CheckNear(PartOf({0.0F, 100.0F, 100.0F, 0.0F}, kBattleCastleFolder - 1), 0.5, 0.000'000'001);
    CheckNear(PartOf({0.0F, 100.0F, 100.0F, 0.0F}, kBattleCastleFolder + 1), 0.5, 0.000'000'001);
    // As MuMain shows it, no map has a rule for the slopes.
    CHECK_FALSE(SlopeRuleOf(SlopeLight::MuMain, kBattleCastleFolder).has_value());
}

TEST_CASE("[0010-CA-14] the choice of the slopes has the names of the settings, and MuMain is the default") {
    CHECK(kDefaultSlopeLight == SlopeLight::MuMain);
    CHECK(NameOf(SlopeLight::MuMain) == "mumain");
    CHECK(NameOf(SlopeLight::Source2021) == "source_2021");
    CHECK(SlopeLightNamed("mumain") == SlopeLight::MuMain);
    CHECK(SlopeLightNamed("source_2021") == SlopeLight::Source2021);
    // Any other name is the default, and its name shows that it was not the one asked for.
    for (const std::string_view unknown : {"", "source", "source_2021 ", "Source_2021", "2021"}) {
        CAPTURE(unknown);
        CHECK(SlopeLightNamed(unknown) == kDefaultSlopeLight);
        CHECK(NameOf(SlopeLightNamed(unknown)) != unknown);
    }
    // And so is a choice that does not exist, which is not the light of 2021.
    REQUIRE(SlopeRuleOf(SlopeLight::Source2021, kLorenciaFolder).has_value());
    CHECK_FALSE(SlopeRuleOf(static_cast<SlopeLight>(9), kLorenciaFolder).has_value());
}

TEST_CASE("[0010-CA-14] another choice changes the light of the map that is open, there and back") {
    const HeightGrid heights = HeightsOfExamples();
    LightGrid light = LightOf(heights, ImageOfExamples(), kDefaultSlopeLight);
    const auto checkAll = [&](auto expected) {
        for (const Example& example : kExamples) {
            CAPTURE(example.place);
            CHECK(ColorAt(light, example.corner) == expected(example));
        }
    };
    checkAll([](const Example& example) { return example.image; });
    // Only the grid of the light is asked: neither the image nor a file comes in again.
    light.UseSlopes(heights, SlopeRuleOf(SlopeLight::Source2021, kLorenciaFolder));
    checkAll([](const Example& example) { return example.color2021; });
    light.UseSlopes(heights, SlopeRuleOf(SlopeLight::MuMain, kLorenciaFolder));
    checkAll([](const Example& example) { return example.image; });
}

TEST_CASE("[0010-CA-14] the row y = 0 of a map is the last one of the image of its light") {
    // An image that is not a square, and no two pixels alike.
    constexpr nexum::gridrpg::GridSize kSmall{.columns = 3, .rows = 2};
    Image image(3, 2);
    std::uint8_t level = 0;
    for (Rgba8& pixel : image.Pixels()) {
        pixel.r = ++level;
    }
    const auto lights = CornerLightsOf(image, kSmall);
    REQUIRE(lights.has_value());
    std::vector<int> reds;
    for (const Rgba8& light : *lights) {
        reds.push_back(light.r);
    }
    CHECK(reds == std::vector<int>{4, 5, 6, 1, 2, 3});
}

TEST_CASE("[0010-CA-14] an image of the light with another size is refused, with the reason") {
    const auto refusal = [](std::uint32_t width, std::uint32_t height) -> std::string {
        const auto lights = CornerLightsOf(Image(width, height), kMapSize);
        return lights ? "no refusal" : lights.error().message;
    };
    CHECK(refusal(256, 256) == "no refusal");
    CHECK(refusal(128, 256) ==
          "the image of the light has 128 x 256 pixels, and the map has 256 x 256 corners");
    CHECK(refusal(256, 257) ==
          "the image of the light has 256 x 257 pixels, and the map has 256 x 256 corners");
    // As many pixels as corners, but not in their places.
    CHECK(refusal(512, 128) ==
          "the image of the light has 512 x 128 pixels, and the map has 256 x 256 corners");
    CHECK(refusal(0, 0) == "the image of the light has 0 x 0 pixels, and the map has 256 x 256 corners");
}
