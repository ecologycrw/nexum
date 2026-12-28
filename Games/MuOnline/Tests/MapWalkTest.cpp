// The walks on the map tool (CA-15 of slice 9), in a shell of the authoring tools drawn by the GPU
// (MapShell.hpp), with the online client and a server of test, to which each tick gives the events that are
// written here (WalkingWorld.hpp and MapWithWalks.hpp): the marks between two cells, with their short lines,
// and nothing else of whoever walks (CA-08 of slice 10); the map that slides under the character; the clicks;
// and the cells that the panel "Em volta" and the Inspector say. The expected places are worked out here from
// the numbers of the plan and the place of the panel. Each part of a tick is in ObjectPlacesTest.cpp, and the
// one that the program gives, in MapSessionTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

#include "MapShell.hpp"
#include "MapWithWalks.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using map_shell::Close;
using map_shell::HasColor;
using map_shell::HasLine;
using map_shell::MapShell;
using map_shell::PixelAt;
using map_with_walks::Enter;
using map_with_walks::kMonsterStart;
using map_with_walks::OpenField;
using map_with_walks::ToolWithTheMap;
using mu::maptool::kGroundColor;
using mu::maptool::kHeroMarkColor;
using mu::maptool::kNpcOrMonsterMarkColor;
using mu::online::OrderOutcome;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using walking_world::MiddleAt;
using walking_world::WalkingWorld;
using walking_world::Way;
using world_events::kHero;
using world_events::kMonster;

constexpr world::Cell kMonsterEnd{138, 129};

// The way of the monster, an example of the plan in another place: 3, 3, 3 and 4. The steps end in the ticks
// 9, 17, 25 and 37.
[[nodiscard]] Way WayOfTheMonster() {
    return {.cells = {{.x = 134, .y = 128},
                      {.x = 135, .y = 128},
                      {.x = 136, .y = 128},
                      {.x = 137, .y = 128},
                      {.x = 138, .y = 129}},
            .directions = {3, 3, 3, 4}};
}

// The server walks it, turned up before the walk.
[[nodiscard]] world::ObjectStartedWalking WalkOfTheMonster() {
    return {.id = kMonster, .source = kMonsterStart, .target = kMonsterEnd, .rotation = 5};
}

// The steps of the directions, by their numbers (section 8.1 of the spec of the protocol), with Y up.
constexpr std::array<std::array<float, 2>, 8> kSteps{{{-1.0F, -1.0F},
                                                      {0.0F, -1.0F},
                                                      {1.0F, -1.0F},
                                                      {1.0F, 0.0F},
                                                      {1.0F, 1.0F},
                                                      {0.0F, 1.0F},
                                                      {-1.0F, 1.0F},
                                                      {-1.0F, 0.0F}}};

// The numbers of the directions to which a mark of a monster has a short line, which goes from 9 to 16 pixels
// from its middle.
[[nodiscard]] std::vector<std::size_t> LinesOf(const Image& picture, Vec2 mark) {
    std::vector<std::size_t> lines;
    for (std::size_t direction = 0; direction < kSteps.size(); ++direction) {
        const auto [x, y] = kSteps[direction];
        const float reach = 13.0F / std::sqrt((x * x) + (y * y));
        if (HasColor(picture, mark + Vec2{x * reach, -y * reach}, kNpcOrMonsterMarkColor)) {
            lines.push_back(direction);
        }
    }
    return lines;
}

using Directions = std::vector<std::size_t>;

// How far from its middle a mark of a monster draws, along each axis: its radius, 9 pixels, its short line, 7
// more, the dark edge of the line and the blending of a pixel cut by them.
constexpr float kReachOfAMark = 19.0F;

// How many pixels of the map differ between two pictures of the panel, outside of what a mark with its middle
// at `mark` draws.
[[nodiscard]] int PixelsChangedAwayFrom(Vec2 mark, const MapShell& tool, const Image& before,
                                        const Image& after) {
    const mu::maptool::ScreenArea area = tool.view.Area();
    const auto columns = static_cast<int>(area.size.x);
    const auto rows = static_cast<int>(area.size.y);
    int changed = 0;
    for (int row = 0; row < rows; ++row) {
        for (int column = 0; column < columns; ++column) {
            const Vec2 place = area.corner + Vec2{static_cast<float>(column), static_cast<float>(row)};
            const bool isOfTheMark =
                std::max(std::abs(place.x - mark.x), std::abs(place.y - mark.y)) <= kReachOfAMark;
            if (!isOfTheMark && !Close(PixelAt(before, place), PixelAt(after, place))) {
                ++changed;
            }
        }
    }
    return changed;
}

