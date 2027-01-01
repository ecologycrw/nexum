// The orders of the player on the map tool (CA-14 of slice 9), in a shell of the authoring tools drawn by the
// GPU (MapShell.hpp and MapWithWalks.hpp), with the online client and a server of test that keeps what
// reaches it (OnlineRun.hpp): the click with the right button, the way and the cell of the order over the
// map, the target that changes, the wall, each reason why the character does not walk, with the one of the
// grid that was lost (CA-08 of slice 10), and everything that is no order. Then what the panel counts of the
// server (CA-15) and the click in a replay (CA-12).
//
// The ways are the examples of the plan, moved to the cell of the character, and each place is worked out
// here. The clicks on the window of MuClient, with the bytes that leave, are in MapSessionTest.cpp.
#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/HeroOrders.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Platform/Input.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "MapWithWalks.hpp"
#include "OnlineRun.hpp"
#include "ViewerSetup.hpp"
#include "WalkTestMap.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using map_shell::Close;
using map_shell::HasColor;
using map_shell::HasLine;
using map_shell::MapShell;
using map_shell::PixelAt;
using map_with_walks::kLorencia;
using map_with_walks::kPixels;
using map_with_walks::MapWith;
using map_with_walks::ToolWithTheMap;
using mu::assets::AttributeGridNumbers;
using mu::maptool::HeroOrders;
using mu::maptool::kGroundColor;
using mu::maptool::kHeroMarkColor;
using mu::maptool::kMarkEdgeColor;
using mu::online::ServerState;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using nexum::platform::MouseButton;
using walking_world::MiddleAt;
using walking_world::SamePoint;
using walking_world::WalkingWorld;
using walking_world::Way;
using world_events::kHero;
using world_events::kMonster;

using Directions = std::vector<int>;
using Points = std::vector<Vec2>;

// Out of the way of every walk but the ones that go to it.
constexpr world::Cell kFarMonster{128, 118};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
// The base grid of the folder 12, which is the one of the map 11 of the server, and a state of it.
constexpr AttributeGridNumbers kBase{.folder = 12, .grid = 12};
constexpr AttributeGridNumbers kState{.folder = 12, .grid = 121};
constexpr std::uint16_t kMapWithStates = 11;

// What a click with the right button says when the character does not walk.
constexpr std::string_view kDoesNotWalk = "O personagem não anda";

[[nodiscard]] Vec2 MiddleOfCell(GridCell cell) {
    return {static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F};
}

// The tool with the character in (128, 128) of its map, whose cells the client has, as MuClient gives them.
struct OrderedTool : ToolWithTheMap {
    explicit OrderedTool(std::initializer_list<walk_test_map::Area> areas = {},
                         world::Cell monster = kFarMonster)
        : ToolWithTheMap({MapWith(kLorencia, areas)}, monster) {
        GiveTheMapOfTheTool();
    }

    void GiveTheMapOfTheTool() {
        REQUIRE(tool.session.GridOfHero() != nullptr);
        walks.client.SetMapOfHero(*tool.session.GridOfHero());
        REQUIRE_FALSE(walks.client.NeedsMapOfHero());
    }

    void OrderAt(Vec2 place) { tool.Click(place, MouseButton::Right); }
    // On the middle of a cell, with this point of the map in the middle of the panel.
    void Order(GridCell cell, Vec2 middle = {128.5F, 128.5F}) {
        OrderAt(PlaceOf(MiddleOfCell(cell), middle));
    }

    // The directions of the only command that left since the last call, which starts from this cell.
    [[nodiscard]] Directions TakeWalk(GridCell from) {
        const auto orders = std::exchange(walks.server.orders, {});
        REQUIRE(orders.size() == 1);
        CHECK(world::GridCellOf(orders.front().command.Source()) == from);
        const auto directions = orders.front().command.Directions();
        return {directions.begin(), directions.end()};
    }

    // Two ticks, in which an order that was taken would have left.
    [[nodiscard]] bool NothingLeft() {
        walks.Ticks(2);
        return walks.server.orders.empty();
    }

    [[nodiscard]] const mu::rules::HeroWalk& Hero() const { return *walks.client.WalkOfHero(); }

    // The way that the tool shows now, by orders of the test over the same session.
    [[nodiscard]] Points WayNow() {
        HeroOrders orders(&walks.client, tool.session);
        tool.Frame();
        orders.Follow(tool.view.Size());
        return {orders.Way().begin(), orders.Way().end()};
    }

    [[nodiscard]] bool Shows(std::string_view line) { return HasLine(tool.ShownLines(), line); }
    [[nodiscard]] bool SaysNothing() {
        const std::string shown = tool.ShownText();
        return shown.find(kDoesNotWalk) == std::string::npos && shown.find("O servidor") == std::string::npos;
    }
};

