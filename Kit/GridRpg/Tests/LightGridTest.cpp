// The light of the ground: what each corner keeps for its slope, the change of the rule, and the color at the
// end (CA-14 of slice 10). The numbers are of the tests alone. The slopes are the ones of triangles of sides
// 3, 4 and 5, with cells of 8 (GroundMaps.hpp), so the expected parts were worked out by hand.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GroundMaps.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"

namespace {

using ground_test::GridOf;
using ground_test::kRules;
using ground_test::kSide;
using ground_test::LevelMap;
using ground_test::Map;
using ground_test::MapOf;
using nexum::core::Rgba8;
using nexum::core::Vec3;
using nexum::gridrpg::CornerColor;
using nexum::gridrpg::FarCorners;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::HeightGrid;
using nexum::gridrpg::HeightRules;
using nexum::gridrpg::LightGrid;
using nexum::gridrpg::SlopeFactorAt;
using nexum::gridrpg::SlopeRule;

constexpr float kNan = std::numeric_limits<float>::quiet_NaN();
constexpr float kInfinity = std::numeric_limits<float>::infinity();

// A sun low in the west. Level ground keeps 0.6 + 0.3 of its light.
constexpr SlopeRule kWestSun{.toSun = {-0.8, 0.3, 0.6}, .added = 0.3};
constexpr double kLevel = 0.9;
static_assert(kWestSun.IsComplete());

static_assert(!SlopeRule{}.IsComplete());
static_assert(!SlopeRule{.toSun = {0.0, 0.0, 0.0}, .added = 0.7}.IsComplete());
static_assert(SlopeRule{.toSun = {0.0, -0.2, 0.0}, .added = 0.0}.IsComplete());
static_assert(!SlopeRule{.toSun = {double{kNan}, 0.3, 0.6}, .added = 0.3}.IsComplete());
static_assert(!SlopeRule{.toSun = {0.3, double{kInfinity}, 0.6}, .added = 0.3}.IsComplete());
static_assert(!SlopeRule{.toSun = {0.3, 0.6, -double{kInfinity}}, .added = 0.3}.IsComplete());
static_assert(!SlopeRule{.toSun = {0.3, 0.3, 0.6}, .added = double{kNan}}.IsComplete());

constexpr GridCell kFirst{.x = 0, .y = 0};

// The part that the first corner of a cell keeps, with the heights of its corners in the order of the grid:
// (0, 0), (1, 0), (0, 1) and (1, 1).
[[nodiscard]] double PartOf(float corner, float alongX, float alongY, float across,
                            const SlopeRule& rule = kWestSun) {
    const HeightGrid heights = GridOf(MapOf({.columns = 2, .rows = 2}, {corner, alongX, alongY, across}));
    return SlopeFactorAt(heights, rule, kFirst);
}

[[nodiscard]] LightGrid LightOf(const HeightGrid& heights, std::vector<Rgba8> colors,
                                const std::optional<SlopeRule>& slopes) {
    auto light = LightGrid::FromColors(heights, std::move(colors), slopes);
    REQUIRE_MESSAGE(light.has_value(), (light ? "" : light.error().message));
    return *std::move(light);
}

// The base of a corner of the grid.
[[nodiscard]] Vec3 BaseOf(const LightGrid& light, GridCell corner) {
    const std::optional<Vec3> base = light.BaseAt(corner);
    REQUIRE(base.has_value());
    return base.value_or(Vec3{});
}

[[nodiscard]] std::vector<Vec3> AllOf(const LightGrid& light) {
    return {light.Base().begin(), light.Base().end()};
}

// Every level of an image of 8 bits, one for each corner of a grid of 16 x 16. The green goes the other way.
constexpr GridSize kEveryLevel{.columns = 16, .rows = 16};

[[nodiscard]] std::vector<Rgba8> EveryLevel() {
    std::vector<Rgba8> colors;
    for (int level = 0; level < 256; ++level) {
        const auto up = static_cast<std::uint8_t>(level);
        const auto down = static_cast<std::uint8_t>(255 - level);
        colors.push_back({.r = up, .g = down, .b = 7, .a = 0});
    }
    return colors;
}

} // namespace