// Whether a line of the panel "Em volta" has these words, without the bars that ImGui writes around the
// columns of a table.
[[nodiscard]] bool HasWords(const std::vector<std::string>& lines, std::string_view words) {
    return std::ranges::any_of(lines, [words](std::string line) {
        std::erase(line, '|');
        std::string text;
        for (const char letter : line) {
            if (letter != ' ' || (!text.empty() && text.back() != ' ')) {
                text += letter;
            }
        }
        return text == words || text == std::string(words) + " ";
    });
}

} // namespace

TEST_CASE("[0009-CA-15] the mark of whoever walks is drawn between two cells, with its short line to where "
          "the step goes, and stands at the end of the walk") {
    ToolWithTheMap shown;
    const Way way = WayOfTheMonster();
    // It stands, turned to the right.
    const Vec2 start = shown.PlaceOf({134.5F, 128.5F});
    Image picture = shown.PictureAt(0.0F);
    CHECK(Close(PixelAt(picture, start), kNpcOrMonsterMarkColor));
    CHECK(LinesOf(picture, start) == Directions{3});

    shown.walks.GiveTheMap();
    shown.walks.Tick({WalkOfTheMonster()});
    const Vec2 end = shown.PlaceOf({138.5F, 129.5F});
    int tick = 1;
    for (const int next : {4, 12, 21, 31, 45}) {
        CAPTURE(next);
        shown.walks.Ticks(next - tick);
        tick = next;
        picture = shown.PictureAt(0.5F);
        const Vec2 mark = shown.PlaceOf(MiddleAt(way, tick, 0.5F));
        CHECK(Close(PixelAt(picture, mark), kNpcOrMonsterMarkColor));
        CHECK(LinesOf(picture, mark) == Directions{tick < 25 ? std::size_t{3} : std::size_t{4}});
        // Neither the mark nor a line is where it came from, and nothing is where it goes before the last
        // step, whose short line may already reach it.
        if (tick < 25) {
            CHECK_FALSE(HasColor(picture, end, kNpcOrMonsterMarkColor));
        }
        if (tick >= 21) {
            CHECK_FALSE(HasColor(picture, start, kNpcOrMonsterMarkColor));
            CHECK(Close(PixelAt(picture, start + Vec2{4.0F, 4.0F}), kGroundColor));
        }
    }
    CHECK(Close(PixelAt(picture, end), kNpcOrMonsterMarkColor));
}

TEST_CASE("[0009-CA-15] without the map of the character, the mark is at once where the server walks it, "
          "without a line from where it came") {
    ToolWithTheMap shown;
    const Vec2 start = shown.PlaceOf({134.5F, 128.5F});
    const Vec2 end = shown.PlaceOf({138.5F, 129.5F});
    CHECK(HasColor(shown.PictureAt(0.5F), start + Vec2{2.0F, 0.0F}, kNpcOrMonsterMarkColor));
    REQUIRE(shown.walks.client.NeedsMapOfHero());
    shown.walks.Tick({WalkOfTheMonster()});
    const Image picture = shown.PictureAt(0.5F);
    CHECK(Close(PixelAt(picture, end), kNpcOrMonsterMarkColor));
    // Turned to where the server said, up, because nobody knows the steps.
    CHECK(LinesOf(picture, end) == Directions{5});
    CHECK_FALSE(HasColor(picture, start + Vec2{2.0F, 0.0F}, kNpcOrMonsterMarkColor));
    CHECK_FALSE(HasColor(picture, (start + end) * 0.5F, kNpcOrMonsterMarkColor));
}

