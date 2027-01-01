#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "GroundViews.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"

using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::LookAt;
using nexum::core::Orthographic;
using nexum::core::Rgba8;
using nexum::render::Blending;
using nexum::render::FrameStats;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::GroundCounts;
using nexum::render::GroundDraw;
using nexum::render::GroundStore;
using nexum::render::GroundVertex;
using nexum::render::kFrameStatsEnabled;
using nexum::render::OverlayList;
using nexum::render::PassStats;
using nexum::render::SceneList;
using nexum::render_tests::AerialScene;
using nexum::render_tests::CheckGroundImage;
using nexum::render_tests::CheckSameImage;
using nexum::render_tests::CornerLight;
using nexum::render_tests::DrawGround;
using nexum::render_tests::DrawOnEveryBackend;
using nexum::render_tests::ExpectedGround;
using nexum::render_tests::ExpectedPicture;
using nexum::render_tests::FlatGround;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::GroundScene;
using nexum::render_tests::GroundSetup;
using nexum::render_tests::GroundVertices;
using nexum::render_tests::kCellSide;
using nexum::render_tests::kColumns;
using nexum::render_tests::kEyeHeight;
using nexum::render_tests::kGroundBackground;
using nexum::render_tests::kGroundTarget;
using nexum::render_tests::kPixels;
using nexum::render_tests::kRows;
using nexum::render_tests::LargestStep;
using nexum::render_tests::LightColors;
using nexum::render_tests::MakeGroundList;
using nexum::render_tests::MakeGroundSetup;
using nexum::render_tests::MiddleOf;
using nexum::render_tests::NamedScene;
using nexum::render_tests::SeenFromAbove;
using nexum::render_tests::SeveralTextures;
using nexum::render_tests::StartGpu;
using nexum::render_tests::Taken;
using nexum::render_tests::TestGround;
using nexum::render_tests::TestSquare;