// How many of the four arms of the cross of a target are at a place, each looked at 5 pixels away along both
// axes: a way that comes by a corner has the color of one of them.
[[nodiscard]] int ArmsAt(const Image& picture, Vec2 place) {
    int arms = 0;
    for (const Vec2 away : {Vec2{5.0F, 5.0F}, Vec2{5.0F, -5.0F}, Vec2{-5.0F, 5.0F}, Vec2{-5.0F, -5.0F}}) {
        arms += Close(PixelAt(picture, place + away), kHeroMarkColor) ? 1 : 0;
    }
    return arms;
}

[[nodiscard]] bool SamePoints(const Points& some, const Points& others) {
    if (some.size() != others.size()) {
        return false;
    }
    for (std::size_t index = 0; index < some.size(); ++index) {
        if (!SamePoint(some[index], others[index])) {
            return false;
        }
    }
    return true;
}

// The example of the plan with three steps to the right and one by the corner.
constexpr GridCell kNearTarget{.x = 132, .y = 129};
[[nodiscard]] Way WayOfTheOrder() {
    return {.cells = {{.x = 128, .y = 128},
                      {.x = 129, .y = 128},
                      {.x = 130, .y = 128},
                      {.x = 131, .y = 128},
                      kNearTarget},
            .directions = {3, 3, 3, 4}};
}

// The server walks the character through all that it asked for.
[[nodiscard]] world::ObjectStartedWalking Answer(world::Cell from, world::Cell to) {
    return {.id = kHero, .source = from, .target = to, .rotation = 1};
}

} // namespace

TEST_CASE("[0009-CA-14] a click with the right button has the character walk to the cell, and the map shows "
          "the way that it still has and a cross on the cell, until it is there") {
    OrderedTool shown;
    CHECK(shown.WayNow().empty());
    shown.Order(kNearTarget);
    // It leaves in the next tick, and the cell shows at once.
    CHECK(shown.walks.server.orders.empty());
    CHECK(shown.Hero().Target() == kNearTarget);
    CHECK(ArmsAt(shown.tool.Picture(), shown.PlaceOf(MiddleOfCell(kNearTarget))) == 4);
    shown.walks.Tick();
    CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions{3, 3, 3, 4});

    // In the second step, between the cells (129, 128) and (130, 128).
    shown.walks.Tick({Answer({128, 128}, {132, 129})});
    shown.walks.Ticks(10);
    const Way way = WayOfTheOrder();
    const Vec2 hero = MiddleAt(way, 12, 0.5F);
    const Image picture = shown.PictureAt(0.5F);
    const auto placeOf = [&](Vec2 point) { return shown.PlaceOf(point, hero); };
    CHECK(SamePoints(shown.WayNow(), {hero, {130.5F, 128.5F}, {131.5F, 128.5F}, {132.5F, 129.5F}}));
    // Beyond the short line of the mark, which is turned to the same side.
    CHECK(HasColor(picture, placeOf({131.3F, 128.5F}), kHeroMarkColor));
    CHECK(HasColor(picture, placeOf({132.0F, 129.0F}), kHeroMarkColor));
    // The dark edge at both sides of the line, 2 pixels wide, and the ground beside it.
    CHECK(HasColor(picture, placeOf({131.3F, 128.5F}) + Vec2{0.0F, 2.0F}, kMarkEdgeColor));
    CHECK(HasColor(picture, placeOf({131.3F, 128.5F}) - Vec2{0.0F, 2.0F}, kMarkEdgeColor));
    CHECK(Close(PixelAt(picture, placeOf({131.3F, 128.5F}) + Vec2{0.0F, 5.0F}), kGroundColor));
    // Nothing is where it already walked, and the cross is on the cell of the order.
    CHECK_FALSE(HasColor(picture, placeOf({128.6F, 128.5F}), kHeroMarkColor));
    CHECK(ArmsAt(picture, placeOf(MiddleOfCell(kNearTarget))) == 4);
    CHECK_FALSE(
        Close(PixelAt(picture, placeOf(MiddleOfCell(kNearTarget)) + Vec2{6.0F, 0.0F}), kHeroMarkColor));

    // The mark is over the line that starts in it.
    CHECK(Close(PixelAt(picture, placeOf(hero)), kMarkEdgeColor));

    // The view goes on with the character, and nothing is chosen.
    CHECK(shown.tool.session.FollowsHero());
    CHECK_FALSE(shown.tool.shell->Choice().Current().has_value());

    // In the last step, from the tick 25 on, the cell of the character is already the one of the order.
    shown.walks.Ticks(14);
    REQUIRE(shown.Hero().Walk().Cell() == kNearTarget);
    const Vec2 last = MiddleAt(way, 26, 0.5F);
    CHECK(SamePoints(shown.WayNow(), {last, {132.5F, 129.5F}}));
    CHECK(ArmsAt(shown.PictureAt(0.5F), shown.PlaceOf(MiddleOfCell(kNearTarget), last)) >= 2);

    // There, neither the way nor the cross stay.
    shown.walks.Ticks(16);
    CHECK(shown.Hero().Walk().Cell() == kNearTarget);
    CHECK_FALSE(shown.Hero().Walk().IsWalking());
    CHECK(shown.WayNow().empty());
    const Image after = shown.PictureAt(0.5F);
    CHECK(ArmsAt(after, shown.PlaceOf({128.5F, 128.5F})) == 0);
    CHECK(shown.walks.server.orders.empty());
    CHECK(shown.SaysNothing());
}

