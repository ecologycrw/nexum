// The marks of the character and of the objects around it on the panel Map (CA-14 of slice 8), in a shell of
// the authoring tools drawn by the GPU (MapShell.hpp), with a view of the world that is fed here with events,
// without packets, without a network and without a client, so whoever walks is drawn at once where the server
// said (the marks that go from cell to cell are in MapWalkTest.cpp): the map of the character, which opens by
// itself with it in the middle; the examples of the plan; an object that comes, walks, is corrected and
// leaves; where each one is turned to; the marks over every color of the map; a click on one; the map without
// its grid; the cells that the server changed; and what came from outside and is not good. The expected
// places are worked out here by hand from the place of the panel, and what the panel drew is read back from
// the GPU and from the text of ImGui.
#include <doctest/doctest.h>

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerShell.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using map_shell::Close;
using map_shell::HasLine;
using map_shell::MapShell;
using map_shell::PixelAt;
using mu::assets::AttributeGridNumbers;
using mu::maptool::kGroundColor;
using mu::maptool::kHeroMarkColor;
using mu::maptool::kMarkEdgeColor;
using mu::maptool::kMarkRingColor;
using mu::maptool::kNpcOrMonsterMarkColor;
using mu::maptool::kOtherPlayerMarkColor;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using viewer_shell::Shows;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr AttributeGridNumbers kLorencia{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
constexpr world::ObjectId kOther{0x0201};
constexpr std::uint16_t kSide = 256;

[[nodiscard]] map_test_cache::CacheFile MapOf(AttributeGridNumbers map, std::uint16_t columns,
                                              std::uint16_t rows, std::uint8_t value) {
    return map_test_cache::GridFile(map, columns, rows,
                                    std::vector<std::uint8_t>(std::size_t{columns} * rows, value));
}

// A map as large as those of the game, with this value in every cell.
[[nodiscard]] map_test_cache::CacheFile MapOf(AttributeGridNumbers map, std::uint8_t value) {
    return MapOf(map, kSide, kSide, value);
}

[[nodiscard]] world::HeroLoaded HeroAt(world::Cell cell) {
    world::HeroLoaded hero = world_events::Hero();
    hero.position = cell;
    return hero;
}

// The character in the cell (128, 128), turned to the lower left.
void EnterAtTheMiddle(MapShell& tool) {
    tool.Apply({HeroAt({128, 128}), Player(kHero, "test0Dk", {128, 128})});
    tool.WaitForTheSession();
}

// The middle of the cell that is in the middle of the panel, with a whole number of pixels for each cell.
[[nodiscard]] Vec2 MiddleOfPanel(const MapShell& tool) {
    const Vec2 middle = map_shell::MiddleOf(tool.view.Area());
    return Vec2{std::floor(middle.x + 0.5F), std::floor(middle.y + 0.5F)};
}

[[nodiscard]] Vec2 Beside(Vec2 place, float right, float down) {
    return Vec2{place.x + right, place.y + down};
}

// Whether the pixel at a place, or one next to it, has the color: the edges of a shape are blended.
[[nodiscard]] bool HasColor(const Image& picture, Vec2 place, Rgba8 color) {
    constexpr std::array<float, 3> kNext{-1.0F, 0.0F, 1.0F};
    for (const float down : kNext) {
        for (const float right : kNext) {
            if (Close(PixelAt(picture, Beside(place, right, down)), color)) {
                return true;
            }
        }
    }
    return false;
}

// How many pixels of the panel have the color.
[[nodiscard]] int PixelsOf(const MapShell& tool, const Image& picture, Rgba8 color) {
    const mu::maptool::ScreenArea area = tool.view.Area();
    const auto columns = static_cast<int>(area.size.x);
    const auto rows = static_cast<int>(area.size.y);
    int count = 0;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const Vec2 place = Beside(area.corner, static_cast<float>(column), static_cast<float>(row));
            count += Close(PixelAt(picture, place), color) ? 1 : 0;
        }
    }
    return count;
}