TEST_CASE("[0010-CA-14] a corner keeps more of its light the more its slope faces the sun") {
    CHECK(PartOf(0, 0, 0, 0) == doctest::Approx(kLevel));
    // The sun is on the side of -x and, less, of +y.
    CHECK(PartOf(6, 0, 6, 0) == doctest::Approx(0.3));
    CHECK(PartOf(0, 0, 6, 6) == doctest::Approx(0.6));
    CHECK(PartOf(6, 6, 0, 0) == doctest::Approx(0.96));
    // Two ways at once: straight up is (1, 4, 8) / 9.
    CHECK(PartOf(2, 4, 1, 0) == doctest::Approx((5.2 / 9.0) + 0.3));
    // The heights count only by how much they differ.
    CHECK(PartOf(102, 104, 101, 100) == doctest::Approx((5.2 / 9.0) + 0.3));
}

TEST_CASE("[0010-CA-14] the part that a corner keeps is never below 0 nor above 1") {
    // 0.48 + 0.48 + 0.3 facing the sun, and less than 0 on a steep slope with its back to it.
    CHECK(PartOf(0, 6, 0, 6) == 1.0);
    CHECK(PartOf(15, 0, 15, 0) == 0.0);
    // The cut is of the part, before the light: a sun twice as strong gives no corner more than its light.
    const HeightGrid heights = GridOf(LevelMap({.columns = 2, .rows = 2}));
    const LightGrid light = LightOf(heights, std::vector<Rgba8>(4, {.r = 200, .g = 100, .b = 50, .a = 255}),
                                    SlopeRule{.toSun = {0.0, 0.0, 1.5}, .added = 0.7});
    CHECK(BaseOf(light, kFirst) == Vec3{200.0F, 100.0F, 50.0F});
}

TEST_CASE("[0010-CA-14] the slope of a corner is the triangle of the other three corners of its cell") {
    // Whatever the height of the corner itself, (1, 4, 8) / 9.
    for (const float corner : {-50.0F, 0.0F, 2.0F, 300.0F}) {
        CAPTURE(corner);
        CHECK(PartOf(corner, 4, 1, 0) == doctest::Approx((5.2 / 9.0) + 0.3));
    }
    // And only of its own cell: a wall in the next one changes nothing.
    const HeightGrid heights = GridOf(MapOf({.columns = 4, .rows = 2}, {0, 0, 0, 90, 0, 0, 0, 90}));
    CHECK(SlopeFactorAt(heights, kWestSun, {.x = 1, .y = 0}) == doctest::Approx(kLevel));
    CHECK(SlopeFactorAt(heights, kWestSun, {.x = 2, .y = 0}) == 1.0);
}

TEST_CASE(
    "[0010-CA-14] the slope at the end of the map follows the far corners of the rules of the heights") {
    HeightRules around = kRules;
    around.farCorners = FarCorners::GoAround;
    // The first column is 6 lower than the others. After the last one, the map goes on level, or goes around
    // and falls into the first one.
    const Map columns = MapOf({.columns = 3, .rows = 2}, {0, 6, 6, 0, 6, 6});
    constexpr GridCell kLastColumn{.x = 2, .y = 0};
    CHECK(SlopeFactorAt(GridOf(columns), kWestSun, kLastColumn) == doctest::Approx(kLevel));
    CHECK(SlopeFactorAt(GridOf(columns, around), kWestSun, kLastColumn) == doctest::Approx(0.3));
    // The same with the rows, and in the last corner of all, which has both ends.
    const Map rows = MapOf({.columns = 3, .rows = 3}, {0, 0, 0, 6, 6, 6, 6, 6, 6});
    for (const GridCell last : {GridCell{.x = 1, .y = 2}, GridCell{.x = 2, .y = 2}}) {
        CAPTURE(last.x);
        CHECK(SlopeFactorAt(GridOf(rows), kWestSun, last) == doctest::Approx(kLevel));
        CHECK(SlopeFactorAt(GridOf(rows, around), kWestSun, last) == doctest::Approx(0.96));
    }
}