TEST_CASE("[0009-CA-14] a new click in the middle of the way changes the cell where the character goes, from "
          "the cell where it is") {
    OrderedTool shown;
    shown.Order(kNearTarget);
    shown.walks.Tick();
    REQUIRE(shown.TakeWalk({.x = 128, .y = 128}) == Directions{3, 3, 3, 4});
    // In the second half of the second step, where the new order goes at once.
    shown.walks.Ticks(12);
    shown.tool.alpha = 0.5F;
    shown.tool.Frame();
    const Vec2 hero = MiddleAt(WayOfTheOrder(), 13, 0.5F);
    constexpr GridCell kOther{.x = 130, .y = 132};
    shown.Order(kOther, hero);
    const Image clicked = shown.tool.Picture();
    CHECK(ArmsAt(clicked, shown.PlaceOf(MiddleOfCell(kOther), hero)) == 4);
    CHECK(ArmsAt(clicked, shown.PlaceOf(MiddleOfCell(kNearTarget), hero)) <= 1);
    shown.walks.Tick();
    CHECK(shown.TakeWalk({.x = 130, .y = 128}) == Directions{5, 5, 5, 5});
    // The step that already began ends first, and the old way is gone.
    const Points now = shown.WayNow();
    REQUIRE(now.size() == 6);
    CHECK(SamePoint(now[1], {130.5F, 128.5F}));
    CHECK(SamePoint(now[2], {130.5F, 129.5F}));
    CHECK(SamePoint(now[5], {130.5F, 132.5F}));
    const Vec2 later = MiddleAt(WayOfTheOrder(), 14, 0.5F);
    const Image picture = shown.PictureAt(0.5F);
    CHECK(HasColor(picture, shown.PlaceOf({130.5F, 131.0F}, later), kHeroMarkColor));
    CHECK_FALSE(HasColor(picture, shown.PlaceOf({132.0F, 129.0F}, later), kHeroMarkColor));
    shown.walks.Ticks(60);
    CHECK(shown.Hero().Walk().Cell() == kOther);
}

TEST_CASE("[0009-CA-14] a click on a wall has the character walk to the cell nearest to it, and one behind a "
          "wall, around it") {
    SUBCASE("on the middle of a block") {
        OrderedTool shown({{.left = 132, .right = 134, .top = 127, .bottom = 129}});
        constexpr GridCell kWall{.x = 133, .y = 128};
        shown.Order(kWall);
        shown.walks.Tick();
        CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions{3, 3, 3});
        // The way ends beside the wall, and the cross is on the cell of the click.
        const Points way = shown.WayNow();
        REQUIRE_FALSE(way.empty());
        CHECK(way.back() == Vec2{131.5F, 128.5F});
        const Vec2 hero =
            MiddleAt({.cells = {{.x = 128, .y = 128}, {.x = 129, .y = 128}}, .directions = {3}}, 1, 0.0F);
        CHECK(ArmsAt(shown.PictureAt(0.0F), shown.PlaceOf(MiddleOfCell(kWall), hero)) == 4);
        shown.walks.Tick({Answer({128, 128}, {131, 128})});
        shown.walks.Ticks(40);
        CHECK(shown.Hero().Walk().Cell() == GridCell{.x = 131, .y = 128});
        CHECK_FALSE(shown.Hero().Target().has_value());
        CHECK(shown.walks.server.orders.empty());
        const Vec2 stands{131.5F, 128.5F};
        CHECK(ArmsAt(shown.PictureAt(0.0F), shown.PlaceOf(MiddleOfCell(kWall), stands)) == 0);
        CHECK(shown.SaysNothing());
    }
    SUBCASE("behind one") {
        OrderedTool shown({{.left = 130, .right = 130, .top = 126, .bottom = 130}});
        shown.Order({.x = 132, .y = 128});
        shown.walks.Tick();
        CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions{1, 2, 2, 4, 5, 4});
        CHECK(SamePoints(shown.WayNow(), {{128.5F, 128.5F},
                                          {128.5F, 127.5F},
                                          {129.5F, 126.5F},
                                          {130.5F, 125.5F},
                                          {131.5F, 126.5F},
                                          {131.5F, 127.5F},
                                          {132.5F, 128.5F}}));
    }
}

