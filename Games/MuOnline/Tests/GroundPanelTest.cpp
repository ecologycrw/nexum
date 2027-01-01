// The ground in 3D of the map tool (CA-20, and the last part of CA-19, of slice 10), in the tools whole
// (GroundTool.hpp): the two tabs of the center, the picture of the ground between the panels, the wheel and
// the drag, the camera that follows the character, the light of the slopes, the reason of a map that has no
// ground, small windows and the tool closed at each moment of a loading. The camera itself is in
// GroundViewTest.cpp, the mouse over the ground, in GroundMouseTest.cpp, the loading, in
// GroundLoadingTest.cpp, and the program with its window, in MapSessionTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "GroundTool.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundWater.hpp"
#include "Mu/MapTool/GroundPanel.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"

namespace {

using namespace ground_tool;
using ground_test_cache::AttributeFile;
using ground_test_cache::GroundPath;
using ground_test_cache::HeightPath;
using ground_test_cache::Without;
using map_shell::Close;
using map_shell::PixelAt;
using nexum::render::GroundCounts;
using viewer_shell::Shows;

constexpr GroundCounts kNothing{};

[[nodiscard]] bool IsIn(ClipRect area, std::uint32_t x, std::uint32_t y) {
    const auto column = static_cast<std::int32_t>(x);
    const auto row = static_cast<std::int32_t>(y);
    return column >= area.x && column < area.x + area.width && row >= area.y && row < area.y + area.height;
}

using Pixels = std::function<bool(std::uint32_t, std::uint32_t)>;

// How many pixels of two pictures are not the same, up to `levels` in each channel, among these.
[[nodiscard]] std::size_t Different(const Image& one, const Image& other, int levels, const Pixels& counts) {
    std::size_t different = 0;
    for (std::uint32_t y = 0; y < one.Height(); ++y) {
        for (std::uint32_t x = 0; x < one.Width(); ++x) {
            const Rgba8 a = one.At(x, y);
            const Rgba8 b = other.At(x, y);
            const bool same = std::abs(int{a.r} - int{b.r}) <= levels &&
                              std::abs(int{a.g} - int{b.g}) <= levels &&
                              std::abs(int{a.b} - int{b.b}) <= levels;
            different += !same && counts(x, y) ? 1U : 0U;
        }
    }
    return different;
}

// The camera of the game over a point of the map, in cells, as the plan gives it: the eye is at the distance
// along +X -Y, and at that less 150 above the ground there.
void CheckCameraIsOver(const Tool& tool, Vec2 point, double distance = 1'300.0) {
    const DVec3 eye = tool.Eye();
    const double aside = distance / std::sqrt(2.0);
    CHECK(std::abs(eye.x - ((point.x * 100.0) + aside)) < 0.05);
    CHECK(std::abs(eye.y - ((point.y * 100.0) - aside)) < 0.05);
    CHECK(std::abs(eye.z - (tool.HeightAt(point) + distance - 150.0)) < 0.05);
}

} // namespace