namespace {

// --- The cameras -----------------------------------------------------------------------------------------

// The same from under the ground, looking up.
DMat4 FromBelow(const TestGround& ground) {
    const double halfWidth = kColumns * kCellSide / 2.0;
    const double halfHeight = kRows * kCellSide / 2.0;
    return Orthographic(-halfWidth, halfWidth, -halfHeight, halfHeight, 1.0, 2.0 * kEyeHeight) *
           LookAt(MiddleOf(ground, -kEyeHeight), MiddleOf(ground, 0.0), DVec3{0.0, 1.0, 0.0});
}

// --- The textures ----------------------------------------------------------------------------------------

constexpr Rgba8 kSand{.r = 200, .g = 160, .b = 90, .a = 255};
constexpr Rgba8 kMoss{.r = 30, .g = 90, .b = 60, .a = 255};

// --- The scenes ------------------------------------------------------------------------------------------

// Sand with moss on top. The moss is whole at three corners away from each other, and each of them is another
// corner of each of the four cells around it: with the diagonal the other way, two of the four show it.
GroundScene MixedScene() {
    TestGround ground = FlatGround(kColumns, kRows, {Image(1, 1, kSand), Image(1, 1, kMoss)});
    ground.tops.assign(ground.tops.size(), 1);
    ground.topAlphas[ground.CornerPlace(1, 1)] = 255;
    ground.topAlphas[ground.CornerPlace(4, 2)] = 128;
    ground.topAlphas[ground.CornerPlace(6, 4)] = 255;
    // A whole cell of moss, and one with its four corners different.
    for (const auto& [column, row] : {std::pair{1U, 4U}, {2U, 4U}, {2U, 5U}, {1U, 5U}}) {
        ground.topAlphas[ground.CornerPlace(column, row)] = 255;
    }
    ground.topAlphas[ground.CornerPlace(4, 5)] = 40;
    ground.topAlphas[ground.CornerPlace(5, 5)] = 200;
    return SeenFromAbove(std::move(ground));
}

// Sand under a light of 0.4. At three corners away from each other the light is another one: far above the
// whole light, far below none, and of another value in each channel. The part above 1 and the one below 0 are
// lost at the corner, and do not spread.
GroundScene LitScene() {
    TestGround ground =
        FlatGround(kColumns, kRows, {Image(1, 1, Rgba8{.r = 250, .g = 240, .b = 230, .a = 9})});
    ground.lights.assign(ground.lights.size(), CornerLight{0.4, 0.4, 0.4});
    ground.lights[ground.CornerPlace(1, 1)] = CornerLight{2.5, 2.5, 2.5};
    ground.lights[ground.CornerPlace(4, 3)] = CornerLight{-1.5, -1.5, -1.5};
    ground.lights[ground.CornerPlace(6, 4)] = CornerLight{1.3, 0.1, -0.2};
    ground.lights[ground.CornerPlace(1, 4)] = CornerLight{0.999, 0.501, 0.0};
    return SeenFromAbove(std::move(ground));
}

// Every pair of the four textures, at the base and on top, by half.
GroundScene TexturedScene() {
    TestGround ground = FlatGround(kColumns, kRows, SeveralTextures());
    for (std::uint32_t row = 0; row < kRows; ++row) {
        for (std::uint32_t column = 0; column < kColumns; ++column) {
            ground.bases[ground.CellPlace(column, row)] = static_cast<std::uint8_t>(column % 4);
            ground.tops[ground.CellPlace(column, row)] = static_cast<std::uint8_t>(row % 4);
        }
    }
    ground.topAlphas.assign(ground.topAlphas.size(), 128);
    return SeenFromAbove(std::move(ground));
}

// Squares under the ground, over it, half inside it, and three that blend with it, one of them under it. From
// above, on a ground that goes up to the right.
GroundScene SceneWithSquares() {
    GroundScene scene = TexturedScene();
    for (std::uint32_t row = 0; row <= kRows; ++row) {
        for (std::uint32_t column = 0; column <= kColumns; ++column) {
            scene.ground.heights[scene.ground.CornerPlace(column, row)] = column * 10.0;
        }
    }
    // The ground is x / 8 high, so the third square is over it up to x = 360, and under it from there on.
    const auto square = [](double left, double bottom, double z, Rgba8 color, Blending blending) {
        return TestSquare{.left = left,
                          .bottom = bottom,
                          .right = left + 120.0,
                          .top = bottom + 120.0,
                          .z = z,
                          .color = color,
                          .blending = blending};
    };
    scene.squares = {square(20.0, 20.0, -30.0, Rgba8{.r = 255, .g = 0, .b = 0, .a = 255}, Blending::None),
                     square(180.0, 20.0, 120.0, Rgba8{.r = 0, .g = 255, .b = 0, .a = 255}, Blending::None),
                     square(300.0, 180.0, 45.0, Rgba8{.r = 0, .g = 0, .b = 255, .a = 255}, Blending::None),
                     square(20.0, 300.0, 90.0, Rgba8{.r = 250, .g = 250, .b = 0, .a = 100}, Blending::Alpha),
                     square(460.0, 300.0, 90.0, Rgba8{.r = 90, .g = 20, .b = 40, .a = 255}, Blending::Add),
                     square(460.0, 20.0, -30.0, Rgba8{.r = 90, .g = 90, .b = 90, .a = 255}, Blending::Add)};
    return scene;
}

// Draws the scene on a device of the test and compares it with the picture of the CPU.
void DrawAndCheck(const GroundScene& scene, const ExpectedPicture& expected) {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    CheckGroundImage(DrawGround(setup, MakeGroundList(setup, scene)), expected);
}

} // namespace

TEST_CASE("[0010-CA-16] from above, the ground shows each texture by the part that the four corners give, in "
          "two triangles from the first corner to the third") {
    const GroundScene scene = MixedScene();
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CHECK(expected.SurePixels() == kPixels);
    // The control, by hand: in the cell (0, 0), the moss is whole at its third corner, so it reaches the
    // middle by half. In the cell (1, 1) it is whole at the first one, the same; in the cells (1, 0) and (0,
    // 1), at the two corners that the diagonal does not touch, and it does not reach the middle. The center
    // of the pixel is half a pixel away from the middle, which is up to 11 levels; the other diagonal, 85.
    constexpr int kHalfPixel = 12;
    constexpr Rgba8 kHalfMoss{.r = 115, .g = 125, .b = 75, .a = 255};
    const auto middleOf = [&expected](std::uint32_t column, std::uint32_t row) {
        return expected.image.At((column * 16) + 8, kGroundTarget.height - (row * 16) - 8);
    };
    CHECK(LargestStep(middleOf(0, 0), kHalfMoss) <= kHalfPixel);
    CHECK(LargestStep(middleOf(1, 1), kHalfMoss) <= kHalfPixel);
    CHECK(LargestStep(middleOf(1, 0), kSand) <= kHalfPixel);
    CHECK(LargestStep(middleOf(0, 1), kSand) <= kHalfPixel);
    CHECK(middleOf(1, 4) == kMoss);
    DrawAndCheck(scene, expected);
}