TEST_CASE(
    "[0010-CA-08] of whoever walks, the panel draws only the mark with its short line, and nothing from "
    "where they came, with the map of the character and without it") {
    ToolWithTheMap shown;
    // The map with only the character, which stands.
    shown.walks.Tick({world::ObjectLeft{.id = kMonster}});
    const Image without = shown.PictureAt(0.5F);
    // The mark is there, and nothing of it is anywhere else.
    const auto checkOnlyTheMark = [&](Vec2 mark) {
        const Image picture = shown.PictureAt(0.5F);
        CHECK(Close(PixelAt(picture, mark), kNpcOrMonsterMarkColor));
        CHECK(PixelsChangedAwayFrom(mark, shown.tool, without, picture) == 0);
        // The same look sees the mark, from a place far from it.
        CHECK(PixelsChangedAwayFrom({0.0F, 0.0F}, shown.tool, without, picture) > 100);
    };
    shown.walks.Tick({world_events::Monster(kMonster, 14, kMonsterStart)});
    checkOnlyTheMark(shown.PlaceOf({134.5F, 128.5F}));

    SUBCASE("with the map, on every step of the way and after it") {
        shown.walks.GiveTheMap();
        shown.walks.Tick({WalkOfTheMonster()});
        int tick = 1;
        for (const int next : {4, 12, 21, 31, 45}) {
            CAPTURE(next);
            shown.walks.Ticks(next - tick);
            tick = next;
            checkOnlyTheMark(shown.PlaceOf(MiddleAt(WayOfTheMonster(), tick, 0.5F)));
        }
    }
    SUBCASE("without the map, at once in the last cell") {
        REQUIRE(shown.walks.client.NeedsMapOfHero());
        shown.walks.Tick({WalkOfTheMonster()});
        checkOnlyTheMark(shown.PlaceOf({138.5F, 129.5F}));
    }
}

TEST_CASE("[0009-CA-15] the map slides under the mark of the character while it walks, stands still when it "
          "stands, and stays when the tool does not follow it") {
    ToolWithTheMap shown;
    MapShell& tool = shown.tool;
    shown.walks.GiveTheMap();
    const Vec2 middle = shown.PlaceOf({128.5F, 128.5F});
    // Where the corner of the map is, at each part of a tick.
    const auto corners = [&] {
        std::vector<Vec2> places;
        for (const float alpha : {0.0F, 0.15F, 0.3F, 0.45F, 0.6F, 0.75F, 0.9F}) {
            tool.alpha = alpha;
            tool.Frame();
            places.push_back(tool.view.PlaceOf({0.0F, 0.0F}));
        }
        return places;
    };
    const auto allTheSame = [](const std::vector<Vec2>& places) {
        return std::ranges::all_of(places, [&](Vec2 place) { return place == places.front(); });
    };
    CHECK(allTheSame(corners()));

    // Four steps up, ahead of the server.
    REQUIRE(shown.walks.client.OrderWalk({.x = 128, .y = 132}) == OrderOutcome::Taken);
    const Way way{.cells = {{.x = 128, .y = 128},
                            {.x = 128, .y = 129},
                            {.x = 128, .y = 130},
                            {.x = 128, .y = 131},
                            {.x = 128, .y = 132}},
                  .directions = {5, 5, 5, 5}};
    shown.walks.Ticks(12);
    const std::vector<Vec2> sliding = corners();
    CHECK_FALSE(allTheSame(sliding));
    // It goes down, and never to the side.
    CHECK(std::ranges::is_sorted(sliding, {}, &Vec2::y));
    CHECK(std::ranges::all_of(sliding, [&](Vec2 place) { return place.x == sliding.front().x; }));
    const Image picture = shown.PictureAt(0.5F);
    CHECK(Close(PixelAt(picture, middle + Vec2{5.0F, 0.0F}), kHeroMarkColor));
    const Vec2 hero = MiddleAt(way, 12, 0.5F);
    CHECK(Close(PixelAt(picture, shown.PlaceOf({134.5F, 128.5F}, hero)), kNpcOrMonsterMarkColor));

    // The map stays, and the mark goes on over it.
    tool.session.SetFollowsHero(false);
    const Vec2 corner = tool.view.PlaceOf({0.0F, 0.0F});
    shown.walks.Ticks(18);
    const Image later = shown.PictureAt(0.5F);
    CHECK(tool.view.PlaceOf({0.0F, 0.0F}) == corner);
    CHECK_FALSE(HasColor(later, middle + Vec2{5.0F, 0.0F}, kHeroMarkColor));
    const Vec2 moved = shown.PlaceOf(MiddleAt(way, 30, 0.5F), hero);
    CHECK(Close(PixelAt(later, moved + Vec2{5.0F, 0.0F}), kHeroMarkColor));

    // It arrives, and the map that follows it stands again.
    tool.session.SetFollowsHero(true);
    shown.walks.Ticks(10);
    CHECK(allTheSame(corners()));
    CHECK(Close(PixelAt(shown.PictureAt(0.5F), middle + Vec2{5.0F, 0.0F}), kHeroMarkColor));
}