TEST_CASE("[0010-CA-14] the slope next to a special cell is the one of the heights that came with the grid") {
    Map map = LevelMap({.columns = 3, .rows = 3}, 5.0F);
    map.attributes[4] = ground_test::kOneBit;
    const HeightGrid heights = GridOf(map);
    // The special height is there, in the ground that is drawn.
    REQUIRE(heights.CornerHeight({.x = 1, .y = 1}) == ground_test::kSpecial);
    for (const GridCell corner : {kFirst, GridCell{.x = 1, .y = 0}, GridCell{.x = 0, .y = 1}}) {
        CHECK(SlopeFactorAt(heights, kWestSun, corner) == doctest::Approx(kLevel));
    }
}

TEST_CASE("[0010-CA-14] a corner outside the grid keeps everything and has no light") {
    // Every corner of the grid faces away from the sun.
    const HeightGrid heights = GridOf(MapOf({.columns = 2, .rows = 2}, {15, 0, 15, 0}));
    const LightGrid light = LightOf(heights, std::vector<Rgba8>(4), kWestSun);
    REQUIRE(SlopeFactorAt(heights, kWestSun, kFirst) == 0.0);
    REQUIRE(light.BaseAt(kFirst).has_value());
    constexpr std::int32_t kFarthest = std::numeric_limits<std::int32_t>::max();
    for (const GridCell outside :
         {GridCell{.x = -1, .y = 0}, GridCell{.x = 0, .y = -1}, GridCell{.x = 2, .y = 0},
          GridCell{.x = 0, .y = 2}, GridCell{.x = kFarthest, .y = kFarthest}}) {
        CAPTURE(outside.x);
        CAPTURE(outside.y);
        CHECK(SlopeFactorAt(heights, kWestSun, outside) == 1.0);
        CHECK_FALSE(light.BaseAt(outside).has_value());
    }
}

TEST_CASE("[0010-CA-14] without a rule for the slopes, every corner has just the light it was given") {
    // The slopes are there, falling to +x and to +y as much as the side of a cell: with this sun, or with one
    // on the other side, the first corner would not keep its whole light. Straight up is (1, 1, 1) / 1.732.
    std::vector<float> heights;
    for (std::size_t place = 0; place < kEveryLevel.CellCount(); ++place) {
        const std::size_t steps = (place % kEveryLevel.columns) + (place / kEveryLevel.columns);
        heights.push_back(-kSide * static_cast<float>(steps));
    }
    const HeightGrid falling = GridOf(MapOf(kEveryLevel, heights));
    REQUIRE(SlopeFactorAt(falling, kWestSun, kFirst) == doctest::Approx(0.357735));
    const LightGrid light = LightOf(falling, EveryLevel(), std::nullopt);
    CHECK(light.Size() == kEveryLevel);
    REQUIRE(light.Base().size() == 256);
    for (int level = 0; level < 256; ++level) {
        CAPTURE(level);
        // Row by row from y = 0, and no level is lost at the end.
        const Vec3 base = BaseOf(light, {.x = level % 16, .y = level / 16});
        CHECK(base == light.Base()[static_cast<std::size_t>(level)]);
        const Rgba8 color = CornerColor(base);
        CHECK(int{color.r} == level);
        CHECK(int{color.g} == 255 - level);
        CHECK(int{color.b} == 7);
        CHECK(int{color.a} == 255);
    }
}

TEST_CASE("[0010-CA-14] the light that a slope keeps loses its fraction, and never a whole level") {
    // 0.9 is no number of a double, and 0.6 + 0.3 is a little less than it: a product that is a whole number
    // must not lose one more level for that. The expected levels are of whole numbers alone.
    const LightGrid light = LightOf(GridOf(LevelMap(kEveryLevel)), EveryLevel(), kWestSun);
    for (int level = 0; level < 256; ++level) {
        CAPTURE(level);
        const Rgba8 color = CornerColor(BaseOf(light, {.x = level % 16, .y = level / 16}));
        CHECK(int{color.r} == level * 9 / 10);
        CHECK(int{color.g} == (255 - level) * 9 / 10);
        CHECK(int{color.b} == 6);
    }
}

