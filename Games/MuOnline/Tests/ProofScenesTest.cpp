// The two proof scenes of slice 10 (CA-23): the ground by itself (Mu/MapTool/GroundCapture.hpp) and the map
// tool with the ground in front (Mu/MapTool/MapCapture.hpp). Each thing that the spec asks for in the images
// is looked for at its place, which a camera worked out apart gives (CameraOfThePlan.hpp), with the cells,
// the heights and the colors written here by hand. The comparison with the images of the owner is the visual
// proof, in tests/visual.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <span>
#include <utility>
#include <vector>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/GroundCapture.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "CameraOfThePlan.hpp"
#include "GpuOfTests.hpp"
#include "MapShell.hpp"
#include "WalkingWorld.hpp"

namespace {

using camera_of_the_plan::Camera;
using map_shell::Close;
using map_shell::HasColor;
using map_shell::PixelAt;
using map_shell::Require;
using mu::maptool::MapProofCenter;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using walking_world::MiddleAt;
using walking_world::Way;

// The height of the field of the two scenes.
constexpr double kField = 165.0;

// The colors of the textures: of each one, the one of most of it and the ones of its marks.
constexpr std::array<Rgba8, 3> kGrass{{{.r = 92, .g = 140, .b = 70, .a = 255},
                                       {.r = 70, .g = 114, .b = 54, .a = 255},
                                       {.r = 124, .g = 170, .b = 90, .a = 255}}};
constexpr std::array<Rgba8, 3> kSand{{{.r = 200, .g = 172, .b = 122, .a = 255},
                                      {.r = 168, .g = 138, .b = 94, .a = 255},
                                      {.r = 224, .g = 200, .b = 156, .a = 255}}};
constexpr std::array<Rgba8, 3> kWater{{{.r = 44, .g = 98, .b = 160, .a = 255},
                                       {.r = 32, .g = 78, .b = 136, .a = 255},
                                       {.r = 120, .g = 178, .b = 220, .a = 255}}};
constexpr std::array<Rgba8, 3> kRock{{{.r = 138, .g = 128, .b = 116, .a = 255},
                                      {.r = 104, .g = 94, .b = 84, .a = 255},
                                      {.r = 170, .g = 160, .b = 146, .a = 255}}};
constexpr Rgba8 kLetter{.r = 250, .g = 240, .b = 214, .a = 255};

// Whether a color is one of these, under a light from 0 to 1.
[[nodiscard]] bool IsOneOf(Rgba8 actual, std::span<const Rgba8> colors, double light = 1.0) {
    const auto lit = [light](std::uint8_t channel) { return static_cast<std::uint8_t>(channel * light); };
    return std::ranges::any_of(colors, [&](Rgba8 color) {
        return Close(actual, {.r = lit(color.r), .g = lit(color.g), .b = lit(color.b), .a = color.a});
    });
}

// A point of a map, in cells, at a height of the world.
[[nodiscard]] DVec3 Point(double x, double y, double height = kField) {
    return {x * 100.0, y * 100.0, height};
}

[[nodiscard]] Vec2 PlaceIn(const Camera& camera, const DVec3& point) {
    const auto place = camera_of_the_plan::PlaceOf(camera, point);
    REQUIRE(place.has_value());
    return *place;
}

// The proof scene of the ground: 22 x 22 cells, seen over the middle of the map.
[[nodiscard]] Camera OverTheGround() {
    return {.target = Point(11.0, 11.0), .area = {.x = 0, .y = 0, .width = 1280, .height = 768}};
}

struct GroundProof {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    std::shared_ptr<gpu_of_tests::Gpu> gpu = gpu_of_tests::OpenGpu();
    Image picture = Capture();

    [[nodiscard]] Image Capture() { return Require(mu::maptool::CaptureGroundProofScene(gpu->device, log)); }