TEST_CASE("[0009-CA-15] a click takes whoever walks where the mark is, and not where they go") {
    ToolWithTheMap shown;
    MapShell& tool = shown.tool;
    shown.walks.GiveTheMap();
    shown.walks.Tick({WalkOfTheMonster()});
    shown.walks.Ticks(11);
    tool.alpha = 0.5F;
    tool.Click(shown.PlaceOf({138.5F, 129.5F}));
    CHECK_FALSE(tool.choice->Object().has_value());
    CHECK(tool.choice->Cell(tool.opening.Asked()).has_value());
    tool.Click(shown.PlaceOf(MiddleAt(WayOfTheMonster(), 12, 0.5F)));
    CHECK(tool.choice->Object() == kMonster);

    // To show it puts it in the middle where it is now, on its way from the cell (135, 128) to the next one.
    tool.session.ShowObject(kMonster);
    tool.Frame();
    const Vec2 middle = shown.PlaceOf({128.5F, 128.5F});
    CHECK(Close(PixelAt(tool.Picture(), middle), kNpcOrMonsterMarkColor));
}

TEST_CASE("[0009-CA-15] the panel Em volta and the Inspector say the cell where each one is now, which "
          "changes at each step, and the steps are counted from there") {
    WalkingWorld walks;
    MapShell tool(OpenField(), {.server = &walks.server, .client = &walks.client});
    Enter(walks);
    tool.WaitForTheSession();
    walks.GiveTheMap();
    const auto has = [&](std::string_view line) { return HasWords(tool.ShownLines(), line); };
    CHECK(has("Seu personagem:"));
    CHECK(has("test0Dk (128, 128)"));
    CHECK(has("tipo 14 134, 128 6"));
    tool.choice->ChooseObject(kMonster);
    CHECK(has("Parado na célula (134, 128)"));
    CHECK(has("Direção: 3"));

    // The character goes three cells to the right, ahead of the server: its steps end in the ticks 9, 17
    // and 25.
    REQUIRE(walks.client.OrderWalk({.x = 131, .y = 128}) == OrderOutcome::Taken);
    struct Expected {
        int tick;
        const char* hero;
        const char* monster;
        const char* place;
        const char* direction;
    };
    constexpr std::array<Expected, 6> kExpected{{
        {1, "test0Dk (129, 128)", "tipo 14 135, 128 6", "Na célula (135, 128), indo à (138, 129)",
         "Direção: 3"},
        {8, "test0Dk (129, 128)", "tipo 14 135, 128 6", "Na célula (135, 128), indo à (138, 129)",
         "Direção: 3"},
        {9, "test0Dk (130, 128)", "tipo 14 136, 128 6", "Na célula (136, 128), indo à (138, 129)",
         "Direção: 3"},
        {24, "test0Dk (131, 128)", "tipo 14 137, 128 6", "Na célula (137, 128), indo à (138, 129)",
         "Direção: 3"},
        {25, "test0Dk (131, 128)", "tipo 14 138, 129 7", "Chegando à célula (138, 129)", "Direção: 4"},
        {37, "test0Dk (131, 128)", "tipo 14 138, 129 7", "Parado na célula (138, 129)", "Direção: 4"},
    }};
    int tick = 0;
    for (const Expected& expected : kExpected) {
        CAPTURE(expected.tick);
        for (; tick < expected.tick; ++tick) {
            walks.Tick(tick == 0 ? std::vector<world::WorldEvent>{WalkOfTheMonster()}
                                 : std::vector<world::WorldEvent>{});
        }
        const std::vector<std::string> lines = tool.ShownLines();
        // The panel says where the character goes over its line, until it is there.
        CHECK(HasLine(lines, "Seu personagem, indo à (131, 128):") == (expected.tick < 25));
        CHECK(HasLine(lines, "Seu personagem:") == (expected.tick >= 25));
        for (const char* const line : {expected.hero, expected.monster, expected.place, expected.direction}) {
            CAPTURE(line);
            CHECK(HasWords(lines, line));
        }
    }

    // The character too, in the Inspector: its last step was to the right.
    tool.choice->ChooseObject(kHero);
    CHECK(has("Parado na célula (131, 128)"));
    CHECK(has("Direção: 3"));
}