// A step of a direction: dx to the right and dy up.
struct Step {
    int x;
    int y;
};

// From the table of the knowledge center (section 8.1 of the spec of the protocol), by the number.
constexpr std::array<Step, 8> kSteps{{
    {.x = -1, .y = -1},
    {.x = 0, .y = -1},
    {.x = 1, .y = -1},
    {.x = 1, .y = 0},
    {.x = 1, .y = 1},
    {.x = 0, .y = 1},
    {.x = -1, .y = 1},
    {.x = -1, .y = 0},
}};

// A place inside the short line of a mark that is turned to `step`, and outside the mark of a monster, whose
// radius is 9 pixels.
[[nodiscard]] Vec2 OnTheShortLine(Vec2 mark, Step step) {
    const auto x = static_cast<float>(step.x);
    const auto y = static_cast<float>(step.y);
    const float reach = 13.0F / std::sqrt((x * x) + (y * y));
    return Beside(mark, x * reach, -y * reach);
}

// The colors from a mark up to outside it, pixel by pixel.
[[nodiscard]] std::vector<Rgba8> WayUpFrom(const Image& picture, Vec2 mark, int radius) {
    std::vector<Rgba8> way;
    for (int up = 3; up < radius + 4; ++up) {
        way.push_back(PixelAt(picture, Beside(mark, 0.0F, -static_cast<float>(up))));
    }
    return way;
}

[[nodiscard]] int Brightness(Rgba8 pixel) {
    return int{pixel.r} + int{pixel.g} + int{pixel.b};
}

// Checks that a mark has its color, then a light ring, then a dark edge, and that the map comes after them.
void CheckRingAndEdge(const Image& picture, Vec2 mark, int radius, Rgba8 fill, Rgba8 ground) {
    CHECK(HasColor(picture, Beside(mark, 0.0F, -3.0F), fill));
    const std::vector<Rgba8> way = WayUpFrom(picture, mark, radius);
    CHECK(Close(way.back(), ground));
    std::size_t lightest = 0;
    std::size_t darkest = 0;
    for (std::size_t step = 0; step < way.size(); ++step) {
        lightest = Brightness(way[step]) > Brightness(way[lightest]) ? step : lightest;
        darkest = Brightness(way[step]) < Brightness(way[darkest]) ? step : darkest;
    }
    // White is 765. The ring and the edge are 1.5 pixels wide, so a pixel may blend a quarter of the next
    // one.
    CHECK(Brightness(way[lightest]) > 540);
    CHECK(Brightness(way[darkest]) < 250);
    CHECK(lightest < darkest);
}

} // namespace

TEST_CASE(
    "[0008-CA-14] the examples of the plan: at 8 pixels for each cell, with the character in "
    "(128, 128), the object in (130, 128) is 16 pixels to the right and the one in (128, 130) 16 above") {
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    tool.view.SetPixelsPerCell(8.0F);
    tool.Apply({Player(kOther, "test1Dk", {130, 128}), Monster(kMonster, 14, {128, 130})});
    tool.Frame();
    const Vec2 middle = MiddleOfPanel(tool);
    const Image picture = tool.Picture();
    // The mark of the character has a dark point in its middle, and its color around it.
    CHECK(Close(PixelAt(picture, middle), kMarkEdgeColor));
    CHECK(Close(PixelAt(picture, Beside(middle, 5.0F, 0.0F)), kHeroMarkColor));
    CHECK(Close(PixelAt(picture, Beside(middle, 16.0F, 0.0F)), kOtherPlayerMarkColor));
    CHECK(Close(PixelAt(picture, Beside(middle, 0.0F, -16.0F)), kNpcOrMonsterMarkColor));
    // Neither turned nor mirrored.
    CHECK_FALSE(HasColor(picture, Beside(middle, -16.0F, 0.0F), kOtherPlayerMarkColor));
    CHECK_FALSE(HasColor(picture, Beside(middle, 0.0F, 16.0F), kNpcOrMonsterMarkColor));
}