TEST_CASE(
    "[0010-CA-20] the tool opens on the ground in 3D, with the map seen from above in the tab beside it, "
    "and going from one to the other reads nothing again") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    REQUIRE(tool.State() == AskedGroundState::Ready);
    CHECK(tool.tools->Shell().IsPanelSeen("Ground"));
    CHECK_FALSE(tool.tools->Shell().IsPanelSeen("Map"));
    CHECK(tool.tools->ShowsGround());
    CHECK(Shows(tool.ShownText(), "Arraste para andar pelo mapa. A roda aproxima e afasta."));
    CHECK(Shows(tool.ShownText(), "Sombra nas encostas (2021)"));
    // The panel Layers still fits whole: a bar to scroll it would cover the last digit of its counts. The bar
    // has a color of its own, at the right end of the panel, where there is only the color of the window.
    const Image panels = tool.Picture();
    for (std::uint32_t y = 440; y < 760; y += 20) {
        CAPTURE(y);
        CHECK(panels.At(250, y) == panels.At(250, 436));
    }
    CheckCameraIsOver(tool, Vec2{20.0F, 24.0F});

    const int reads = tool.cache.gate.reads;
    const Vec2 tab = TabOfTheMap(tool);
    const Image ground = tool.Picture();
    tool.Click(tab);
    tool.Frames(2);
    CHECK(tool.tools->Shell().IsPanelSeen("Map"));
    CHECK_FALSE(tool.tools->Shell().IsPanelSeen("Ground"));
    CHECK_FALSE(tool.tools->ShowsGround());
    REQUIRE(tool.tools->ShownMap() != nullptr);
    CHECK(tool.tools->ShownMap()->numbers == MapOf(1));

    // The map from above is the one of the tool without a ground, pixel by pixel, under the tabs.
    Tool before(OneMap(), nullptr, {}, Center::OnlyMap);
    before.FramesUntil([&before] { return before.tools->ShownMap() != nullptr; });
    CHECK(before.tools->Ground() == nullptr);
    CHECK_FALSE(Shows(before.ShownText(), "Sombra nas encostas"));
    before.Point(tab);
    before.Frames(2);
    const Pixels isOfTheMap = [](std::uint32_t x, std::uint32_t y) { return x > 262 && x < 968 && y > 45; };
    const Image map = tool.Picture();
    CHECK(Different(map, before.Picture(), 1, isOfTheMap) == 0);
    CHECK(Different(map, ground, 1, isOfTheMap) > 100'000);

    tool.tools->Shell().BringToFront("Ground");
    tool.Point(tool.MiddleOfArea());
    tool.Frames(2);
    CHECK(tool.tools->ShowsGround());
    CHECK(tool.cache.gate.reads == reads);
}

TEST_CASE("[0010-CA-20] the ground fills the place that the panels leave, as the camera of the game sees it, "
          "and nothing of it is around that place") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    REQUIRE(tool.tools->ShowsGround());
    const ClipRect area = tool.Area();
    REQUIRE(area.width > 600);
    REQUIRE(area.height > 600);
    const Image picture = tool.Picture(Seconds{3.0});

    // The same ground in an image as large as the place, with the camera made here, and every part of it.
    const mu::ground::LoadedGround& ground = *tool.tools->Ground()->ground;
    const nexum::gridrpg::ImageSize image{.width = static_cast<std::uint32_t>(area.width),
                                          .height = static_cast<std::uint32_t>(area.height)};
    const nexum::gridrpg::AerialCamera camera(
        mu::ground::kCameraRules, DVec3{2'000.0, 2'400.0, tool.HeightAt(Vec2{20.0F, 24.0F})}, 1'300.0);
    nexum::render::SceneList scene(mu::ground::kBackground);
    scene.SetViewProjection(nexum::core::Mat4{camera.Projection(image) * camera.View()});
    scene.SetGround({.textures = ground.textures,
                     .light = ground.lightOnGpu,
                     .movement = mu::ground::WaterMovementAt(Seconds{3.0})});
    for (const mu::ground::GroundPartOnGpu& part : ground.parts) {
        REQUIRE(scene.AddGroundPart(part.mesh).has_value());
    }
    auto alone = Taken(nexum::render::OffscreenTarget::Create(
        tool.gpu->device, {.width = image.width, .height = image.height}));
    REQUIRE(alone.DrawScene(scene, tool.meshes, tool.textures, tool.grounds).has_value());
    const Image expected = Taken(alone.ReadImage());
    std::size_t wrong = 0;
    for (std::uint32_t y = 0; y < image.height; ++y) {
        for (std::uint32_t x = 0; x < image.width; ++x) {
            const Rgba8 seen =
                picture.At(x + static_cast<std::uint32_t>(area.x), y + static_cast<std::uint32_t>(area.y));
            wrong += Close(seen, expected.At(x, y)) ? 0U : 1U;
        }
    }
    // A pixel at the edge of two cells may go to the other one, because the two matrices round apart.
    CHECK(wrong < (std::size_t{image.width} * image.height) / 200);

    // Around the place, the picture does not change with what is behind the tools, and in it, it does.
    const Image white = tool.Draw(nexum::render::SceneList({.r = 255, .g = 255, .b = 255, .a = 255}));
    const Pixels isAround = [area](std::uint32_t x, std::uint32_t y) { return !IsIn(area, x, y); };
    const Pixels isInside = [area](std::uint32_t x, std::uint32_t y) { return IsIn(area, x, y); };
    CHECK(Different(picture, white, 0, isAround) == 0);
    CHECK(Different(picture, white, 0, isInside) == std::size_t{image.width} * image.height);
}