TEST_CASE("[0009-CA-14] the way of a far click has the part that was not asked for yet, also while the "
          "character waits for the server") {
    OrderedTool shown;
    constexpr GridCell kFar{.x = 145, .y = 128};
    shown.Order(kFar);
    shown.walks.Tick();
    CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions(13, 3));
    Points way = shown.WayNow();
    REQUIRE(way.size() == 18);
    CHECK(way.back() == Vec2{145.5F, 128.5F});
    CHECK(HasColor(shown.PictureAt(0.0F), shown.PlaceOf({143.0F, 128.5F}), kHeroMarkColor));

    // The first request ends in the tick 109, and nobody answered it.
    shown.walks.Ticks(119);
    REQUIRE(shown.Hero().Walk().Cell() == GridCell{.x = 141, .y = 128});
    REQUIRE_FALSE(shown.Hero().Walk().IsWalking());
    CHECK(shown.walks.server.orders.empty());
    CHECK(shown.WayNow() ==
          Points{{141.5F, 128.5F}, {142.5F, 128.5F}, {143.5F, 128.5F}, {144.5F, 128.5F}, {145.5F, 128.5F}});
    const Image waits = shown.PictureAt(0.0F);
    CHECK(HasColor(waits, shown.PlaceOf({144.0F, 128.5F}, {141.5F, 128.5F}), kHeroMarkColor));
    CHECK(ArmsAt(waits, shown.PlaceOf(MiddleOfCell(kFar), {141.5F, 128.5F})) == 4);

    // The answer brings the rest, once the server had the time to be on the last of the 13 steps: 100 ticks.
    shown.walks.Tick({Answer({128, 128}, {141, 128})});
    shown.walks.Ticks(99);
    CHECK(shown.walks.server.orders.empty());
    CHECK(shown.WayNow().size() == 5);
    shown.walks.Tick();
    CHECK(shown.TakeWalk({.x = 141, .y = 128}) == Directions(4, 3));
}

TEST_CASE("[0009-CA-14] a click on the mark of somebody goes to their cell, and the character stops beside "
          "it, but its own mark is no target") {
    SUBCASE("on the mark of a monster, out of its cell") {
        OrderedTool shown({}, {133, 128});
        const Vec2 mark = shown.PlaceOf({133.5F, 128.5F});
        // The mark goes 9 pixels from its middle, and the cell, 8.
        shown.OrderAt(mark + Vec2{8.5F, 0.0F});
        CHECK(shown.Hero().Target() == GridCell{.x = 133, .y = 128});
        shown.walks.Tick();
        CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions{2, 3, 3, 3});
        shown.walks.Tick({Answer({128, 128}, {132, 127})});
        shown.walks.Ticks(60);
        CHECK(shown.Hero().Walk().Cell() == GridCell{.x = 132, .y = 127});
        CHECK(shown.walks.server.orders.empty());
        CHECK_FALSE(shown.tool.choice->Object().has_value());
    }
    SUBCASE("on its own mark, over the next cell") {
        OrderedTool shown;
        shown.OrderAt(shown.PlaceOf({128.5F, 128.5F}) + Vec2{9.0F, 0.0F});
        CHECK(shown.Hero().Target() == GridCell{.x = 129, .y = 128});
        shown.walks.Tick();
        CHECK(shown.TakeWalk({.x = 128, .y = 128}) == Directions{3});
    }
    SUBCASE("on its own cell") {
        OrderedTool shown;
        shown.Order({.x = 128, .y = 128});
        CHECK(shown.NothingLeft());
        CHECK_FALSE(shown.Hero().Target().has_value());
        CHECK(shown.SaysNothing());
    }
}

TEST_CASE("[0009-CA-14] a click that starts in a cell and ends in the next one goes to the one where the "
          "button goes up") {
    OrderedTool shown;
    // The edge between the cells (132, 131) and (133, 131).
    const Vec2 edge = shown.PlaceOf({133.0F, 131.5F});
    shown.tool.Drag(edge - Vec2{2.0F, 0.0F}, edge + Vec2{1.0F, 0.0F}, MouseButton::Right);
    CHECK(shown.Hero().Target() == GridCell{.x = 133, .y = 131});
}