TEST_CASE("[0008-CA-14] the short line of a mark goes to where the object is turned: the direction 3 to the "
          "right, and each of the 8 to the side of its step") {
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    // 5 cells to the right of the character, at 16 pixels for each cell.
    const Vec2 mark = Beside(MiddleOfPanel(tool), 80.0F, 0.0F);
    const auto pictureOf = [&tool](std::uint8_t direction) {
        world::ObjectEntered monster = Monster(kMonster, 14, {133, 128});
        monster.rotation = direction;
        tool.Apply({monster});
        tool.Frame();
        return tool.Picture();
    };
    for (std::size_t direction = 0; direction < kSteps.size(); ++direction) {
        CAPTURE(direction);
        const Image picture = pictureOf(static_cast<std::uint8_t>(direction));
        for (std::size_t side = 0; side < kSteps.size(); ++side) {
            CAPTURE(side);
            CHECK(HasColor(picture, OnTheShortLine(mark, kSteps[side]), kNpcOrMonsterMarkColor) ==
                  (side == direction));
        }
    }
    // A walk from 5 cells below, whose line comes from there: the direction 5, up, was the one before it.
    tool.Apply({world::ObjectStartedWalking{
        .id = kMonster, .source = {133, 123}, .target = {133, 128}, .rotation = 5}});
    tool.Frame();
    CHECK_FALSE(HasColor(tool.Picture(), OnTheShortLine(mark, kSteps[5]), kNpcOrMonsterMarkColor));
    // A number that is no direction draws no line.
    const Image picture = pictureOf(8);
    CHECK(Close(PixelAt(picture, mark), kNpcOrMonsterMarkColor));
    for (const Step step : kSteps) {
        CHECK_FALSE(HasColor(picture, OnTheShortLine(mark, step), kNpcOrMonsterMarkColor));
    }
}

TEST_CASE("[0008-CA-14] an object that comes has a mark, one that walks has it where it goes, with a line "
          "from where it was, a corrected one goes to the cell of the server, and one that leaves has none") {
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    const Vec2 middle = MiddleOfPanel(tool);
    // At 16 pixels for each cell: 6 cells to the right, 10 to the right, and 6 to the right and 4 below.
    const Vec2 first = Beside(middle, 96.0F, 0.0F);
    const Vec2 second = Beside(middle, 160.0F, 0.0F);
    const Vec2 third = Beside(middle, 96.0F, 64.0F);
    const Vec2 between = Beside(middle, 128.0F, 0.0F);
    const Rgba8 red = kNpcOrMonsterMarkColor;
    CHECK(PixelsOf(tool, tool.Picture(), red) == 0);

    world::ObjectEntered monster = Monster(kMonster, 14, {134, 128});
    monster.rotation = 5;
    tool.Apply({monster});
    tool.Frame();
    Image picture = tool.Picture();
    CHECK(Close(PixelAt(picture, first), red));
    CHECK_FALSE(HasColor(picture, between, red));
    const int alone = PixelsOf(tool, picture, red);

    tool.Apply({world::ObjectStartedWalking{
        .id = kMonster, .source = {134, 128}, .target = {138, 128}, .rotation = 5}});
    tool.Frame();
    picture = tool.Picture();
    CHECK(Close(PixelAt(picture, second), red));
    CHECK(HasColor(picture, between, red));
    CHECK(HasColor(picture, Beside(first, 2.0F, 0.0F), red));
    // The line starts where the object was: no mark there, and nothing at its other side.
    CHECK_FALSE(HasColor(picture, Beside(first, 0.0F, 4.0F), red));
    CHECK_FALSE(HasColor(picture, Beside(first, -4.0F, 0.0F), red));

    tool.Apply({world::PositionCorrected{.id = kMonster, .position = {134, 124}}});
    tool.Frame();
    picture = tool.Picture();
    CHECK(Close(PixelAt(picture, third), red));
    CHECK_FALSE(HasColor(picture, between, red));
    CHECK(PixelsOf(tool, picture, red) == alone);

    tool.Apply({world::ObjectLeft{.id = kMonster}});
    tool.Frame();
    CHECK(PixelsOf(tool, tool.Picture(), red) == 0);
}