TEST_CASE("[0010-CA-14] the light is cut only after everything of a frame was added to it") {
    const HeightGrid heights = GridOf(LevelMap({.columns = 2, .rows = 2}));
    const LightGrid light =
        LightOf(heights, std::vector<Rgba8>(4, {.r = 200, .g = 100, .b = 29, .a = 255}), kWestSun);
    const Vec3 base = BaseOf(light, kFirst);
    CHECK(base == Vec3{180.0F, 90.0F, 26.1F});
    // A torch and a dark spell. Cut after each of them, the red would be 255 - 60.
    constexpr Vec3 kTorch{120.0F, 40.0F, 0.95F};
    constexpr Vec3 kDarkness{-60.0F, -140.0F, 0.0F};
    const Rgba8 color = CornerColor(base + kTorch + kDarkness);
    CHECK(int{color.r} == 240);
    CHECK(int{color.g} == 0);
    // The fraction of the base counts in the sum: 26.1 + 0.95. Without it, the blue would be 26.
    CHECK(int{color.b} == 27);
}

TEST_CASE(
    "[0010-CA-14] the color of a corner is its light cut to what a screen shows, without the fraction") {
    const auto levelOf = [](float light) {
        const Rgba8 color = CornerColor({light, 0.0F, 0.0F});
        CHECK(int{color.g} == 0);
        CHECK(int{color.a} == 255);
        return int{color.r};
    };
    CHECK(levelOf(0.0F) == 0);
    CHECK(levelOf(0.999F) == 0);
    CHECK(levelOf(1.0F) == 1);
    CHECK(levelOf(95.995F) == 95);
    CHECK(levelOf(254.99F) == 254);
    CHECK(levelOf(255.0F) == 255);
    CHECK(levelOf(256.0F) == 255);
    CHECK(levelOf(511.0F) == 255);
    CHECK(levelOf(-0.5F) == 0);
    CHECK(levelOf(-300.0F) == 0);
    CHECK(levelOf(kInfinity) == 255);
    CHECK(levelOf(-kInfinity) == 0);
    CHECK(levelOf(kNan) == 0);
    // Each color on its own.
    CHECK(CornerColor({12.5F, 300.0F, -1.0F}) == Rgba8{.r = 12, .g = 255, .b = 0, .a = 255});
}

TEST_CASE("[0010-CA-14] another rule for the slopes makes the light again from what the game gave") {
    const HeightGrid heights = GridOf(MapOf({.columns = 3, .rows = 2}, {0, 4, 9, 1, 0, 2}));
    const std::vector<Rgba8> colors{
        {.r = 250, .g = 10, .b = 99, .a = 255}, {.r = 1, .g = 2, .b = 3, .a = 255},
        {.r = 77, .g = 200, .b = 0, .a = 255},  {.r = 9, .g = 8, .b = 7, .a = 255},
        {.r = 255, .g = 0, .b = 31, .a = 255},  {.r = 5, .g = 6, .b = 80, .a = 255}};
    constexpr SlopeRule kNorthSun{.toSun = {0.1, 0.9, 0.2}, .added = 0.15};
    const std::vector<Vec3> plain = AllOf(LightOf(heights, colors, std::nullopt));
    const std::vector<Vec3> west = AllOf(LightOf(heights, colors, kWestSun));
    const std::vector<Vec3> north = AllOf(LightOf(heights, colors, kNorthSun));
    REQUIRE(plain != west);
    REQUIRE(west != north);

    LightGrid light = LightOf(heights, colors, std::nullopt);
    light.UseSlopes(heights, kWestSun);
    CHECK(AllOf(light) == west);
    // A rule never goes on top of the one before.
    light.UseSlopes(heights, kNorthSun);
    CHECK(AllOf(light) == north);
    light.UseSlopes(heights, kNorthSun);
    CHECK(AllOf(light) == north);
    light.UseSlopes(heights, std::nullopt);
    CHECK(AllOf(light) == plain);
}

TEST_CASE("[0010-CA-14] the light of another number of corners is refused, with the reason") {
    const HeightGrid heights = GridOf(LevelMap({.columns = 3, .rows = 2}));
    const auto refusal = [&](std::size_t count) -> std::string {
        const auto light = LightGrid::FromColors(heights, std::vector<Rgba8>(count), kWestSun);
        return light ? "no refusal" : light.error().message;
    };
    CHECK(refusal(6) == "no refusal");
    CHECK(refusal(5) == "a grid of 3 x 2 needs 6 lights, one for each corner, not 5");
    CHECK(refusal(7) == "a grid of 3 x 2 needs 6 lights, one for each corner, not 7");
    CHECK(refusal(0) == "a grid of 3 x 2 needs 6 lights, one for each corner, not 0");
}