TEST_CASE("[0010-CA-20] only the parts that the camera sees between the panels are drawn, and the picture is "
          "the one of all of them") {
    Tool tool(CacheOf({FilesOf(HillyMap(1, {.columns = 128, .rows = 128}))}, {1}));
    tool.WaitForTheGround();
    REQUIRE(tool.tools->ShowsGround());
    const mu::ground::LoadedGround& ground = *tool.tools->Ground()->ground;
    REQUIRE(ground.parts.size() == 64);
    const Vec2 middle = tool.MiddleOfArea();
    for (const Vec2 motion : {Vec2{0.0F, 0.0F}, Vec2{250.0F, 120.0F}, Vec2{-300.0F, 280.0F}}) {
        CAPTURE(motion.x);
        // Several drags, to go far.
        for (int drag = 0; drag < 4 && motion.x != 0.0F; ++drag) {
            tool.Drag(middle, middle + motion);
        }
        tool.Point(middle);
        nexum::render::SceneList scene;
        tool.tools->FillScene(scene, Seconds{0.0});
        CHECK(scene.GroundParts().size() > 1);
        CHECK(scene.GroundParts().size() < 20);
        nexum::render::SceneList all(mu::ground::kBackground);
        all.SetViewProjection(scene.ViewProjection());
        all.SetGround(scene.Ground());
        for (const mu::ground::GroundPartOnGpu& part : ground.parts) {
            REQUIRE(all.AddGroundPart(part.mesh).has_value());
        }
        CHECK(tool.Draw(scene) == tool.Draw(all));
    }
}