TEST_CASE("[0008-CA-14] the marks have a light ring and a dark edge over every color of the map, from near "
          "and from far") {
    // The value of each layer of color, and the ground. The layer of the cells where only the client walks is
    // off at first.
    struct Ground {
        std::uint8_t value;
        bool onlyClientWalks;
    };
    constexpr std::array<Ground, 8> kGrounds{{{.value = 0x00, .onlyClientWalks = false},
                                              {.value = 0x01, .onlyClientWalks = false},
                                              {.value = 0x04, .onlyClientWalks = false},
                                              {.value = 0x08, .onlyClientWalks = false},
                                              {.value = 0x10, .onlyClientWalks = false},
                                              {.value = 0x20, .onlyClientWalks = false},
                                              {.value = 0x40, .onlyClientWalks = false},
                                              {.value = 0x20, .onlyClientWalks = true}}};
    // The 8 maps are layers of one, so the tool opens once: each one has its value in every cell.
    std::vector<map_test_cache::CacheFile> files;
    files.reserve(kGrounds.size());
    for (std::uint32_t index = 0; index < kGrounds.size(); ++index) {
        // States of the map of the character, whose marks show on all of them.
        files.push_back(MapOf({.folder = 1, .grid = 10 + index}, kGrounds[index].value));
    }
    MapShell tool(std::move(files));
    // Turned to the lower left, so nothing is over their marks.
    tool.Apply({HeroAt({128, 128}), Player(kHero, "test0Dk", {128, 128}),
                Player(kOther, "test1Dk", {188, 128}), Monster(kMonster, 14, {128, 188})});
    tool.WaitForTheSession();
    tool.session.SetFollowsHero(false);
    for (std::uint32_t index = 0; index < kGrounds.size(); ++index) {
        CAPTURE(index);
        tool.view.SetLayers({.onlyClientWalks = kGrounds[index].onlyClientWalks});
        tool.Open({.folder = 1, .grid = 10 + index});
        const Rgba8 ground = mu::maptool::ColorOfCell(kGrounds[index].value, tool.view.Layers());
        // The whole map, with less than 2 pixels for each cell, and then nearer.
        for (const float pixels : {0.0F, 3.0F}) {
            CAPTURE(pixels);
            tool.view.SetPixelsPerCell(pixels);
            tool.Frame();
            const Image picture = tool.Picture();
            CheckRingAndEdge(picture, tool.view.MiddleOf({.x = 128, .y = 128}), 10, kHeroMarkColor, ground);
            CheckRingAndEdge(picture, tool.view.MiddleOf({.x = 188, .y = 128}), 8, kOtherPlayerMarkColor,
                             ground);
            CheckRingAndEdge(picture, tool.view.MiddleOf({.x = 128, .y = 188}), 9, kNpcOrMonsterMarkColor,
                             ground);
        }
    }
}

