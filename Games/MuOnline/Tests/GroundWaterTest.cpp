// How the water of a map moves (Mu/Ground/GroundWater.hpp), against the examples of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md, section 7), and what the GPU shows of it: which cells move, and
// the texel of each pixel at a time. The drawing alone is tested in the engine, with other numbers
// (Engine/Render/Tests/GroundMovementTest.cpp), and the rule of the cells, in GroundCellsTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <limits>
#include <numbers>
#include <optional>
#include <string_view>
#include <vector>

#include "GroundOfTests.hpp"
#include "GroundOnGpu.hpp"
#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundVertices.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace {

using ground_of_tests::CameraOver;
using ground_of_tests::CornersOf;
using ground_of_tests::kMapSize;
using ground_of_tests::kPicture;
using ground_of_tests::LayersOfTests;
using ground_of_tests::LevelPointAt;
using ground_of_tests::MapOfTests;
using ground_of_tests::MapOnGpu;
using mu::ground::kNoUpperTexture;
using mu::ground::kZoomDistances;
using mu::ground::WaterMovementAt;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::GridCell;
using nexum::render::GroundMovement;
using nexum::render::GroundVertex;
using nexum::render::MovingTextures;
using nexum::time::Seconds;

// The times of the knowledge center are in milliseconds.
[[nodiscard]] GroundMovement AtMilliseconds(double milliseconds) {
    return WaterMovementAt(Seconds{milliseconds / 1'000.0});
}

// How far along V a corner of this column is, by the words of GroundMovement.
[[nodiscard]] double WaveAt(const GroundMovement& movement, int column) {
    const double turns = double{movement.wavePhase} + (double{movement.wavePhasePerColumn} * column);
    return movement.waveHeight * std::sin(2.0 * std::numbers::pi * turns);
}

// The wind of the knowledge center, of which the water takes 0.002.
[[nodiscard]] double WindAt(const GroundMovement& movement, int column) {
    return WaveAt(movement, column) / 0.002;
}

// The movement of section 7, as it is written: t in milliseconds, x the column of the corner.
[[nodiscard]] double DriftOfSpec(double t) {
    return std::fmod(t, 20'000.0) / 20'000.0;
}
[[nodiscard]] double WaveOfSpec(double t, double x) {
    return 0.002 * (10.0 * std::sin((std::fmod(t, 720'000.0) * 0.002) + (5.0 * x)));
}

// Half of the last place that the knowledge center writes, for its three decimals.
constexpr double kThreeDecimals = 0.0005;
constexpr double kFourDecimals = 0.00005;

[[nodiscard]] bool IsNear(double value, double expected, double tolerance) {
    return std::abs(value - expected) <= tolerance;
}

// The texture of the water in the tests: 256 x 256, as in Lorencia, where the color of a texel says which one
// it is.
[[nodiscard]] Image TexelsByColor() {
    Image image(256, 256);
    for (std::uint32_t y = 0; y < 256; ++y) {
        for (std::uint32_t x = 0; x < 256; ++x) {
            image.At(x, y) = Rgba8{
                .r = static_cast<std::uint8_t>(x), .g = static_cast<std::uint8_t>(y), .b = 77, .a = 255};
        }
    }
    return image;
}

// The textures 0 to 5: the water is the 5, and the 3 is another one. The ones that no cell has are missing.
[[nodiscard]] std::vector<Image> TexturesWithWater() {
    Image other(128, 128);
    for (std::uint32_t y = 0; y < 128; ++y) {
        for (std::uint32_t x = 0; x < 128; ++x) {
            other.At(x, y) = Rgba8{.r = static_cast<std::uint8_t>(250 - x),
                                   .g = static_cast<std::uint8_t>(y),
                                   .b = static_cast<std::uint8_t>((x * y) % 256),
                                   .a = 255};
        }
    }
    return {Image{}, Image{}, Image{}, other, Image{}, TexelsByColor()};
}

// A level map with these textures, under the whole light.
constexpr double kLevel = 165.0;
[[nodiscard]] MapOnGpu LevelMap(const LayersOfTests& layers) {
    return {MapOfTests(static_cast<float>(kLevel)), layers, std::vector<std::uint8_t>(kMapSize.CellCount()),
            TexturesWithWater(),
            std::vector<Rgba8>(kMapSize.CellCount(), Rgba8{.r = 255, .g = 255, .b = 255, .a = 255})};
}

// The middle of a pixel.
[[nodiscard]] Vec2 MiddleOfPixel(std::uint32_t x, std::uint32_t y) {
    return {static_cast<float>(x) + 0.5F, static_cast<float>(y) + 0.5F};
}

// A pixel of the picture that shows level ground of the map, and the place that it shows: the column of its
// cell, how far in the cell it is along x, and how far it is along y in the whole map, in cells.
struct WaterPixel {
    std::uint32_t x = 0;
    std::uint32_t y = 0;
    double column = 0.0;
    double across = 0.0;
    double alongMap = 0.0;
};

[[nodiscard]] std::vector<WaterPixel> WaterPixels(const AerialCamera& camera) {
    std::vector<WaterPixel> pixels;
    for (std::uint32_t y = 0; y < kPicture.height; ++y) {
        for (std::uint32_t x = 0; x < kPicture.width; ++x) {
            const std::optional<DVec3> point = LevelPointAt(camera, MiddleOfPixel(x, y), kLevel);
            // The last column and the last row are not drawn.
            if (!point || point->x >= 25'500.0 || point->y >= 25'500.0) {
                continue;
            }
            const double column = std::floor(point->x / 100.0);
            pixels.push_back({.x = x,
                              .y = y,
                              .column = column,
                              .across = (point->x / 100.0) - column,
                              .alongMap = point->y / 100.0});
        }
    }
    return pixels;
}

// How far, in texels, the place that the text gives to the pixel is out of the texel that it shows: below 0
// when it is in it. The wave is of the corners, so in both triangles of a cell it spreads along x between the
// two columns.
[[nodiscard]] double BeyondTexel(const WaterPixel& pixel, double t, Rgba8 texel) {
    const double wave = WaveOfSpec(t, pixel.column) +
                        ((WaveOfSpec(t, pixel.column + 1.0) - WaveOfSpec(t, pixel.column)) * pixel.across);
    const double u = ((pixel.column + pixel.across) * 0.25) + DriftOfSpec(t);
    const double v = (pixel.alongMap * 0.25) + wave;
    const auto beyond = [](double place, std::uint8_t shown) {
        return std::abs(std::remainder((place * 256.0) - (shown + 0.5), 256.0)) - 0.5;
    };
    return std::max(beyond(u, texel.r), beyond(v, texel.g));
}

} // namespace

TEST_CASE("[0010-CA-17] the water drifts and waves by the table of the knowledge center") {
    struct Row {
        double milliseconds;
        double drift;
        std::array<double, 3> winds;
    };
    constexpr std::array<Row, 3> kTable{{{0.0, 0.0, {0.0, -9.589, -5.440}},
                                         {1'000.0, 0.05, {9.093, 6.570, -5.366}},
                                         {5'000.0, 0.25, {-5.440, 6.503, 9.129}}}};
    for (const Row& row : kTable) {
        CAPTURE(row.milliseconds);
        const GroundMovement movement = AtMilliseconds(row.milliseconds);
        CHECK(IsNear(movement.drift, row.drift, 0.0000001));
        // "A ondulação": up to 0.02 to each side.
        CHECK(IsNear(movement.waveHeight, 0.02, 0.0000001));
        for (int column = 0; column < 3; ++column) {
            CAPTURE(column);
            CHECK(IsNear(WindAt(movement, column), row.winds.at(static_cast<std::size_t>(column)),
                         kThreeDecimals));
        }
    }
    // The example of the cell (163, 121): the winds of its two columns.
    CHECK(IsNear(WindAt(AtMilliseconds(5'000.0), 163), 9.454, kThreeDecimals));
    CHECK(IsNear(WindAt(AtMilliseconds(5'000.0), 164), 5.807, kThreeDecimals));
}

TEST_CASE("[0010-CA-17] the corners of the cell (163, 121) are where the knowledge center puts them at 5,000 "
          "ms") {
    LayersOfTests layers;
    layers.SetCell({.x = 163, .y = 121}, 5, kNoUpperTexture, {0, 0, 0, 0});
    const std::vector<Vec2> steps(6, mu::ground::TextureStepOf({.width = 256, .height = 256}));
    const std::vector<GroundVertex> vertices =
        mu::ground::VerticesOf(CornersOf(layers, steps, {.x = 163, .y = 121}));
    REQUIRE(vertices.size() == 4);
    const GroundMovement movement = AtMilliseconds(5'000.0);
    constexpr std::array<std::array<double, 2>, 4> kCorners{
        {{41.00, 30.2689}, {41.25, 30.2616}, {41.25, 30.5116}, {41.00, 30.5189}}};
    for (std::size_t number = 0; number < 4; ++number) {
        CAPTURE(number);
        const GroundVertex& vertex = vertices[number];
        CHECK(vertex.moving == MovingTextures::Base);
        CHECK(IsNear(vertex.baseUv.x + movement.drift, kCorners.at(number)[0], kFourDecimals));
        CHECK(IsNear(vertex.baseUv.y + WaveAt(movement, vertex.lightColumn), kCorners.at(number)[1],
                     kFourDecimals));
    }
}

TEST_CASE(
    "[0010-CA-17] the drift starts again every 20 s where it was, and the wind, at 720 s, where its wave "
    "jumps") {
    // One image after another: the end of one is the start of the next.
    CHECK(IsNear(AtMilliseconds(19'999.0).drift, 0.99995, 0.0000001));
    CHECK(AtMilliseconds(20'000.0).drift == 0.0F);
    CHECK(IsNear(AtMilliseconds(20'001.0).drift, 0.00005, 0.0000001));

    // By the letter of section 7, the angle goes from 1,439.998 to 0 radians, and 1,440 is 229.18 turns.
    // These winds were worked out from its text, apart from this code.
    struct Side {
        double milliseconds;
        double drift;
        std::array<double, 3> winds;
    };
    constexpr std::array<Side, 3> kSides{{{719'999.0, 0.99995, {9.122, -1.342, -9.883}},
                                          {720'000.0, 0.0, {0.0, -9.589, -5.440}},
                                          {720'001.0, 0.00005, {0.020, -9.584, -5.457}}}};
    for (const Side& side : kSides) {
        CAPTURE(side.milliseconds);
        const GroundMovement movement = AtMilliseconds(side.milliseconds);
        CHECK(IsNear(movement.drift, side.drift, 0.0000001));
        for (int column = 0; column < 3; ++column) {
            CAPTURE(column);
            CHECK(IsNear(WindAt(movement, column), side.winds.at(static_cast<std::size_t>(column)),
                         kThreeDecimals));
        }
    }
}

TEST_CASE(
    "[0010-CA-17] after months with the program open, the water moves as at the start, and as smoothly") {
    // 10,000 times the 720 s, which is 83 days. In a float, such a time only has steps of half a second.
    constexpr double kLong = 720.0 * 10'000.0;
    constexpr double kFrame = 1.0 / 144.0;
    // How far one is from the other, when 0 and 1 are the same place.
    const auto apart = [](double one, double other) { return std::abs(std::remainder(one - other, 1.0)); };
    double farthest = 0.0;
    double worstStep = 0.0;
    for (int frame = 0; frame < 3'000; ++frame) {
        const GroundMovement early = WaterMovementAt(Seconds{frame * kFrame});
        const GroundMovement late = WaterMovementAt(Seconds{kLong + (frame * kFrame)});
        const GroundMovement next = WaterMovementAt(Seconds{kLong + ((frame + 1) * kFrame)});
        farthest =
            std::max({farthest, apart(early.drift, late.drift), apart(early.wavePhase, late.wavePhase)});
        // In one frame the drift goes 1 / 144 / 20 of an image, and the wave, 2 / 144 radians.
        const double driftStep = std::remainder(double{next.drift} - late.drift, 1.0) / (kFrame / 20.0);
        const double waveStep = std::remainder(double{next.wavePhase} - late.wavePhase, 1.0) /
                                (kFrame * 2.0 / (2.0 * std::numbers::pi));
        worstStep = std::max({worstStep, std::abs(driftStep - 1.0), std::abs(waveStep - 1.0)});
    }
    CHECK(farthest < 0.000001);
    CHECK(worstStep < 0.001);
}

TEST_CASE("[0010-CA-17] a time that is negative, infinite or not a number is the start") {
    const GroundMovement start = WaterMovementAt(Seconds{0.0});
    CHECK_FALSE(WaterMovementAt(Seconds{3.0}) == start);
    for (const double time :
         {-0.001, -3.0, -1e300, std::numeric_limits<double>::infinity(),
          -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        CAPTURE(time);
        CHECK(WaterMovementAt(Seconds{time}) == start);
    }
    // The largest time that there is still gives small numbers.
    const GroundMovement last = WaterMovementAt(Seconds{std::numeric_limits<double>::max()});
    CHECK(last.drift >= 0.0F);
    CHECK(last.drift <= 1.0F);
    CHECK(last.wavePhase >= -0.5F);
    CHECK(last.wavePhase <= 0.5F);
}

TEST_CASE("[0010-CA-17] in the picture, the water moves only in the cells where the knowledge center says") {
    // Section 7, "Onde está o 5", each one in blocks of 6 x 6 cells with the same blend at every corner.
    struct Kind {
        std::string_view name;
        std::uint8_t lower;
        std::uint8_t upper;
        std::uint8_t blend;
        bool moves;
    };
    constexpr std::array<Kind, 7> kKinds{{{"at the base", 5, kNoUpperTexture, 0, true},
                                          {"at the base, under another texture", 5, 3, 60, true},
                                          // The base is not seen, or almost: what moves is the one on top.
                                          {"on top of water", 5, 5, 254, true},
                                          {"on top of another texture", 3, 5, 128, false},
                                          {"at the base, from the upper layer", 3, 5, 255, false},
                                          {"at the base, from the upper layer, over water", 5, 5, 255, false},
                                          {"nowhere", 3, kNoUpperTexture, 0, false}}};
    constexpr std::int32_t kBlock = 6;
    const auto kindAt = [](GridCell cell) {
        return static_cast<std::size_t>((cell.x / kBlock) + (3 * (cell.y / kBlock))) % 7;
    };
    LayersOfTests layers;
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const Kind& kind = kKinds.at(kindAt({.x = x, .y = y}));
            layers.SetTextures({.x = x, .y = y}, kind.lower, kind.upper);
            layers.SetBlend({.x = x, .y = y}, kind.blend);
        }
    }
    MapOnGpu map = LevelMap(layers);
    const AerialCamera camera = CameraOver(map.Heights(), {.x = 128, .y = 128}, kZoomDistances.back());
    const std::vector<std::size_t> seen = map.SeenBy(camera);
    const Image before = map.Draw(camera, seen, AtMilliseconds(1'000.0));
    const Image after = map.Draw(camera, seen, AtMilliseconds(5'000.0));

    std::array<std::size_t, kKinds.size()> looked{};
    std::array<std::size_t, kKinds.size()> changed{};
    std::array<std::size_t, kKinds.size()> different{};
    for (std::uint32_t y = 0; y < kPicture.height; ++y) {
        for (std::uint32_t x = 0; x < kPicture.width; ++x) {
            const std::optional<DVec3> point = LevelPointAt(camera, MiddleOfPixel(x, y), kLevel);
            if (!point) {
                continue;
            }
            const GridCell cell{.x = static_cast<std::int32_t>(std::floor(point->x / 100.0)),
                                .y = static_cast<std::int32_t>(std::floor(point->y / 100.0))};
            // Only the cells whose four corners are of the block, away from its sides.
            if (cell.x % kBlock < 1 || cell.x % kBlock > 3 || cell.y % kBlock < 1 || cell.y % kBlock > 3) {
                continue;
            }
            const std::size_t kind = kindAt(cell);
            const Rgba8 one = before.At(x, y);
            const Rgba8 other = after.At(x, y);
            ++looked.at(kind);
            if (one != other) {
                ++different.at(kind);
            }
            if (std::abs(one.r - other.r) > 2 || std::abs(one.g - other.g) > 2) {
                ++changed.at(kind);
            }
        }
    }
    for (std::size_t kind = 0; kind < kKinds.size(); ++kind) {
        CAPTURE(kKinds.at(kind).name);
        CHECK(looked.at(kind) > 500);
        if (kKinds.at(kind).moves) {
            CHECK(changed.at(kind) * 100 >= looked.at(kind) * 95);
        } else {
            CHECK(different.at(kind) == 0);
        }
    }
}

TEST_CASE(
    "[0010-CA-17] each pixel of the water shows the texel that the knowledge center gives at that time") {
    LayersOfTests layers;
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            layers.SetTextures({.x = x, .y = y}, 5, kNoUpperTexture);
        }
    }
    MapOnGpu map = LevelMap(layers);
    // Around the cell of the example and near the last corner of the map, at the times of the table, on both
    // sides of the turn of the wind and after 83 days.
    for (const GridCell place : {GridCell{.x = 163, .y = 121}, {.x = 247, .y = 246}}) {
        CAPTURE(place.x);
        const AerialCamera camera = CameraOver(map.Heights(), place, kZoomDistances.front());
        const std::vector<std::size_t> seen = map.SeenBy(camera);
        const std::vector<WaterPixel> pixels = WaterPixels(camera);
        CHECK(pixels.size() > 40'000);
        for (const double t : {0.0, 1'000.0, 5'000.0, 719'999.0, 720'000.0, 7'200'005'000.0}) {
            CAPTURE(t);
            const Image drawn = map.Draw(camera, seen, AtMilliseconds(t));
            std::size_t others = 0;
            double farthest = 0.0;
            for (const WaterPixel& pixel : pixels) {
                const Rgba8 texel = drawn.At(pixel.x, pixel.y);
                if (texel.b != 77) {
                    ++others;
                }
                farthest = std::max(farthest, BeyondTexel(pixel, t, texel));
            }
            MESSAGE("(", place.x, ", ", place.y, "), at ", t, " ms: at most ", farthest,
                    " of a texel beyond the one of the text, in ", pixels.size(), " pixels");
            CHECK(others == 0);
            // A GPU moves each corner of a cell to the nearest place that it knows, 1 / 256 of a pixel apart,
            // and is only nearly right in the sine and in what spreads over the triangle. So the place that
            // the text gives may be a little out of the texel that the pixel shows. The wave alone takes it
            // up to 5 texels away.
            CHECK(farthest < 0.2);
        }
    }
}