TEST_CASE(
    "[0010-CA-20] the wheel and the drag over the ground move the camera, and over a panel they do not") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    const Vec2 middle = tool.MiddleOfArea();
    const Vec2 middleOfMap{20.0F, 24.0F};
    const DVec3 start = tool.Eye();

    // Over the panels at the left and at the right, the tabs and the menu.
    for (const Vec2 place : {Vec2{120.0F, 200.0F}, Vec2{120.0F, 650.0F}, Vec2{1'150.0F, 200.0F},
                             Vec2{1'150.0F, 650.0F}, Vec2{800.0F, 30.0F}, Vec2{700.0F, 8.0F}}) {
        CAPTURE(place.x);
        CAPTURE(place.y);
        tool.TurnWheel(place, 2.0F);
        CHECK(tool.Eye() == start);
        // A drag that starts there and goes over the ground.
        tool.Drag(place, middle);
        CHECK(tool.Eye() == start);
    }
    // A press that goes nowhere, or not as far as a drag, is no drag.
    tool.Click(middle);
    tool.Drag(middle, middle + Vec2{3.0F, 0.0F});
    CHECK(tool.Eye() == start);

    // One step of the wheel over the ground is one of the 8 distances.
    tool.TurnWheel(middle, 1.0F);
    CheckCameraIsOver(tool, middleOfMap, 1'200.0);
    tool.TurnWheel(middle, -3.0F);
    CheckCameraIsOver(tool, middleOfMap, 1'500.0);
    tool.TurnWheel(middle, 2.0F);
    CheckCameraIsOver(tool, middleOfMap, 1'300.0);

    // The ground goes with the pointer. What is at the right on the screen is at +X +Y in the map, and what
    // is above, at -X +Y.
    tool.Drag(middle, middle + Vec2{-120.0F, 0.0F});
    const DVec3 right = tool.Eye();
    CHECK(right.x > start.x + 50.0);
    CHECK(right.y > start.y + 50.0);
    CHECK(std::abs((right.x - start.x) - (right.y - start.y)) < 0.1);
    tool.Drag(middle, middle + Vec2{0.0F, 120.0F});
    const DVec3 above = tool.Eye();
    CHECK(above.x < right.x - 50.0);
    CHECK(above.y > right.y + 50.0);
    // It goes on while the button is held, also with the pointer over a panel.
    tool.Drag(middle, Vec2{120.0F, 300.0F});
    CHECK(tool.Eye().x > above.x + 100.0);
}

TEST_CASE("[0010-CA-20] with a session, the camera is over the character in each part of each tick of its "
          "walk, without delay") {
    WalkingWorld walks;
    Tool tool(OneLargeMap(), &walks);
    Enter(walks);
    tool.WaitForTheGround();
    REQUIRE(tool.tools->ShowsGround());

    // Standing, it is over the middle of the cell, and does not shake.
    const DVec3 standing = tool.Eye();
    for (const float alpha : {0.0F, 0.3F, 0.9F}) {
        tool.alpha = alpha;
        tool.Frame();
        CheckCameraIsOver(tool, Vec2{128.5F, 128.5F});
        CHECK(tool.Eye() == standing);
    }

    walks.GiveTheMap();
    REQUIRE(walks.client.OrderWalk({.x = 131, .y = 129}) == mu::online::OrderOutcome::Taken);
    std::size_t moved = 0;
    DVec3 last = tool.Eye();
    for (int tick = 1; tick <= 40; ++tick) {
        walks.Tick();
        for (const float alpha : {0.0F, 0.25F, 0.75F, 1.0F}) {
            tool.alpha = alpha;
            tool.Frame();
            CheckCameraIsOver(tool, PlaceOfHero(walks, alpha));
            moved += tool.Eye() != last ? 1U : 0U;
            last = tool.Eye();
        }
    }
    CHECK(moved > 60);
    CheckCameraIsOver(tool, Vec2{131.5F, 129.5F});
}

TEST_CASE(
    "[0010-CA-20] a drag has the camera let the character go, and the button of the panel has it follow "
    "again, as the key of the panel beside it") {
    WalkingWorld walks;
    Tool tool(OneLargeMap(), &walks);
    Enter(walks);
    tool.WaitForTheGround();
    walks.GiveTheMap();
    REQUIRE(walks.client.OrderWalk({.x = 140, .y = 128}) == mu::online::OrderOutcome::Taken);
    walks.Ticks(5);
    tool.Frame();
    CheckCameraIsOver(tool, PlaceOfHero(walks, tool.alpha));

    // The wheel does not let it go.
    const Vec2 middle = tool.MiddleOfArea();
    tool.TurnWheel(middle, 1.0F);
    tool.TurnWheel(middle, -1.0F);
    CheckCameraIsOver(tool, PlaceOfHero(walks, tool.alpha));

    // The character walks away, and the camera stays.
    tool.Drag(middle, middle + Vec2{150.0F, -40.0F});
    const DVec3 stays = tool.Eye();
    const Vec2 placeBefore = PlaceOfHero(walks, tool.alpha);
    walks.Ticks(12);
    tool.Frames(3);
    CHECK(PlaceOfHero(walks, tool.alpha) != placeBefore);
    CHECK(tool.Eye() == stays);

    tool.Click(tool.tools->GroundIn3D()->FollowButtonMiddle());
    CheckCameraIsOver(tool, PlaceOfHero(walks, tool.alpha));
    walks.Ticks(5);
    tool.Frame();
    CheckCameraIsOver(tool, PlaceOfHero(walks, tool.alpha));

    // The key of "Em volta" is the same choice, for the two tabs.
    tool.Click(tool.tools->Around().FollowKeyMiddle());
    const DVec3 left = tool.Eye();
    walks.Ticks(5);
    tool.Frame();
    CHECK(tool.Eye() == left);
    // A click on somebody in that panel takes the camera over them, once, and the map seen from above too,
    // when its tab comes to the front: the mark of the monster is then in the middle of the map, and not some
    // cells away, where it is with the character in the middle.
    const Vec2 middleOfMap = tool.MiddleOfArea();
    const auto monsterIsInTheMiddle = [&tool, middleOfMap] {
        return std::ranges::any_of(tool.tools->Overlay().Vertices(), [middleOfMap](const auto& corner) {
            return corner.color == mu::maptool::kNpcOrMonsterMarkColor &&
                   std::abs(corner.position.x - middleOfMap.x) < 30.0F &&
                   std::abs(corner.position.y - middleOfMap.y) < 30.0F;
        });
    };
    tool.Click(tool.tools->GroundIn3D()->FollowButtonMiddle());
    tool.tools->Shell().BringToFront("Map");
    tool.Frames(3);
    CHECK_FALSE(monsterIsInTheMiddle());
    tool.tools->Shell().BringToFront("Ground");
    tool.Frames(3);
    tool.Click(tool.tools->Around().LineMiddle(world_events::kMonster));
    tool.Frame();
    CheckCameraIsOver(tool, Vec2{134.5F, 130.5F});
    tool.tools->Shell().BringToFront("Map");
    tool.Frames(3);
    CHECK(monsterIsInTheMiddle());
}

TEST_CASE("[0010-CA-20] the camera goes with the character to another map, and back to its map with the "
          "button") {
    WalkingWorld walks;
    // The map 2 of the server is in the folder 3.
    Tool tool(CacheOf({FilesOf(HillyMap(1, ground_of_tests::kMapSize)),
                       FilesOf(PlainMap(3, ground_of_tests::kMapSize))},
                      {1, 3}),
              &walks);
    Enter(walks);
    tool.WaitForTheGround();
    CheckCameraIsOver(tool, Vec2{128.5F, 128.5F});
    Enter(walks, 2);
    tool.WaitForTheGround(3);
    REQUIRE(tool.tools->ShowsGround());
    CheckCameraIsOver(tool, Vec2{128.5F, 128.5F});

    // In another map from the list, where the character is not, the camera starts over the middle.
    tool.OpenFromTheList(0);
    tool.WaitForTheGround(1);
    CheckCameraIsOver(tool, Vec2{128.0F, 128.0F});
    tool.Click(tool.tools->GroundIn3D()->FollowButtonMiddle());
    tool.WaitForTheGround(3);
    CheckCameraIsOver(tool, Vec2{128.5F, 128.5F});
}

TEST_CASE("[0010-CA-20] the light of the slopes starts as the one of MuMain, and the other one changes the "
          "picture at once, without reading the map again, also in the next map") {
    // The second map goes up by one for one along +X, with the same white light everywhere.
    MapOfCache slope = PlainMap(2, kSmall);
    for (std::int32_t y = 0; y < kSmall.rows; ++y) {
        for (std::int32_t x = 0; x < kSmall.columns; ++x) {
            slope.heights[kSmall.PlaceOf({.x = x, .y = y})] = 100.0F * static_cast<float>(x);
        }
    }
    Tool tool(CacheOf({FilesOf(HillyMap(1, kSmall)), FilesOf(slope)}, {1, 2}));
    tool.WaitForTheGround();
    const int reads = tool.cache.gate.reads;
    const Vec2 middle = tool.MiddleOfArea();
    const ClipRect area = tool.Area();
    // Away from the ground, whose cell under the pointer has a light over it.
    const auto turnTheKey = [&tool] {
        tool.Click(tool.tools->Layers().SlopesKeyMiddle());
        tool.Point(map_shell::kOverTheMenu);
    };
    tool.Point(map_shell::kOverTheMenu);
    const Image mumain = tool.Picture();

    const Pixels isGround = [area](std::uint32_t x, std::uint32_t y) { return IsIn(area, x, y); };
    turnTheKey();
    CHECK(Different(mumain, tool.Picture(), 1, isGround) > 20'000);
    turnTheKey();
    CHECK(Different(mumain, tool.Picture(), 0, isGround) == 0);
    CHECK(tool.cache.gate.reads == reads);

    // The choice stays for the next map, whose light then comes with it. The way up from the slope is
    // (-0.7071, 0, 0.7071), and its product with the sun (0.5, -0.5, 0.5) is 0, so each corner keeps only the
    // 0.5 that the rule adds.
    turnTheKey();
    tool.OpenFromTheList(1);
    tool.WaitForTheGround(2);
    tool.Point(map_shell::kOverTheMenu);
    CHECK(Close(PixelAt(tool.Picture(), middle), {.r = 45, .g = 80, .b = 35, .a = 255}));
    turnTheKey();
    CHECK(Close(PixelAt(tool.Picture(), middle), {.r = 90, .g = 160, .b = 70, .a = 255}));
}

TEST_CASE("the counts of the panel Layers are whole beside the bar that scrolls it in a low window") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    // The white pixels of the count of each layer: between its name and the right edge of the panel.
    const auto whiteOfTheCounts = [&tool] {
        const Image picture = tool.Picture();
        std::vector<std::size_t> white;
        for (std::size_t line = 0; line < 4; ++line) {
            const auto middles = tool.tools->Layers().Middles(line);
            REQUIRE(middles.has_value());
            const auto top = static_cast<std::uint32_t>(middles->key.y) - 8;
            std::size_t count = 0;
            for (std::uint32_t y = top; y < top + 16; ++y) {
                for (std::uint32_t x = 190; x < 255; ++x) {
                    count += Close(picture.At(x, y), {.r = 255, .g = 255, .b = 255, .a = 255}) ? 1U : 0U;
                }
            }
            white.push_back(count);
        }
        return white;
    };
    const std::vector<std::size_t> whole = whiteOfTheCounts();
    for (const std::size_t count : whole) {
        CHECK(count > 5);
    }
    // Too low for the whole panel, which then gets the bar.
    tool.size = {.width = kTarget.width, .height = 600};
    tool.Frames(viewer_shell::kSettledFrames);
    CHECK(whiteOfTheCounts() == whole);
}

TEST_CASE(
    "[0010-CA-19] a map without a ground says why in the panel, and its map from above opens in the tab "
    "beside it") {
    std::vector<CacheFile> cut = FilesOf(PlainMap(2, kSmall));
    for (CacheFile& file : cut) {
        if (file.name == GroundPath(2)) {
            file.bytes.resize(100);
        }
    }
    Tool tool(CacheOf({Without(FilesOf(PlainMap(1, kSmall)), GroundPath(1)),
                       cut,
                       {AttributeFile(PlainMap(8, kSmall), 8)},
                       FilesOf(PlainMap(9, kSmall))},
                      {1, 2, 8, 9}));
    const std::string before = "O chão deste mapa não aparece em 3D: ";
    const auto check = [&](std::uint32_t folder, const std::string& reason) {
        CAPTURE(folder);
        tool.WaitForTheGround(folder);
        CHECK(tool.State() == AskedGroundState::Refused);
        CHECK(tool.tools->Shell().IsPanelSeen("Ground"));
        CHECK_FALSE(tool.tools->ShowsGround());
        const std::string shown = tool.ShownText();
        CAPTURE(shown);
        CHECK(Shows(shown, before + reason));
        CHECK(Shows(shown, "O mapa em 2D fica na aba Mapa."));
        CHECK_FALSE(Shows(shown, "Arraste para andar"));
        CHECK(tool.grounds.Count() == kNothing);
        // Only the background of the game is in the place of the ground.
        CHECK(PixelAt(tool.Picture(), tool.MiddleOfArea()) == mu::ground::kBackground);

        tool.tools->Shell().BringToFront("Map");
        tool.Frames(3);
        REQUIRE(tool.tools->Shell().IsPanelSeen("Map"));
        REQUIRE(tool.tools->ShownMap() != nullptr);
        CHECK(tool.tools->ShownMap()->numbers == MapOf(folder));
        tool.tools->Shell().BringToFront("Ground");
        tool.Frames(3);
    };
    check(1, "could not read the ground grid ground/world1.nxtiles: the file ground/world1.nxtiles does not "
             "exist");
    tool.OpenFromTheList(1);
    check(2, "the ground grid ground/world2.nxtiles is not valid: ");
    tool.OpenFromTheList(2);
    check(8, "this map has a special ground, which is not drawn in 3D yet: ");

    // A click on the map that is there asks for its ground again, which is then read again.
    tool.OpenFromTheList(1);
    tool.WaitForTheGround(2);
    const int reads = tool.cache.gate.reads;
    tool.OpenFromTheList(1);
    tool.WaitForTheGround(2);
    CHECK(tool.cache.gate.reads == reads + 1);

    // And a map with a ground opens after them.
    tool.OpenFromTheList(3);
    tool.WaitForTheGround(9);
    CHECK(tool.tools->ShowsGround());
    const std::string shown = tool.ShownText();
    CHECK_FALSE(Shows(shown, before));
    CHECK(Shows(shown, "Arraste para andar"));
}

TEST_CASE("[0010-CA-19] while a map loads, the panel says so, the frames go on and only the background is "
          "there") {
    Tool tool(OneMap(), nullptr, HeightPath(1));
    tool.Frame();
    CHECK(Shows(tool.ShownText(), "Nenhum mapa aberto. A lista está no painel Mapas."));
    tool.FramesUntil([&tool] { return tool.cache.gate.started.load(); });
    tool.Frames(10);
    CHECK(tool.State() == AskedGroundState::Reading);
    CHECK(Shows(tool.ShownText(), "Carregando o chão..."));
    CHECK(PixelAt(tool.Picture(), tool.MiddleOfArea()) == mu::ground::kBackground);
    tool.cache.gate.open = true;
    tool.WaitForTheGround();
    CHECK(tool.tools->ShowsGround());
    CHECK_FALSE(Shows(tool.ShownText(), "Carregando o chão..."));
    CHECK(PixelAt(tool.Picture(), tool.MiddleOfArea()) != mu::ground::kBackground);
}

TEST_CASE("[0010-CA-20] a window of any size shows the ground in what is left of it, or none, and the camera "
          "stays where it was") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    const DVec3 start = tool.Eye();
    int without = 0;
    for (const PixelSize size :
         {PixelSize{.width = 1'000, .height = 300}, PixelSize{.width = 420, .height = 260},
          PixelSize{.width = 160, .height = 90}, PixelSize{.width = 1, .height = 1},
          PixelSize{.width = 0, .height = 0}, PixelSize{.width = 2'000, .height = 90}, kTarget}) {
        CAPTURE(size.width);
        CAPTURE(size.height);
        tool.size = size;
        tool.Frames(3);
        nexum::render::SceneList scene;
        tool.tools->FillScene(scene, Seconds{0.0});
        if (!tool.tools->ShowsGround()) {
            CHECK(scene.GroundParts().empty());
            ++without;
            continue;
        }
        CHECK(tool.Eye() == start);
        CHECK(tool.Area().width > 0);
        CHECK(tool.Area().height > 0);
        CHECK(std::isfinite(
            nexum::core::TransformPoint(scene.ViewProjection(), nexum::core::Vec3{1.0F, 1.0F, 1.0F}).x));
    }
    CHECK(without > 0);
    REQUIRE(tool.tools->ShowsGround());
}

TEST_CASE("[0010-CA-20] the tool closed at any moment of a loading leaves nothing on the GPU") {
    SUBCASE("while a worker reads the map") {
        Tool tool(OneMap(), nullptr, HeightPath(1));
        tool.FramesUntil([&tool] { return tool.cache.gate.started.load(); });
        tool.tools.reset();
        tool.cache.gate.open = true;
        tool.cache.workers.reset();
        CHECK(tool.grounds.Count() == kNothing);
    }
    SUBCASE("while the map goes to the GPU, or when it is there") {
        Tool tool(OneLargeMap());
        const nexum::time::MonotonicClock clock;
        while (tool.State() != AskedGroundState::Sending && clock.Elapsed() < viewer_setup::kPatience) {
            tool.Frame();
        }
        tool.Frames(2);
        CHECK(tool.grounds.Count() != kNothing);
        tool.tools.reset();
        CHECK(tool.grounds.Count() == kNothing);
    }
}

TEST_CASE(
    "[0010-CA-20] an arrangement kept by the tool of before, with only the map from above, opens on the "
    "ground too") {
    std::string kept;
    {
        Tool before(OneMap(), nullptr, {}, Center::OnlyMap);
        before.FramesUntil([&before] { return before.tools->ShownMap() != nullptr; });
        kept = before.tools->Shell().LayoutText();
    }
    for (int time = 0; time < 2; ++time) {
        CAPTURE(time);
        Tool tool(OneMap());
        const auto taken = tool.tools->Shell().TakeLayout(kept);
        REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
        tool.WaitForTheGround();
        CHECK(tool.tools->ShowsGround());
        CHECK(tool.Area().width > 600);
        CHECK(tool.Area().height > 600);
        // The next one opens on the ground also when this one closes on the map.
        tool.tools->Shell().BringToFront("Map");
        tool.Frames(2);
        CHECK_FALSE(tool.tools->ShowsGround());
        kept = tool.tools->Shell().LayoutText();
    }
}