TEST_CASE("[0008-CA-14] a click on a mark chooses its object before the cell under it, with a frame around "
          "the mark, and a click beside it chooses the cell") {
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    tool.Apply({Player(kOther, "test1Dk", {134, 128}), Monster(kMonster, 14, {128, 134})});
    tool.Frame();
    const Vec2 middle = MiddleOfPanel(tool);
    const Vec2 other = Beside(middle, 96.0F, 0.0F);
    const Vec2 monster = Beside(middle, 0.0F, -96.0F);
    // How far each mark goes from its middle, which is where its frames start.
    constexpr float kOfAPlayer = 8.0F;
    constexpr float kOfAMonster = 9.0F;
    // The frames go 3 pixels out of the mark: two of the light one, and the dark one.
    const auto framed = [&tool](Vec2 mark, float radius) {
        const Image picture = tool.Picture();
        return Close(PixelAt(picture, Beside(mark, -radius - 1.0F, -6.0F)), kMarkRingColor) &&
               Close(PixelAt(picture, Beside(mark, -radius - 2.0F, -6.0F)), kMarkRingColor) &&
               Close(PixelAt(picture, Beside(mark, -radius - 3.0F, -6.0F)), kMarkEdgeColor);
    };
    CHECK_FALSE(framed(other, kOfAPlayer));
    CHECK_FALSE(framed(monster, kOfAMonster));

    tool.Click(other);
    CHECK(tool.choice->Object() == kOther);
    CHECK_FALSE(tool.choice->Cell(tool.opening.Asked()).has_value());
    CHECK(HasLine(tool.ShownLines(), "Jogador: test1Dk"));
    tool.Frame();
    CHECK(framed(other, kOfAPlayer));
    CHECK_FALSE(framed(monster, kOfAMonster));

    tool.Click(monster);
    CHECK(tool.choice->Object() == kMonster);
    tool.Frame();
    CHECK(framed(monster, kOfAMonster));
    CHECK_FALSE(framed(other, kOfAPlayer));
    tool.Click(middle);
    CHECK(tool.choice->Object() == kHero);
    CHECK(HasLine(tool.ShownLines(), "Seu personagem: test0Dk"));

    // The next cell to the right of the one of the mark, whose middle is 16 pixels away.
    tool.Click(Beside(other, 16.0F, 0.0F));
    CHECK_FALSE(tool.choice->Object().has_value());
    const auto cell = tool.choice->Cell(tool.opening.Asked());
    REQUIRE(cell.has_value());
    CHECK(cell->cell == GridCell{.x = 135, .y = 128});

    // A drag from a mark moves the map, and chooses nothing.
    tool.Drag(other, Beside(other, 40.0F, 0.0F));
    CHECK_FALSE(tool.choice->Object().has_value());
}

TEST_CASE("[0008-CA-14] the mark of the character before its object is in view is not a thing to choose: the "
          "click takes the cell") {
    MapShell tool({MapOf(kLorencia, 0)});
    tool.Apply({HeroAt({128, 128})});
    tool.WaitForTheSession();
    const Vec2 middle = MiddleOfPanel(tool);
    CHECK(Close(PixelAt(tool.Picture(), Beside(middle, 5.0F, 0.0F)), kHeroMarkColor));
    tool.Click(middle);
    CHECK_FALSE(tool.choice->Object().has_value());
    const auto cell = tool.choice->Cell(tool.opening.Asked());
    REQUIRE(cell.has_value());
    CHECK(cell->cell == GridCell{.x = 128, .y = 128});
}

TEST_CASE("[0008-CA-14] the map of the character opens by itself and follows it, the wheel keeps it in the "
          "middle, and a drag stops the following") {
    MapShell tool({MapOf(kLorencia, 0)});
    tool.Frames(viewer_shell::kSettledFrames);
    CHECK(Shows(tool.ShownText(), "Nenhum mapa aberto."));
    EnterAtTheMiddle(tool);
    CHECK(Shows(tool.ShownText(), "256 × 256 células."));
    const Vec2 middle = MiddleOfPanel(tool);
    const auto heroIsAt = [&tool](Vec2 place) {
        return Close(PixelAt(tool.Picture(), Beside(place, 5.0F, 0.0F)), kHeroMarkColor);
    };
    CHECK(heroIsAt(middle));
    tool.Apply({world::ObjectStartedWalking{.id = kHero, .source = {128, 128}, .target = {120, 135}}});
    tool.Frame();
    CHECK(heroIsAt(middle));
    // With the pointer far from the character, up to 32 pixels for each cell.
    for (int turn = 0; turn < 5; ++turn) {
        tool.TurnWheel(Beside(middle, 150.0F, 100.0F), 1.0F);
        CHECK(heroIsAt(middle));
    }
    CHECK(tool.view.PixelsPerCell() == 32.0F);

    // A click does not stop it, and a drag does.
    tool.Click(Beside(middle, 100.0F, 0.0F));
    CHECK(tool.session.FollowsHero());
    const Vec2 dragged = Beside(middle, 96.0F, 64.0F);
    tool.Drag(middle, dragged);
    CHECK_FALSE(tool.session.FollowsHero());
    CHECK(heroIsAt(dragged));
    // Two cells to the left, and the map stays.
    tool.Apply({world::PositionCorrected{.id = kHero, .position = {118, 135}}});
    tool.Frame();
    CHECK(heroIsAt(Beside(dragged, -64.0F, 0.0F)));
}