TEST_CASE("[0010-CA-16] the light of each corner is cut before it spreads over the triangles") {
    const GroundScene scene = LitScene();
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CHECK(expected.SurePixels() == kPixels);
    // The control, by hand: half way from the corner (1, 1), of 2.5, to the one of 0.4 at its left, the light
    // is 0.7. Spread without the cut, it would be 1.45, the whole color.
    CHECK(LargestStep(expected.image.At(8, kGroundTarget.height - 16),
                      Rgba8{.r = 175, .g = 168, .b = 161, .a = 255}) <= 9);
    DrawAndCheck(scene, expected);
}

TEST_CASE("[0010-CA-16] the textures of any size are drawn without smoothing, repeat over the map, and one "
          "that is missing is white") {
    const GroundScene scene = TexturedScene();
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CHECK(expected.SurePixels() == kPixels);
    DrawAndCheck(scene, expected);
}

TEST_CASE("[0010-CA-16] where no corner shows the texture on top, the ground is the texture at the base") {
    GroundScene scene = TexturedScene();
    scene.ground.topAlphas.assign(scene.ground.topAlphas.size(), 0);
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const Image drawn = DrawGround(setup, MakeGroundList(setup, scene));
    CheckGroundImage(drawn, ExpectedGround(scene, kGroundTarget));

    // The numbers on top change nothing.
    scene.ground.tops = scene.ground.bases;
    CheckSameImage(DrawGround(setup, MakeGroundList(setup, scene)), drawn);
}

TEST_CASE("[0010-CA-16] from the side, on uneven land, the ground is the one of the description, also at the "
          "far end of a large map") {
    for (const auto& [column, row] : {std::pair{0U, 0U}, {250U, 249U}}) {
        CAPTURE(column);
        const GroundScene scene = AerialScene(column, row);
        // The rest are at the border of two texels, or at the edge of the ground.
        const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
        CHECK(expected.SurePixels() * 100 >= kPixels * 80);
        DrawAndCheck(scene, expected);
    }
}

TEST_CASE("[0010-CA-16] the ground is drawn before the meshes and shares their depth") {
    const GroundScene scene = SceneWithSquares();
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CHECK(expected.SurePixels() == kPixels);
    // The control, by hand: the ground hides the first square, the second one hides the ground, and the third
    // one is seen only at its left. A pixel is 5 units.
    const auto at = [&expected](double x, double y) {
        return expected.image.At(static_cast<std::uint32_t>(x / 5.0),
                                 kGroundTarget.height - 1 - static_cast<std::uint32_t>(y / 5.0));
    };
    CHECK(at(80.0, 80.0) != Rgba8{.r = 255, .g = 0, .b = 0, .a = 255});
    CHECK(at(240.0, 80.0) == Rgba8{.r = 0, .g = 255, .b = 0, .a = 255});
    CHECK(at(330.0, 240.0) == Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
    CHECK(at(400.0, 240.0) != Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
    DrawAndCheck(scene, expected);
}

TEST_CASE("[0010-CA-16] the back of the ground is not drawn") {
    GroundScene scene = MixedScene();
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const Image background(kGroundTarget.width, kGroundTarget.height, kGroundBackground);
    CHECK_FALSE(DrawGround(setup, MakeGroundList(setup, scene)) == background);

    scene.viewProjection = FromBelow(scene.ground);
    CheckSameImage(DrawGround(setup, MakeGroundList(setup, scene)), background);
}

TEST_CASE("[0010-CA-16] every backend this system offers draws the ground as the description says") {
    const std::vector<NamedScene> scenes{{"mixed", MixedScene()},
                                         {"lit", LitScene()},
                                         {"textured", TexturedScene()},
                                         {"aerial", AerialScene(0, 0)},
                                         {"aerial-far", AerialScene(250, 249)},
                                         {"squares", SceneWithSquares()}};
    DrawOnEveryBackend(scenes, "ground");
}

// --- The light that changes ------------------------------------------------------------------------------

TEST_CASE("[0010-CA-16] another light changes the light of the next frame and nothing else") {
    GroundScene scene = TexturedScene();
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const SceneList list = MakeGroundList(setup, scene);
    const Image before = DrawGround(setup, list);
    CheckGroundImage(before, ExpectedGround(scene, kGroundTarget));

    // The same list, with the light of another scene: several times in a row, without waiting for the GPU.
    const auto light = list.Ground().light;
    const std::vector<Rgba8> first = LightColors(scene.ground);
    scene.ground.lights = LitScene().ground.lights;
    const std::vector<Rgba8> other = LightColors(scene.ground);
    for (int time = 0; time < 5; ++time) {
        REQUIRE(setup.grounds.ChangeLight(light, first).has_value());
        REQUIRE(setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds).has_value());
        REQUIRE(setup.grounds.ChangeLight(light, other).has_value());
        REQUIRE(setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds).has_value());
    }
    const ExpectedPicture changed = ExpectedGround(scene, kGroundTarget);
    CheckGroundImage(DrawGround(setup, list), changed);

    // A light of another size is refused, and the ground keeps the one it had.
    const auto refused = setup.grounds.ChangeLight(light, std::span(first).first(first.size() - 1));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "a light of 11x7 corners needs 77 colors, not 76");
    CheckGroundImage(DrawGround(setup, list), changed);

    REQUIRE(setup.grounds.ChangeLight(light, first).has_value());
    CheckSameImage(DrawGround(setup, list), before);
}

