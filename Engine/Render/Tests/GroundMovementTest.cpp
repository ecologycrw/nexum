// The textures of a ground that move (CA-17 of slice 10), in the pixels that the GPU gives: by hand where the
// movement is of whole texels, and against the picture on the CPU (GroundScene.hpp) everywhere else. The
// numbers are only of these tests: the ones of a game, and what makes them from its time, are tested with it.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "GroundViews.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::render::GroundMovement;
using nexum::render::MovingTextures;
using nexum::render_tests::AerialScene;
using nexum::render_tests::CheckGroundImage;
using nexum::render_tests::CheckSameImage;
using nexum::render_tests::DrawGround;
using nexum::render_tests::DrawOnEveryBackend;
using nexum::render_tests::EachTexelItsOwn;
using nexum::render_tests::ExpectedGround;
using nexum::render_tests::ExpectedPicture;
using nexum::render_tests::FlatGround;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::GroundScene;
using nexum::render_tests::GroundSetup;
using nexum::render_tests::kColumns;
using nexum::render_tests::kGroundTarget;
using nexum::render_tests::kPixels;
using nexum::render_tests::kRows;
using nexum::render_tests::MakeGroundList;
using nexum::render_tests::MakeGroundSetup;
using nexum::render_tests::NamedScene;
using nexum::render_tests::SeenFromAbove;
using nexum::render_tests::SeveralTextures;
using nexum::render_tests::StartGpu;
using nexum::render_tests::TestGround;

namespace {

// Every number away from 0, from a whole texel and from the ones of the other cases.
constexpr GroundMovement kSome{
    .drift = 0.43F, .waveHeight = 0.15F, .wavePhase = 0.37F, .wavePhasePerColumn = 0.21F};

// The four ways of moving, one after the other along each row, and another start in each row.
void MoveSomeCells(TestGround& ground) {
    constexpr std::array kWays{MovingTextures::None, MovingTextures::Base, MovingTextures::Top,
                               MovingTextures::Both};
    ground.moving.clear();
    for (std::uint32_t row = 0; row < ground.rows; ++row) {
        for (std::uint32_t column = 0; column < ground.columns; ++column) {
            ground.moving.push_back(kWays.at((column + (2 * row)) % kWays.size()));
        }
    }
}

// One texture of 2 x 2 cells everywhere, which moves everywhere, from above: a cell has 16 pixels of side,
// and a texel, 2.
GroundScene OneTexture(const GroundMovement& movement) {
    GroundScene scene = SeenFromAbove(FlatGround(kColumns, kRows, {EachTexelItsOwn(16, 16, 40)}));
    scene.ground.moving.assign(scene.ground.bases.size(), MovingTextures::Base);
    scene.movement = movement;
    return scene;
}

// Two textures of other sizes in every cell, half of each, from above, with cells that move in every way.
GroundScene TwoTextures(const GroundMovement& movement) {
    GroundScene scene = SeenFromAbove(FlatGround(kColumns, kRows, SeveralTextures()));
    scene.ground.bases.assign(scene.ground.bases.size(), 1);
    scene.ground.tops.assign(scene.ground.tops.size(), 2);
    scene.ground.topAlphas.assign(scene.ground.topAlphas.size(), 128);
    MoveSomeCells(scene.ground);
    scene.movement = movement;
    return scene;
}

// Everything at once, on uneven land, from the side, at the start of a map or at the far end of a large one.
GroundScene MovingLand(std::uint32_t firstColumn, std::uint32_t firstRow, const GroundMovement& movement) {
    GroundScene scene = AerialScene(firstColumn, firstRow);
    MoveSomeCells(scene.ground);
    scene.movement = movement;
    return scene;
}

// How many pixels of the cells that `counts` chooses differ in the two pictures from above.
template <typename Counts>
std::size_t DifferentPixels(const TestGround& ground, const Image& first, const Image& second,
                            Counts counts) {
    std::size_t different = 0;
    for (std::uint32_t y = 0; y < kGroundTarget.height; ++y) {
        for (std::uint32_t x = 0; x < kGroundTarget.width; ++x) {
            const MovingTextures moving = ground.MovingAt(x / 16, (kGroundTarget.height - 1 - y) / 16);
            if (counts(moving) && first.At(x, y) != second.At(x, y)) {
                ++different;
            }
        }
    }
    return different;
}

} // namespace