    [[nodiscard]] Rgba8 At(double x, double y, double height = kField) const {
        return PixelAt(picture, PlaceIn(OverTheGround(), Point(x, y, height)));
    }
};

// A place of the letter, from its middle, (10.5, 13), in cells to the right and up as the camera sees them:
// to the right is +X +Y, and up is −X +Y.
[[nodiscard]] DVec3 OnLetter(double right, double up) {
    return Point(10.5 + ((right - up) / std::numbers::sqrt2), 13.0 + ((right + up) / std::numbers::sqrt2));
}

// The map tool: where the panel Ground shows the ground in the default arrangement, with the character, half
// way between two cells, in its middle.
constexpr nexum::render::ClipRect kArea{.x = 265, .y = 69, .width = 698, .height = 674};
constexpr Vec2 kHeroPlace{32.0F, 25.5F};
constexpr GridCell kHeroCell{.x = 31, .y = 25};

[[nodiscard]] Camera OverTheHero() {
    return {.target = Point(kHeroPlace.x, kHeroPlace.y), .area = kArea};
}

[[nodiscard]] Image CaptureTool(nexum::debug::Logger& log) {
    const auto gpu = gpu_of_tests::OpenGpu();
    return Require(mu::maptool::CaptureMapProofScene(gpu->device, MapProofCenter::GroundAndMap, log));
}

constexpr int kTick = 38;
constexpr float kAlpha = 0.5F;

// The ways of who walks, worked out from the rules of the search in the plan of slice 9, without the code of
// the client: the character goes along the water and then up the hill.
[[nodiscard]] Way WayOfTheHero() {
    return {.cells = {{.x = 36, .y = 25},
                      {.x = 35, .y = 25},
                      {.x = 34, .y = 25},
                      {.x = 33, .y = 25},
                      {.x = 32, .y = 25},
                      {.x = 31, .y = 25},
                      {.x = 30, .y = 25},
                      {.x = 29, .y = 25},
                      {.x = 28, .y = 25},
                      {.x = 27, .y = 25},
                      {.x = 26, .y = 26},
                      {.x = 25, .y = 27},
                      {.x = 24, .y = 28}},
            .directions = {7, 7, 7, 7, 7, 7, 7, 7, 7, 6, 6, 6}};
}

[[nodiscard]] Way WayOfTheMonster() {
    return {.cells = {{.x = 38, .y = 24},
                      {.x = 37, .y = 24},
                      {.x = 36, .y = 25},
                      {.x = 35, .y = 26},
                      {.x = 34, .y = 27}},
            .directions = {7, 6, 6, 6}};
}

// How many pixels of this color there are at most `reach` pixels from a place.
[[nodiscard]] int PixelsAround(const Image& picture, Vec2 place, Rgba8 color, int reach = 8) {
    int count = 0;
    for (int down = -reach; down <= reach; ++down) {
        for (int right = -reach; right <= reach; ++right) {
            const Vec2 away{static_cast<float>(right), static_cast<float>(down)};
            count += Close(PixelAt(picture, place + away), color) ? 1 : 0;
        }
    }
    return count;
}

} // namespace

TEST_CASE("[0010-CA-23] the letter of the proof scene of the ground is upright and not mirrored, and sharp") {
    const GroundProof proof;
    const Camera camera = OverTheGround();
    const auto isLetterAt = [&](double right, double up) {
        return Close(PixelAt(proof.picture, PlaceIn(camera, OnLetter(right, up))), kLetter);
    };
    // The stem at the left, the bar at the top and the shorter one in the middle.
    CHECK(isLetterAt(-0.95, -1.2));
    CHECK(isLetterAt(-0.95, 1.6));
    CHECK(isLetterAt(1.1, 1.6));
    CHECK(isLetterAt(0.3, 0.05));
    // Where a letter that is mirrored or upside down would be, and between the bars.
    CHECK_FALSE(isLetterAt(0.95, -1.2));
    CHECK_FALSE(isLetterAt(1.1, -1.6));
    CHECK_FALSE(isLetterAt(1.1, 0.05));
    CHECK_FALSE(isLetterAt(0.3, 0.8));

    // On the screen, its top is over its bottom, and its bars go to the right of its stem.
    const Vec2 top = PlaceIn(camera, OnLetter(-0.95, 1.6));
    CHECK(top.y < PlaceIn(camera, OnLetter(-0.95, -1.2)).y - 100.0F);
    CHECK(top.x < PlaceIn(camera, OnLetter(1.1, 1.6)).x - 100.0F);

    // From the stem to the left, the letter ends in a pixel of the grass, with no color between the two.
    Vec2 place = PlaceIn(camera, OnLetter(-0.95, 0.6));
    REQUIRE(Close(PixelAt(proof.picture, place), kLetter));
    while (Close(PixelAt(proof.picture, place), kLetter)) {
        place.x -= 1.0F;
    }
    CHECK(IsOneOf(PixelAt(proof.picture, place), kGrass));
}