TEST_CASE("[0008-CA-14] without the grid of the map of the character, the panel says which one is missing, "
          "and the marks are over an empty place") {
    MapShell tool({});
    EnterAtTheMiddle(tool);
    tool.Apply({Monster(kMonster, 14, {134, 128}), Player(kOther, "test1Dk", {255, 0})});
    tool.Frame();
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "Falta a grade do mapa do personagem (World1, grade 1): could not read the map "
                       "attributes/world1/terrain1.nxcells"));
    // Every cell that the server may say has a place.
    CHECK_FALSE(Shows(shown, "fora deste mapa"));
    const Vec2 middle = MiddleOfPanel(tool);
    const Image picture = tool.Picture();
    CHECK(Close(PixelAt(picture, Beside(middle, 5.0F, 0.0F)), kHeroMarkColor));
    CHECK(Close(PixelAt(picture, Beside(middle, 96.0F, 0.0F)), kNpcOrMonsterMarkColor));
    CHECK(PixelsOf(tool, picture, kGroundColor) == 0);

    // The object is chosen as on any map, and a cell without attributes is not.
    tool.Click(Beside(middle, 96.0F, 0.0F));
    CHECK(tool.choice->Object() == kMonster);
    tool.Click(Beside(middle, 0.0F, 48.0F));
    CHECK(tool.choice->Object() == kMonster);
    CHECK(Shows(tool.ShownText(), "Célula (128, 125)"));
    CHECK_FALSE(Shows(tool.ShownText(), "valor"));

    // A map of the list that does not open has no marks: it is not the one of the character.
    tool.Open({.folder = 7, .grid = 7});
    const std::string other = tool.ShownText();
    CHECK(Shows(other, "O mapa não abriu: could not read the map attributes/world7/terrain7.nxcells"));
    CHECK_FALSE(Shows(other, "Falta a grade"));
    CHECK(PixelsOf(tool, tool.Picture(), kHeroMarkColor) == 0);
}

TEST_CASE("[0008-CA-14] without the image of the map, which the store refuses, the marks and the attributes "
          "are still there") {
    // Room for the letters of ImGui and for one texture, which the test takes.
    MapShell tool({MapOf(kLorencia, 0x10)}, {}, 2);
    tool.Frames(viewer_shell::kSettledFrames);
    const auto taken = tool.textures.Upload(Image(1, 1));
    REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
    EnterAtTheMiddle(tool);
    const Vec2 middle = MiddleOfPanel(tool);
    CHECK(Close(PixelAt(tool.Picture(), Beside(middle, 5.0F, 0.0F)), kHeroMarkColor));
    tool.PointAt(middle);
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "A placa de vídeo recusou a imagem do mapa: "));
    CHECK(Shows(shown, "Célula (128, 128), valor 16: água"));
}

TEST_CASE("[0008-CA-14] a map that is not the one of the character has no marks, and to follow it again "
          "brings them back") {
    MapShell tool({MapOf(kLorencia, 0), MapOf(kSecond, 0x10)});
    EnterAtTheMiddle(tool);
    tool.Apply({world::TerrainChanged{.start = {1, 1}, .end = {2, 2}, .attributes = 4}});
    tool.Frame();
    CHECK(PixelsOf(tool, tool.Picture(), kHeroMarkColor) > 50);
    tool.Open(kSecond);
    CHECK(PixelsOf(tool, tool.Picture(), kHeroMarkColor) == 0);
    CHECK_FALSE(Shows(tool.ShownText(), "o servidor mudou células"));
    // Where the mark would be, a click takes the cell.
    tool.Click(MiddleOfPanel(tool));
    CHECK_FALSE(tool.choice->Object().has_value());
    CHECK(tool.choice->Cell(tool.opening.Asked()).has_value());

    tool.session.SetFollowsHero(true);
    tool.WaitForTheMap();
    CHECK(tool.opening.Asked().numbers == kLorencia);
    CHECK(PixelsOf(tool, tool.Picture(), kHeroMarkColor) > 50);
}