TEST_CASE("[0010-CA-17] a texture that moves shows, at each place, what is farther along U by the drift and "
          "along V by the wave") {
    struct Step {
        std::string_view name;
        GroundMovement movement;
        // How many texels farther, by hand: a quarter of an image of 16.
        std::uint32_t columns;
        std::uint32_t rows;
    };
    constexpr std::array<Step, 5> kSteps{
        {{"nothing", {}, 0, 0},
         {"a drift of a quarter of the image", {.drift = 0.25F}, 4, 0},
         // The sine of a quarter of a turn is 1, and the one of three quarters, -1: 16 - 4 texels.
         {"the top of the wave", {.waveHeight = 0.25F, .wavePhase = 0.25F}, 0, 4},
         {"the bottom of the wave", {.waveHeight = 0.25F, .wavePhase = 0.75F}, 0, 12},
         {"both", {.drift = 0.5F, .waveHeight = 0.125F, .wavePhase = 0.25F}, 8, 2}}};
    const Image texture = EachTexelItsOwn(16, 16, 40);
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    for (const Step& step : kSteps) {
        CAPTURE(step.name);
        Image expected(kGroundTarget.width, kGroundTarget.height);
        for (std::uint32_t up = 0; up < kGroundTarget.height; ++up) {
            for (std::uint32_t x = 0; x < kGroundTarget.width; ++x) {
                Rgba8 texel = texture.At(((x / 2) + step.columns) % 16, ((up / 2) + step.rows) % 16);
                texel.a = 255;
                expected.At(x, kGroundTarget.height - 1 - up) = texel;
            }
        }
        CheckSameImage(DrawGround(setup, MakeGroundList(setup, OneTexture(step.movement))), expected);
    }
}

TEST_CASE("[0010-CA-17] each corner is in the wave by its column, and what the corners have spreads over the "
          "triangles") {
    // Half a turn from a column to the next: one column is 3 of the 16 texels farther along V, and the next
    // one, 3 nearer.
    const GroundScene opposite =
        OneTexture({.waveHeight = 0.1875F, .wavePhase = 0.25F, .wavePhasePerColumn = 0.5F});
    const ExpectedPicture expected = ExpectedGround(opposite, kGroundTarget);
    // The control, by hand: 12 pixels up, the row is the 6 without the wave. At the left side of the first
    // cell it is 3 rows farther; half way, the same; and at the right side, 3 rows nearer.
    const Image texture = EachTexelItsOwn(16, 16, 40);
    const auto rowAt = [&](std::uint32_t x, std::uint32_t up) {
        for (std::uint32_t row = 0; row < 16; ++row) {
            Rgba8 texel = texture.At(x / 2, row);
            texel.a = 255;
            if (texel == expected.image.At(x, kGroundTarget.height - 1 - up)) {
                return row;
            }
        }
        return std::uint32_t{99};
    };
    CHECK(rowAt(0, 12) == 9);
    CHECK(rowAt(7, 12) == 6);
    CHECK(rowAt(15, 12) == 3);

    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    for (const GroundScene& scene : {opposite, OneTexture(kSome), TwoTextures(kSome)}) {
        const ExpectedPicture picture = ExpectedGround(scene, kGroundTarget);
        // The rest are at the border of two texels.
        CHECK(picture.SurePixels() * 100 >= kPixels * 75);
        CheckGroundImage(DrawGround(setup, MakeGroundList(setup, scene)), picture);
    }
}