TEST_CASE("[0010-CA-23] the proof scene of the ground has the river, the hill, the path, the shade, the hole "
          "and the edges of the map at their places") {
    GroundProof proof;
    REQUIRE(proof.picture.Width() == 1280);
    REQUIRE(proof.picture.Height() == 768);

    // The water is 100 under the field, and the hill goes up 150 over it, with rock at its top. At the height
    // of the field, something else is seen there.
    CHECK(IsOneOf(proof.At(8.0, 6.5, kField - 100.0), kWater));
    CHECK(IsOneOf(proof.At(12.0, 7.0, kField - 100.0), kWater));
    CHECK(IsOneOf(proof.At(5.0, 14.0, kField + 150.0), kRock));
    CHECK_FALSE(IsOneOf(proof.At(5.0, 14.0), kRock));

    // Half way down the bank, where it is steepest, the sand is whole and has the whole light: no slope is
    // darker with the light of MuMain.
    CHECK(IsOneOf(proof.At(10.0, 9.0, kField - 50.0), kSand));
    CHECK(IsOneOf(proof.At(13.0, 9.0, kField - 50.0), kSand));

    // The path goes into the grass: whole sand in its middle, and something between the two at its side.
    const Rgba8 middle = proof.At(17.0, 13.0);
    CHECK(int{middle.r} > 160);
    const Rgba8 side = proof.At(16.0, 13.0);
    CHECK(int{side.r} > int{kGrass[0].r} + 10);
    CHECK(int{side.r} < int{kSand[0].r} - 10);

    // The shade halves the light in its middle, and the field far from it has the whole light.
    CHECK(IsOneOf(proof.At(14.5, 16.0), kGrass, 128.0 / 255.0));
    CHECK(IsOneOf(proof.At(12.5, 19.5), kGrass));

    // The background, in the hole, before the first column and in the last row, which is never drawn; and the
    // ground beside each of them.
    const Rgba8 background = mu::ground::kBackground;
    CHECK(proof.At(10.0, 19.0) == background);
    CHECK(proof.At(-0.5, 12.0) == background);
    CHECK(proof.At(12.0, 21.5) == background);
    CHECK(IsOneOf(proof.At(8.5, 19.0), kGrass));
    CHECK(IsOneOf(proof.At(0.5, 12.5), kGrass));
    CHECK(IsOneOf(proof.At(12.0, 20.5), kGrass));

    // Another run, with workers and stores of its own.
    CHECK(proof.Capture() == proof.picture);
}

TEST_CASE("[0010-CA-23] in the proof scene of the map tool with the ground, the character and a monster are "
          "in the middle of a step, with the rest of the way of the character ahead") {
    const auto scene = Require(mu::maptool::MakeMapProofScene(MapProofCenter::GroundAndMap));
    const auto bytes =
        Require(scene.cache->Read("attributes/world1/terrain1.nxcells", std::size_t{1} << 20U));
    auto field = Require(nexum::assets::ParseCellField(bytes));
    walking_world::WalkingWorld walks;
    walks.Tick(scene.entry);
    walks.GiveTheMap(Require(
        nexum::gridrpg::AttributeGrid::FromValues(field.columns, field.rows, std::move(field.cells))));
    REQUIRE(walks.client.OrderWalk(scene.target) == mu::online::OrderOutcome::Taken);
    walks.Tick(scene.walks);
    walks.Ticks(scene.walkTicks - 1);
    CHECK(scene.walkTicks == kTick);

    mu::maptool::ObjectPlaces places(walks.client.View(), &walks.client);
    places.SetAlpha(kAlpha);
    const auto hero = places.PlaceOf(walks.client.View().HeroState().id);
    REQUIRE(hero.has_value());
    CHECK(walking_world::SamePoint(hero->middle, MiddleAt(WayOfTheHero(), kTick, kAlpha)));
    CHECK(walking_world::SamePoint(hero->middle, kHeroPlace));
    CHECK(hero->cell == kHeroCell);
    CHECK(scene.heroCell == kHeroCell);
    CHECK(hero->goal == GridCell{.x = 24, .y = 28});
    const auto* const walk = walks.client.WalkOfHero();
    REQUIRE(walk != nullptr);
    std::vector<GridCell> ahead;
    const auto asked = walk->Walk().CellsAhead();
    const auto toAsk = walk->CellsToAsk();
    ahead.insert(ahead.end(), asked.begin(), asked.end());
    ahead.insert(ahead.end(), toAsk.begin(), toAsk.end());
    const Way way = WayOfTheHero();
    CHECK(ahead == std::vector<GridCell>(way.cells.begin() + 6, way.cells.end()));

    const auto& objects = walks.client.View().Objects();
    const auto monster = std::ranges::find_if(objects, &mu::world::WorldObject::Walking);
    REQUIRE(monster != objects.end());
    const auto walker = places.PlaceOf(monster->id);
    REQUIRE(walker.has_value());
    CHECK(walking_world::SamePoint(walker->middle, MiddleAt(WayOfTheMonster(), kTick, kAlpha)));
    CHECK(scene.pointedCell == GridCell{.x = 34, .y = 23});
}