TEST_CASE("[0009-CA-14] only a click with the right button on a cell is an order, and it neither chooses nor "
          "moves the map") {
    OrderedTool shown;
    MapShell& tool = shown.tool;
    const Vec2 place = shown.PlaceOf({132.5F, 131.5F});
    const Vec2 away = place + Vec2{40.0F, 24.0F};
    const Vec2 inspector{800.0F, 300.0F};
    const Vec2 corner = tool.view.PlaceOf({0.0F, 0.0F});
    using nexum::platform::EventKind;
    SUBCASE("a drag with the right button") {
        tool.Drag(place, away, MouseButton::Right);
    }
    SUBCASE("a drag there and back") {
        tool.PointAt(place);
        tool.Press(place, MouseButton::Right);
        tool.PointAt(away);
        tool.PointAt(place);
        tool.LetGo(place, MouseButton::Right);
    }
    SUBCASE("a drag that ends in the same frame") {
        tool.PointAt(place);
        tool.Press(place, MouseButton::Right);
        static_cast<void>(tool.shell->OnEvent(viewer_shell::PointerAt(away)));
        tool.LetGo(away, MouseButton::Right);
        tool.Frames(2);
    }
    SUBCASE("a press on the map that ends on another panel") {
        tool.Drag(place, inspector, MouseButton::Right);
    }
    SUBCASE("a press on another panel that ends on the map") {
        tool.Drag(inspector, place, MouseButton::Right);
    }
    SUBCASE("a click on another panel") {
        tool.Click(inspector, MouseButton::Right);
    }
    SUBCASE("a click with the middle button") {
        tool.Click(place, MouseButton::Middle);
    }
    SUBCASE("a click with the right button while the left one is held") {
        tool.PointAt(place);
        tool.Press(place);
        tool.Press(place, MouseButton::Right);
        tool.LetGo(place, MouseButton::Right);
        CHECK_FALSE(shown.Hero().Target().has_value());
    }
    CHECK_FALSE(shown.Hero().Target().has_value());
    CHECK(shown.NothingLeft());
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    CHECK(tool.session.FollowsHero());
    CHECK(tool.view.PlaceOf({0.0F, 0.0F}) == corner);
    CHECK(shown.SaysNothing());

    // At the same place, a click with the right button alone is an order, so what was missing was the click.
    tool.LetGo(place);
    tool.Click(place, MouseButton::Right);
    CHECK(shown.Hero().Target() == GridCell{.x = 132, .y = 131});
    CHECK_FALSE(shown.NothingLeft());
}

TEST_CASE("[0009-CA-14] the left button and the wheel go on as before, and give no order") {
    OrderedTool shown;
    MapShell& tool = shown.tool;
    const Vec2 place = shown.PlaceOf({132.5F, 131.5F});
    // A click chooses the cell, also right after one with the right button that was a drag.
    tool.Drag(place, place + Vec2{40.0F, 0.0F}, MouseButton::Right);
    tool.Click(place);
    const auto cell = tool.choice->Cell(tool.opening.Asked());
    REQUIRE(cell.has_value());
    CHECK(cell->cell == GridCell{.x = 132, .y = 131});
    CHECK(tool.session.FollowsHero());
    tool.TurnWheel(place, 1.0F);
    CHECK(tool.view.PixelsPerCell() == 20.0F);
    // A drag moves the map as much as the pointer, and stops the following.
    const Vec2 corner = tool.view.PlaceOf({0.0F, 0.0F});
    tool.Drag(place, place + Vec2{40.0F, 24.0F});
    CHECK(tool.view.PlaceOf({0.0F, 0.0F}) == corner + Vec2{40.0F, 24.0F});
    CHECK_FALSE(tool.session.FollowsHero());
    // While the right button is held, the left one does nothing, and the click is the one of the right.
    const Vec2 hero = tool.view.PlaceOf({128.5F, 128.5F});
    const Vec2 beside = hero + Vec2{60.0F, 0.0F};
    tool.PointAt(beside);
    tool.Press(beside, MouseButton::Right);
    tool.Press(beside);
    tool.LetGo(beside);
    const auto stillChosen = [&] {
        const auto chosen = tool.choice->Cell(tool.opening.Asked());
        return chosen.has_value() && chosen->cell == cell->cell;
    };
    CHECK(stillChosen());
    CHECK_FALSE(shown.Hero().Target().has_value());
    CHECK(shown.walks.server.orders.empty());
    tool.LetGo(beside, MouseButton::Right);
    CHECK(shown.Hero().Target() == GridCell{.x = 131, .y = 128});
    CHECK(stillChosen());
}