TEST_CASE("[0010-CA-17] only the textures that move do: the cells that stand are the same, byte for byte") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const GroundScene moved = TwoTextures(kSome);
    const TestGround& ground = moved.ground;
    const Image still = DrawGround(setup, MakeGroundList(setup, TwoTextures({})));
    const Image drawn = DrawGround(setup, MakeGroundList(setup, moved));
    const auto differentIn = [&](MovingTextures way) {
        return DifferentPixels(ground, drawn, still, [way](MovingTextures moving) { return moving == way; });
    };
    // Each way has a quarter of the cells. Where a texture moves, almost every pixel is another.
    constexpr std::size_t kMostOfAWay = kPixels / 4 * 9 / 10;
    CHECK(differentIn(MovingTextures::None) == 0);
    CHECK(differentIn(MovingTextures::Base) > kMostOfAWay);
    CHECK(differentIn(MovingTextures::Top) > kMostOfAWay);
    CHECK(differentIn(MovingTextures::Both) > kMostOfAWay);

    // The base and the top that move are the ones of the cell, and not the other way around.
    CheckGroundImage(drawn, ExpectedGround(moved, kGroundTarget));
    // Where no corner shows the texture on top, it does not matter that it moves.
    GroundScene without = moved;
    without.ground.topAlphas.assign(without.ground.topAlphas.size(), 0);
    const Image withoutTop = DrawGround(setup, MakeGroundList(setup, without));
    without.movement = {};
    const Image withoutTopStill = DrawGround(setup, MakeGroundList(setup, without));
    CHECK(DifferentPixels(ground, withoutTop, withoutTopStill, [](MovingTextures moving) {
              return moving == MovingTextures::None || moving == MovingTextures::Top;
          }) == 0);
}

TEST_CASE("[0010-CA-17] with the four numbers at 0, a ground that may move is the one that stands, byte for "
          "byte") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    for (const GroundScene& scene : {TwoTextures({}), MovingLand(0, 0, {}), MovingLand(250, 249, {})}) {
        GroundScene standing = scene;
        standing.ground.moving.clear();
        const Image still = DrawGround(setup, MakeGroundList(setup, standing));
        CheckSameImage(DrawGround(setup, MakeGroundList(setup, scene)), still);
        // The place in the wave says nothing without a height, nor the numbers where nothing moves.
        GroundScene flat = scene;
        flat.movement = {.wavePhase = 0.37F, .wavePhasePerColumn = 0.21F};
        CheckSameImage(DrawGround(setup, MakeGroundList(setup, flat)), still);
        standing.movement = kSome;
        CheckSameImage(DrawGround(setup, MakeGroundList(setup, standing)), still);
    }
}

TEST_CASE("[0010-CA-17] whole turns of the wave and whole images of the drift change nothing") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    // Numbers that a float holds exactly, so that both are the same place. The sine of so many turns, taken
    // as it is, has lost the place.
    constexpr GroundMovement kNear{
        .drift = 0.375F, .waveHeight = 0.25F, .wavePhase = 0.125F, .wavePhasePerColumn = 0.375F};
    constexpr GroundMovement kFar{
        .drift = 3.375F, .waveHeight = 0.25F, .wavePhase = 100'000.125F, .wavePhasePerColumn = -1.625F};
    const GroundScene scene = TwoTextures(kNear);
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CheckGroundImage(DrawGround(setup, MakeGroundList(setup, scene)), expected);
    CheckGroundImage(DrawGround(setup, MakeGroundList(setup, TwoTextures(kFar))), expected);
}

TEST_CASE(
    "[0010-CA-17] every backend this system offers moves the textures as the description says, from the "
    "side and at the far end of a large map too") {
    // At the column 250 the wave is 52 turns farther than at the first one.
    const std::vector<NamedScene> scenes{
        {"drift", TwoTextures({.drift = 0.43F})},
        {"wave", TwoTextures({.waveHeight = 0.2F, .wavePhase = 0.37F, .wavePhasePerColumn = 0.21F})},
        {"both", TwoTextures(kSome)},
        {"aerial", MovingLand(0, 0, kSome)},
        {"aerial-far", MovingLand(250, 249, kSome)}};
    for (const NamedScene& named : scenes) {
        CAPTURE(named.name);
        CHECK(ExpectedGround(named.scene, kGroundTarget).SurePixels() * 100 >= kPixels * 75);
    }
    DrawOnEveryBackend(scenes, "ground-movement");
}