// --- What is refused -------------------------------------------------------------------------------------

namespace {

// Draws nothing over a target of another color, with this reason.
void CheckRefused(GroundSetup& setup, const SceneList& list, const GroundStore& grounds,
                  std::string_view reason) {
    constexpr Rgba8 kBefore{.r = 1, .g = 2, .b = 3, .a = 255};
    REQUIRE(setup.target.Clear(kBefore).has_value());
    const auto refused = setup.target.DrawScene(list, setup.meshes, setup.textures, grounds);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == reason);
    CheckSameImage(Taken(setup.target.ReadImage()),
                   Image(kGroundTarget.width, kGroundTarget.height, kBefore));
}

} // namespace

TEST_CASE("[0010-CA-16] a ground whose parts, textures or light are not in the store is refused and draws "
          "nothing") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const GroundScene scene = MixedScene();
    const SceneList list = MakeGroundList(setup, scene);
    DrawGround(setup, list);

    // The textures and the light of another ground, to be released.
    const SceneList other = MakeGroundList(setup, scene);
    REQUIRE(setup.grounds.Release(other.Ground().textures));
    REQUIRE(setup.grounds.Release(other.Ground().light));
    REQUIRE(setup.grounds.Release(other.GroundParts()[1]));

    SceneList changed = list;
    changed.SetGround(GroundDraw{.textures = other.Ground().textures, .light = list.Ground().light});
    CheckRefused(setup, changed, setup.grounds,
                 "the scene draws a ground whose textures are not in the store");
    changed.SetGround(GroundDraw{.textures = list.Ground().textures, .light = other.Ground().light});
    CheckRefused(setup, changed, setup.grounds, "the scene draws a ground whose light is not in the store");
    changed.SetGround(list.Ground());
    REQUIRE(changed.AddGroundPart(other.GroundParts()[1]).has_value());
    CheckRefused(setup, changed, setup.grounds,
                 "the scene draws a part of the ground that is not in the store");

    // Parts, but no textures nor light were given.
    SceneList forgotten(kGroundBackground);
    REQUIRE(forgotten.AddGroundPart(list.GroundParts()[0]).has_value());
    CheckRefused(setup, forgotten, setup.grounds,
                 "the scene draws a ground whose textures are not in the store");

    // Without parts, the scene has no ground, and nothing of it is looked for.
    SceneList empty(kGroundBackground);
    empty.SetGround(other.Ground());
    CheckSameImage(DrawGround(setup, empty),
                   Image(kGroundTarget.width, kGroundTarget.height, kGroundBackground));
}