TEST_CASE("[0009-CA-14] a click beside the map is no order, and changes nothing of the one before") {
    OrderedTool shown;
    MapShell& tool = shown.tool;
    tool.view.SetPixelsPerCell(0.0F);
    tool.Frame();
    // The whole map is a square in the middle of the panel, with some room at its sides.
    const mu::maptool::ScreenArea area = tool.view.Area();
    REQUIRE(area.size.x > area.size.y + 40.0F);
    const Vec2 beside = area.corner + Vec2{10.0F, area.size.y / 2.0F};
    shown.OrderAt(beside);
    CHECK(shown.NothingLeft());
    CHECK(shown.SaysNothing());
}

TEST_CASE("[0009-CA-14] without a session, the click says that there is none, and nothing says it before") {
    MapShell tool({MapWith(kLorencia)});
    tool.Open(kLorencia);
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);
    const Vec2 middle = map_shell::MiddleOf(tool.view.Area());
    tool.Click(middle);
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);
    tool.Click(middle, MouseButton::Right);
    CHECK(HasLine(tool.ShownLines(), "O personagem não anda: não há uma sessão."));
}

TEST_CASE("[0009-CA-14] before the character enters the world, the click says so, until it enters") {
    WalkingWorld walks;
    walks.server.state = ServerState::Connecting;
    MapShell tool({MapWith(kLorencia)}, {}, map_shell::kStoreRoom, map_shell::kTarget, &walks.client);
    tool.Open(kLorencia);
    tool.Click(map_shell::MiddleOf(tool.view.Area()), MouseButton::Right);
    CHECK(HasLine(tool.ShownLines(), "O personagem não anda: ele ainda não entrou no mundo."));
    walks.server.state = ServerState::InWorld;
    map_with_walks::Enter(walks);
    tool.WaitForTheSession();
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);
    CHECK(walks.server.orders.empty());
}

TEST_CASE("[0009-CA-14] without the grid of the map of the character, the click says that it is missing") {
    ToolWithTheMap shown(std::vector<map_test_cache::CacheFile>{});
    const auto says = [&shown] {
        return HasLine(shown.tool.ShownLines(), "O personagem não anda: falta a grade do mapa dele.");
    };
    CHECK_FALSE(says());
    shown.tool.Click(shown.PlaceOf({132.5F, 128.5F}), MouseButton::Right);
    CHECK(says());
    shown.walks.Ticks(2);
    CHECK(shown.walks.server.orders.empty());
}

TEST_CASE(
    "[0010-CA-08] when the map of the character is read again and refused, the click says that its grid is "
    "missing, and not that the map is in another state") {
    ToolWithTheMap shown({MapWith(kLorencia), MapWith(kSecond)}, kFarMonster);
    MapShell& tool = shown.tool;
    shown.walks.client.SetMapOfHero(*tool.session.GridOfHero());
    const auto putInTheCache = [&tool](map_test_cache::CacheFile file, std::int32_t priority) {
        REQUIRE(tool.cache.vfs
                    .Mount(std::make_unique<viewer_setup::MemorySource>(
                               std::vector<map_test_cache::CacheFile>{std::move(file)},
                               std::chrono::milliseconds{0}),
                           priority)
                    .has_value());
    };
    // While the tool shows another map, and no worker reads, the cache is made again, and the map of the
    // character is cut.
    tool.Open(kSecond);
    map_test_cache::CacheFile cut = MapWith(kLorencia);
    cut.bytes.pop_back();
    putInTheCache(std::move(cut), 1);
    tool.session.SetFollowsHero(true);
    tool.WaitForTheMap();
    REQUIRE(tool.opening.Asked().state == mu::maptool::AskedMapState::Refused);
    REQUIRE(tool.ShownText().find("Falta a grade do mapa do personagem (World1, grade 1): the map ") !=
            std::string::npos);
    // The client keeps the grid that it got before, so only the tool can refuse the click.
    REQUIRE(shown.walks.client.CheckOrder() == mu::online::OrderOutcome::Taken);
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);

    const Vec2 place = shown.PlaceOf({132.5F, 128.5F});
    tool.Click(place, MouseButton::Right);
    CHECK(HasLine(tool.ShownLines(), "O personagem não anda: falta a grade do mapa dele."));
    CHECK(tool.ShownText().find("outro estado") == std::string::npos);
    shown.walks.Ticks(2);
    CHECK(shown.walks.server.orders.empty());

    // With the map whole again, the reason is gone, and the same click has it walk.
    putInTheCache(MapWith(kLorencia), 2);
    tool.Open(kLorencia);
    REQUIRE(tool.session.GridOfHero() != nullptr);
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);
    tool.Click(shown.PlaceOf({132.5F, 128.5F}), MouseButton::Right);
    shown.walks.Tick();
    CHECK(shown.walks.server.orders.size() == 1);
}