TEST_CASE(
    "[0010-CA-23] the proof scene of the map tool shows the way, the target, the marks and the cells on "
    "the ground in 3D, in the panel of the ground") {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    const Image picture = CaptureTool(log);
    REQUIRE(picture.Width() == 1280);
    REQUIRE(picture.Height() == 768);
    for (const auto& entry : sink.Entries()) {
        CAPTURE(entry.message);
        CHECK(entry.level == nexum::debug::LogLevel::Info);
    }
    const Camera camera = OverTheHero();
    const auto placeOf = [&camera](double x, double y, double height = kField) {
        return PlaceIn(camera, Point(x, y, height));
    };

    // The marks, each at the feet of who stands there: the character in the middle of the panel.
    const Vec2 hero = placeOf(kHeroPlace.x, kHeroPlace.y);
    CHECK(PixelsAround(picture, hero, mu::maptool::kHeroMarkColor) > 60);
    CHECK(PixelsAround(picture, placeOf(26.5, 24.5), mu::maptool::kOtherPlayerMarkColor) > 40);
    CHECK(PixelsAround(picture, placeOf(30.5, 31.5), mu::maptool::kNpcOrMonsterMarkColor) > 20);
    const Vec2 monster = MiddleAt(WayOfTheMonster(), kTick, kAlpha);
    CHECK(PixelsAround(picture, placeOf(monster.x, monster.y), mu::maptool::kNpcOrMonsterMarkColor) > 20);

    // The way, over the middle of each cell, and the cross on the target, up on the side of the hill: the
    // heights are 100 × the soft part of the distance to its top, (24, 29), which ends 4 cells from it.
    constexpr Rgba8 kYellow = mu::maptool::kHeroMarkColor;
    for (const double x : {30.5, 29.5, 28.5, 27.5}) {
        CAPTURE(x);
        CHECK(HasColor(picture, placeOf(x, 25.5), kYellow));
    }
    CHECK(HasColor(picture, placeOf(26.5, 26.5, 167.72), kYellow));
    CHECK(HasColor(picture, placeOf(25.5, 27.5, 206.20), kYellow));
    const Vec2 target = placeOf(24.5, 28.5, 249.375);
    for (const float right : {-5.0F, 5.0F}) {
        for (const float down : {-5.0F, 5.0F}) {
            CAPTURE(right);
            CAPTURE(down);
            CHECK(HasColor(picture, target + Vec2{right, down}, kYellow));
        }
    }
    CHECK_FALSE(HasColor(picture, target + Vec2{0.0F, -8.0F}, kYellow));

    // The cell of the character has the two frames of the chosen one, on its edges, beside its way.
    for (const Vec2 edge : {Vec2{31.0F, 25.2F}, Vec2{31.5F, 25.0F}, Vec2{31.5F, 26.0F}}) {
        CAPTURE(edge.x);
        CAPTURE(edge.y);
        CHECK(HasColor(picture, placeOf(edge.x, edge.y), mu::maptool::kChosenCellColor));
    }

    // The cell under the pointer goes with the bank, from 75 under the field to half of that: a line that is
    // almost white around it, and a light over the sand, which the cell beside it, as far from the water,
    // does not have.
    const std::array<Vec2, 4> edges{placeOf(34.5, 23.0, 90.0), placeOf(35.0, 23.5, 108.75),
                                    placeOf(34.5, 24.0, 127.5), placeOf(34.0, 23.5, 108.75)};
    for (const Vec2 edge : edges) {
        CAPTURE(edge.x);
        CAPTURE(edge.y);
        int lightest = 0;
        for (const float away : {-1.0F, 0.0F, 1.0F}) {
            lightest = std::max(lightest, int{PixelAt(picture, edge + Vec2{away, 0.0F}).b});
        }
        CHECK(lightest > 225);
    }
    const auto blueOf = [&](double left) {
        int sum = 0;
        for (const double x : {0.2, 0.35, 0.5, 0.65, 0.8}) {
            sum += PixelAt(picture, placeOf(left + x, 23.5, 108.75)).b;
        }
        return sum / 5;
    };
    CHECK(blueOf(34.0) > blueOf(35.0) + 20);

    // The ground fills the panel, with the background in the cells without ground.
    int grass = 0;
    for (std::int32_t y = kArea.y; y < kArea.y + kArea.height; ++y) {
        for (std::int32_t x = kArea.x; x < kArea.x + kArea.width; ++x) {
            const Rgba8 pixel = picture.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(y));
            grass += IsOneOf(pixel, kGrass) ? 1 : 0;
        }
    }
    CHECK(grass > 100'000);
    CHECK(PixelAt(picture, placeOf(34.0, 30.0)) == mu::ground::kBackground);

    // Another run.
    CHECK(CaptureTool(log) == picture);
}