TEST_CASE("[0010-CA-16] a part that reaches beyond the textures or the corners of the light is refused and "
          "draws nothing") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const SceneList list = MakeGroundList(setup, MixedScene());
    std::vector<GroundVertex> cell = GroundVertices(FlatGround(1, 1, {Image(1, 1, kSand)}));
    REQUIRE(cell.size() == 4);

    // The scene has two textures, and 11 x 7 corners of light. The last of each is still in.
    const auto withThePart = [&setup, &list](std::span<const GroundVertex> vertices) {
        SceneList changed = list;
        REQUIRE(changed.AddGroundPart(Taken(setup.grounds.UploadMesh(vertices))).has_value());
        return changed;
    };
    cell[3].topTexture = 1;
    cell[2].baseTexture = 1;
    cell[1].lightColumn = 10;
    cell[2].lightRow = 6;
    DrawGround(setup, withThePart(cell));

    std::vector<GroundVertex> beyond = cell;
    beyond[3].topTexture = 2;
    CheckRefused(setup, withThePart(beyond), setup.grounds,
                 "the scene draws a part of the ground with the texture 2, but the stack has 2 textures");
    beyond = cell;
    beyond[1].baseTexture = 255;
    CheckRefused(setup, withThePart(beyond), setup.grounds,
                 "the scene draws a part of the ground with the texture 255, but the stack has 2 textures");
    beyond = cell;
    beyond[0].lightColumn = 11;
    CheckRefused(
        setup, withThePart(beyond), setup.grounds,
        "the scene draws a part of the ground that reaches the column 11 and the row 6 of the light, "
        "but the light has 11x7 corners");
    beyond = cell;
    beyond[3].lightRow = 7;
    CheckRefused(
        setup, withThePart(beyond), setup.grounds,
        "the scene draws a part of the ground that reaches the column 10 and the row 7 of the light, "
        "but the light has 11x7 corners");
    beyond = cell;
    beyond[3].lightRow = 65535;
    CheckRefused(setup, withThePart(beyond), setup.grounds,
                 "the scene draws a part of the ground that reaches the column 10 and the row 65535 of the "
                 "light, but the light has 11x7 corners");
}

TEST_CASE("[0010-CA-16] a ground without its store, or with that of another device, is refused and draws "
          "nothing") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const SceneList list = MakeGroundList(setup, MixedScene());
    const Image drawn = DrawGround(setup, list);

    const std::string_view withoutStore = "the scene draws a ground, but it came without a store of grounds";
    const auto plain = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(plain.has_value());
    CHECK(plain.error().message == withoutStore);
    const OverlayList overlay;
    const auto withOverlay = setup.target.DrawScene(list, setup.meshes, setup.textures, overlay);
    REQUIRE_FALSE(withOverlay.has_value());
    CHECK(withOverlay.error().message == withoutStore);
    // The target still has the frame before them.
    CheckSameImage(Taken(setup.target.ReadImage()), drawn);

    auto otherDevice = Taken(GpuDevice::Create(gpu.video, GpuDeviceOptions{}));
    const GroundStore otherGrounds =
        Taken(GroundStore::Create(otherDevice, GroundCounts{.meshes = 1, .textures = 1, .lights = 1}));
    CheckRefused(setup, list, otherGrounds, "the ground of the scene belongs to another GPU device");
}

// --- The counts of the frame -----------------------------------------------------------------------------

namespace {

// The numbers in the development build, and 0 in the player build.
PassStats Counted(const PassStats& stats) {
    return kFrameStatsEnabled ? stats : PassStats{};
}

} // namespace

TEST_CASE("[0010-CA-16] the frame counts its ground apart from its meshes") {
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    // 48 cells of two triangles, in two parts, with one stack of textures and one pipeline. The six squares
    // have a pipeline for each of the three ways they blend.
    constexpr PassStats kGround{.samplers = 1, .draws = 2, .triangles = 96, .pipelineChanges = 1};
    constexpr PassStats kSquares{.samplers = 6, .draws = 6, .triangles = 12, .pipelineChanges = 3};
    const GroundScene scene = SceneWithSquares();
    const SceneList list = MakeGroundList(setup, scene);
    DrawGround(setup, list);
    CHECK(setup.target.LastFrameStats() ==
          FrameStats{.ground = Counted(kGround), .scene = Counted(kSquares), .overlay = {}});
    CHECK(setup.target.LastFrameStats().Total() ==
          Counted(PassStats{.samplers = 7, .draws = 8, .triangles = 108, .pipelineChanges = 4}));

    // The same frame with an empty list over it draws and counts the same.
    const Image drawn = Taken(setup.target.ReadImage());
    const OverlayList nothing;
    REQUIRE(setup.target.DrawScene(list, setup.meshes, setup.textures, setup.grounds, nothing).has_value());
    CHECK(setup.target.LastFrameStats() ==
          FrameStats{.ground = Counted(kGround), .scene = Counted(kSquares), .overlay = {}});
    CheckSameImage(Taken(setup.target.ReadImage()), drawn);

    // A list used again draws no ground until it gets one.
    SceneList again = list;
    again.Reset(kGroundBackground);
    DrawGround(setup, again);
    CHECK(setup.target.LastFrameStats() == FrameStats{});
}