TEST_CASE("[0009-CA-14] the panel says why the character of a session that is over, or of a replay, does not "
          "walk with a click, and nothing leaves") {
    OrderedTool shown;
    std::string_view reason = "O personagem não anda: a sessão terminou.";
    SUBCASE("after the session falls") {
        shown.walks.server.state = ServerState::Failed;
    }
    SUBCASE("after the session ends") {
        shown.walks.server.state = ServerState::Ended;
    }
    SUBCASE("in a replay") {
        shown.walks.server.takesOrders = false;
        reason = "O personagem não anda com o clique num replay: ele repete a gravação.";
    }
    CHECK(shown.SaysNothing());
    shown.Order(kNearTarget);
    CHECK(shown.Shows(reason));
    CHECK_FALSE(shown.Hero().Target().has_value());
    CHECK(shown.NothingLeft());
    CHECK(ArmsAt(shown.PictureAt(0.0F), shown.PlaceOf(MiddleOfCell(kNearTarget))) == 0);
}

TEST_CASE("[0009-CA-14] on a map that is not the one of the character, the click says so, until its map is "
          "back") {
    ToolWithTheMap shown({MapWith(kLorencia), MapWith(kSecond)}, kFarMonster);
    MapShell& tool = shown.tool;
    shown.walks.client.SetMapOfHero(*tool.session.GridOfHero());
    const auto says = [&tool] {
        return HasLine(tool.ShownLines(), "O personagem não anda: o mapa aberto não é o dele.");
    };
    tool.Open(kSecond);
    CHECK_FALSE(says());
    const Vec2 middle = map_shell::MiddleOf(tool.view.Area());
    tool.Click(middle, MouseButton::Right);
    CHECK(says());
    shown.walks.Ticks(2);
    CHECK(shown.walks.server.orders.empty());

    // Its map is back, and to open the other one again says nothing before another click.
    tool.session.SetFollowsHero(true);
    tool.WaitForTheMap();
    CHECK_FALSE(says());
    tool.Open(kSecond);
    CHECK_FALSE(says());
    tool.Click(middle, MouseButton::Right);
    CHECK(says());
    // An order of before goes on, but its way is not drawn over another map.
    REQUIRE(shown.walks.client.OrderWalk({.x = 160, .y = 128}) == mu::online::OrderOutcome::Taken);
    shown.walks.Tick();
    REQUIRE(shown.walks.server.orders.size() == 1);
    tool.view.CenterOn(GridCell{.x = 134, .y = 128});
    tool.view.SetPixelsPerCell(kPixels);
    tool.Frame();
    CHECK_FALSE(HasColor(tool.Picture(), tool.view.PlaceOf({134.0F, 128.5F}), kHeroMarkColor));
}

TEST_CASE("[0009-CA-14] on a state of the map of the character, whose cells are others, the click says so") {
    WalkingWorld walks;
    MapShell tool({MapWith(kBase), MapWith(kState)}, {}, map_shell::kStoreRoom, map_shell::kTarget,
                  &walks.client);
    world::HeroLoaded hero = world_events::Hero();
    hero.map = kMapWithStates;
    hero.position = map_with_walks::kHeroCell;
    walks.Tick({hero, world_events::Player(kHero, "test0Dk", hero.position)});
    tool.WaitForTheSession();
    REQUIRE(tool.session.GridOfHero() != nullptr);
    walks.client.SetMapOfHero(*tool.session.GridOfHero());
    tool.Open(kState);
    REQUIRE(tool.session.ShowsObjects());
    const Vec2 place = tool.view.PlaceOf({132.5F, 128.5F});
    tool.Click(place, MouseButton::Right);
    CHECK(HasLine(tool.ShownLines(), "O personagem não anda: o mapa aberto é outro estado do mapa dele."));
    walks.Ticks(2);
    CHECK(walks.server.orders.empty());
    // On the base grid, it walks, and the reason is gone.
    tool.Open(kBase);
    CHECK(tool.ShownText().find(kDoesNotWalk) == std::string::npos);
    tool.Click(tool.view.PlaceOf({132.5F, 128.5F}), MouseButton::Right);
    walks.Tick();
    CHECK(walks.server.orders.size() == 1);
}