TEST_CASE("[0008-CA-14] the panel says how many times the server changed cells, and that they are not "
          "painted") {
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    CHECK_FALSE(Shows(tool.ShownText(), "o servidor mudou células"));
    const world::TerrainChanged change{.start = {120, 120}, .end = {130, 130}, .attributes = 4};
    tool.Apply({change});
    CHECK(Shows(tool.ShownText(),
                "Nesta sessão, o servidor mudou células 1 vez. O que mudou não está pintado."));
    tool.Apply({change, change});
    CHECK(Shows(tool.ShownText(),
                "Nesta sessão, o servidor mudou células 3 vezes. O que mudou não está pintado."));
    tool.Frames(2);
    CHECK(PixelsOf(tool, tool.Picture(), mu::maptool::ColorOfCell(4, {})) == 0);
}

TEST_CASE("[0008-CA-14] an object in a cell that the map does not have stops nothing: it has no mark, and "
          "the panel says how many there are") {
    // A map smaller than the cells that the server may say.
    MapShell tool({MapOf(kLorencia, 140, 135, 0)});
    EnterAtTheMiddle(tool);
    tool.Apply({Monster(kMonster, 14, {134, 128}), Monster({0x0022}, 14, {255, 255})});
    CHECK(Shows(tool.ShownText(), "1 objeto fora deste mapa, sem marca."));
    tool.Apply({Player(kOther, "test1Dk", {140, 134})});
    CHECK(Shows(tool.ShownText(), "2 objetos fora deste mapa, sem marca."));
    tool.Frame();
    const Image picture = tool.Picture();
    CHECK(PixelsOf(tool, picture, kOtherPlayerMarkColor) == 0);
    CHECK(PixelsOf(tool, picture, kNpcOrMonsterMarkColor) > 10);
    // The character itself outside the map: the nearest cell goes to the middle.
    tool.Apply({world::PositionCorrected{.id = kHero, .position = {255, 0}}});
    tool.Frame();
    CHECK(tool.view.CellAt(Beside(map_shell::MiddleOf(tool.view.Area()), 1.0F, -1.0F)) ==
          GridCell{.x = 139, .y = 0});
    CHECK(PixelsOf(tool, tool.Picture(), kHeroMarkColor) == 0);
}

TEST_CASE(
    "[0008-CA-14] with more objects than the marks, the tool still draws, and says how many have none") {
    constexpr int kPlayers = 3000;
    constexpr int kInARow = 36;
    MapShell tool({MapOf(kLorencia, 0)});
    EnterAtTheMiddle(tool);
    for (int index = 0; index < kPlayers; ++index) {
        const world::Cell cell{static_cast<std::uint8_t>(110 + (index % kInARow)),
                               static_cast<std::uint8_t>(115 + ((index / kInARow) % 26))};
        world::ObjectEntered player =
            Player(world::ObjectId{static_cast<std::uint16_t>(0x1000 + index)}, "a", cell);
        // Each one walks, so it has the most shapes that a mark may have.
        player.target.y = static_cast<std::uint8_t>(cell.y + 1);
        tool.Apply({player});
    }
    // 3,000 and the character, less the 512 marks.
    CHECK(Shows(tool.ShownText(), "O mapa mostra até 512 marcas: 2489 objetos ficaram sem marca."));
    // The shell refuses a frame with more shapes than the overlay holds, and Frame requires that it did not.
    tool.Frame();
    CHECK(Close(PixelAt(tool.Picture(), Beside(MiddleOfPanel(tool), 5.0F, 0.0F)), kHeroMarkColor));
}