TEST_CASE("[0009-CA-15] the panel of the map counts the corrections of the character and the orders to walk "
          "without an answer, when there are any") {
    OrderedTool shown;
    // The one of another object is not of the character.
    shown.walks.Tick({world::PositionCorrected{.id = kMonster, .position = {128, 119}}});
    CHECK(shown.SaysNothing());
    shown.Order(kNearTarget);
    shown.walks.Ticks(12);
    shown.walks.Tick({world::PositionCorrected{.id = kHero, .position = {126, 128}}});
    CHECK(shown.Shows("O servidor corrigiu a posição do personagem 1 vez."));
    CHECK(shown.WayNow().empty());
    CHECK_FALSE(shown.Hero().Target().has_value());
    // While it stands too, where no request ends with it.
    shown.walks.Tick({world::PositionCorrected{.id = kHero, .position = {128, 128}}});
    CHECK(shown.Shows("O servidor corrigiu a posição do personagem 2 vezes."));
    CHECK_FALSE(shown.tool.ShownText().find("não respondeu") != std::string::npos);

    // Nobody answers for 10 seconds, 250 ticks.
    const auto orderWithoutAnswer = [&shown] {
        REQUIRE(shown.walks.client.OrderWalk({.x = 130, .y = 128}) == mu::online::OrderOutcome::Taken);
        shown.walks.Ticks(250);
        CHECK(shown.Hero().Walk().Cell() == GridCell{.x = 130, .y = 128});
        shown.walks.Tick();
        CHECK(shown.Hero().Walk().Cell() == GridCell{.x = 128, .y = 128});
    };
    orderWithoutAnswer();
    CHECK(shown.Shows("O servidor não respondeu a 1 pedido de andar."));
    orderWithoutAnswer();
    CHECK(shown.Shows("O servidor não respondeu a 2 pedidos de andar."));
    CHECK(shown.Shows("O servidor corrigiu a posição do personagem 2 vezes."));
}

TEST_CASE(
    "[0009-CA-12] in a replay, the map shows the way of the last request without a cross, and the click "
    "changes nothing of it") {
    OrderedTool shown;
    shown.walks.server.takesOrders = false;
    const std::vector<GridCell> cells = WayOfTheOrder().cells;
    shown.walks.server.toRepeat = {map_shell::Require(world::WalkCommand::Through(cells))};
    shown.walks.Ticks(12);
    const Vec2 hero = MiddleAt(WayOfTheOrder(), 12, 0.0F);
    const Points way{hero, {130.5F, 128.5F}, {131.5F, 128.5F}, {132.5F, 129.5F}};
    CHECK(SamePoints(shown.WayNow(), way));
    shown.Order({.x = 128, .y = 133}, hero);
    CHECK(shown.Shows("O personagem não anda com o clique num replay: ele repete a gravação."));
    CHECK(SamePoints(shown.WayNow(), way));
    const Image picture = shown.PictureAt(0.0F);
    CHECK(HasColor(picture, shown.PlaceOf({131.3F, 128.5F}, hero), kHeroMarkColor));
    CHECK(ArmsAt(picture, shown.PlaceOf({132.5F, 129.5F}, hero)) <= 1);
    CHECK(ArmsAt(picture, shown.PlaceOf({128.5F, 133.5F}, hero)) == 0);
    shown.walks.Ticks(30);
    CHECK(shown.Hero().Walk().Cell() == kNearTarget);
    CHECK(shown.walks.server.orders.empty());
}

// The cells of a recording come from outside (INV-12). It serves CA-12 of slice 9, whose proof is the case
// before this one and the ones of the replay.
TEST_CASE("a way with a cell that the open map does not have is not drawn") {
    WalkingWorld walks;
    MapShell tool(
        {map_test_cache::GridFile(kLorencia, 131, 131, std::vector<std::uint8_t>(std::size_t{131} * 131))},
        {}, map_shell::kStoreRoom, map_shell::kTarget, &walks.client);
    map_with_walks::Enter(walks);
    tool.WaitForTheSession();
    HeroOrders orders(&walks.client, tool.session);
    const auto wayAfter = [&](std::vector<GridCell> cells) {
        walks.server.toRepeat = {map_shell::Require(world::WalkCommand::Through(cells))};
        walks.Tick();
        tool.Frame();
        orders.Follow(tool.view.Size());
        return orders.Way().size();
    };
    // Beyond the short line of the mark, which is still in its first step, and before the end of both ways.
    const auto isDrawn = [&tool] {
        return HasColor(tool.Picture(), tool.view.PlaceOf({130.2F, 128.5F}), kHeroMarkColor);
    };
    CHECK_FALSE(isDrawn());
    CHECK(wayAfter({{.x = 128, .y = 128}, {.x = 129, .y = 128}, {.x = 130, .y = 128}}) == 3);
    CHECK(isDrawn());
    // The column 131 is already outside.
    CHECK(wayAfter(
              {{.x = 128, .y = 128}, {.x = 129, .y = 128}, {.x = 130, .y = 128}, {.x = 131, .y = 128}}) == 0);
    CHECK_FALSE(isDrawn());
}
