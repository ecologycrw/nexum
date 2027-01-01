// The mouse over the ground in 3D of the map tool (CA-21 of slice 10), in the tools whole (GroundTool.hpp),
// with a fake mouse: the cell under the pointer, on level ground and on a slope, the choice, the order to
// walk, the way, the cell of the order and the marks of the character and of the others, each compared with
// the same one of the map seen from above, or with a camera worked out apart (CameraOfThePlan.hpp). Then
// everything that is no click, and who has no mark. Where each thing is on the screen, without ImGui, is in
// GroundPictureTest.cpp, and the click on the window of MuClient, with its bytes, in MapSessionTest.cpp.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "CameraOfThePlan.hpp"
#include "GroundTool.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "OnlineRun.hpp"

namespace {

using namespace ground_tool;
using map_shell::HasColor;
using map_shell::PixelAt;
using mu::maptool::kHeroMarkColor;
using mu::maptool::kMarkRingColor;
using mu::maptool::kPointedCellColor;
using mu::online::ServerState;
using nexum::gridrpg::GridCell;
using viewer_shell::Shows;
using world_events::kHero;
using world_events::kMonster;

constexpr std::string_view kHint = "Arraste para andar pelo mapa. A roda aproxima e afasta.";
constexpr std::string_view kDoesNotWalk = "O personagem não anda";
constexpr mu::world::ObjectId kOther{0x0201};

[[nodiscard]] Vec2 MiddleOf(GridCell cell) {
    return {static_cast<float>(cell.x) + 0.5F, static_cast<float>(cell.y) + 0.5F};
}

// The camera of the plan over the point of the map where the tool looks at, in cells.
[[nodiscard]] camera_of_the_plan::Camera CameraOver(const Tool& tool, Vec2 point) {
    return {.target = DVec3{point.x * 100.0, point.y * 100.0, tool.HeightAt(point)}, .area = tool.Area()};
}

// Where somebody who stands at a point of the map is on the screen, with the camera over another point.
[[nodiscard]] Vec2 PlaceOf(const Tool& tool, Vec2 point, Vec2 over) {
    const auto place = camera_of_the_plan::PlaceOf(
        CameraOver(tool, over), DVec3{point.x * 100.0, point.y * 100.0, tool.HeightAt(point)});
    REQUIRE(place.has_value());
    return *place;
}

// The places of the vertices of this color in the last frame, between the panels of the two sides: the panel
// "Em volta" has marks too, beside the names.
[[nodiscard]] std::vector<Vec2> VerticesOf(const Tool& tool, Rgba8 color) {
    std::vector<Vec2> places;
    for (const auto& vertex : tool.tools->Overlay().Vertices()) {
        if (vertex.color == color && vertex.position.x > 262.0F && vertex.position.x < 972.0F) {
            places.push_back(vertex.position);
        }
    }
    return places;
}

[[nodiscard]] float Away(Vec2 one, Vec2 other) {
    return std::sqrt(((one.x - other.x) * (one.x - other.x)) + ((one.y - other.y) * (one.y - other.y)));
}

// The middle of the mark at a place: the one of the corners of its light ring, which is around it. Nothing
// without a mark there.
[[nodiscard]] std::optional<Vec2> MarkAt(const Tool& tool, Vec2 place) {
    Vec2 sum;
    float count = 0.0F;
    for (const Vec2 corner : VerticesOf(tool, kMarkRingColor)) {
        if (Away(corner, place) < 11.0F) {
            sum += corner;
            count += 1.0F;
        }
    }
    return count > 0.0F ? std::optional(sum / count) : std::nullopt;
}

[[nodiscard]] bool HasMarkAt(const Tool& tool, Vec2 place) {
    const std::optional<Vec2> mark = MarkAt(tool, place);
    return mark && Away(*mark, place) < 0.1F;
}

// The cell of the choice, when it is one of the open map.
[[nodiscard]] std::optional<std::uint64_t> Chosen(Tool& tool) {
    const auto chosen = tool.tools->Shell().Choice().Current();
    return chosen ? std::optional(chosen->value) : std::nullopt;
}

// A map whose ground is not level, with attributes of its own in some cells: a cell without passage in the
// safe zone, one of water and a wall.
constexpr GridCell kWithTwoAttributes{.x = 131, .y = 130};
constexpr GridCell kWithWater{.x = 126, .y = 127};
[[nodiscard]] MapOfCache MapWithAttributes() {
    MapOfCache map = HillyMap(1, ground_of_tests::kMapSize);
    map.attributes[map.size.PlaceOf(kWithTwoAttributes)] = mu::world::kSafeZone | mu::world::kNoPassage;
    map.attributes[map.size.PlaceOf(kWithWater)] = mu::world::kWater;
    return map;
}

[[nodiscard]] std::vector<CacheFile> LargeMapWithAttributes() {
    return CacheOf({FilesOf(MapWithAttributes())}, {1});
}

// The tool with the character in (128, 128) of its map and the monster in (130, 130), once the ground and the
// map from above are there, and with the cells of the map in the client, as MuClient gives them.
struct ToolWithSession {
    WalkingWorld walks;
    Tool tool;
    // The place of the ground, before any line that the panel says above it.
    ClipRect ground;

    explicit ToolWithSession(std::vector<CacheFile> files = LargeMapWithAttributes())
        : tool(std::move(files), &walks) {
        ground_tool::Enter(walks);
        tool.WaitForTheGround();
        REQUIRE(tool.tools->ShowsGround());
        tool.FramesUntil([this] { return tool.tools->GridOfHero() != nullptr; });
        walks.GiveTheMap(*tool.tools->GridOfHero());
        walks.Tick({mu::world::PositionCorrected{.id = kMonster, .position = {130, 130}}});
        tool.Frame();
        ground = tool.Area();
    }

    void Show(std::string_view panel) {
        tool.tools->Shell().BringToFront(panel);
        tool.Frames(3);
        REQUIRE(tool.tools->Shell().IsPanelSeen(panel));
    }

    void RightClick(Vec2 place) { tool.Click(place, MouseButton::Right); }

    // Where the character is, and with it the camera that follows it.
    [[nodiscard]] Vec2 Hero() const { return PlaceOfHero(walks, tool.alpha); }
    [[nodiscard]] Vec2 PlaceOnGround(Vec2 point) const { return PlaceOf(tool, point, Hero()); }
    // The same on the map from above, with the character in the middle at 16 pixels for each cell. Its panel
    // has no button over the map, so the map starts higher than the ground.
    [[nodiscard]] Vec2 PlaceFromAbove(Vec2 point) const {
        const float higher = ImGui::GetFrameHeightWithSpacing();
        const Vec2 middle{static_cast<float>(ground.x) + (static_cast<float>(ground.width) / 2.0F),
                          static_cast<float>(ground.y) +
                              ((static_cast<float>(ground.height) - higher) / 2.0F)};
        return middle + Vec2{(point.x - Hero().x) * 16.0F, (Hero().y - point.y) * 16.0F};
    }

    [[nodiscard]] std::optional<GridCell> Target() const { return walks.client.WalkOfHero()->Target(); }
    [[nodiscard]] bool Says(std::string_view text) const { return Shows(tool.ShownText(), text); }
};

} // namespace

TEST_CASE(
    "[0010-CA-21] the cell under the pointer has a mark with its four corners on the ground, on a slope "
    "too, and the line under the ground says what the one of the map from above says") {
    ToolWithSession shown;
    Tool& tool = shown.tool;
    const Vec2 over = shown.Hero();
    const auto heightOf = [&tool](std::int32_t x, std::int32_t y) {
        return double{tool.HeightAt({static_cast<float>(x), static_cast<float>(y)})};
    };
    float steepest = 0.0F;
    for (const GridCell cell : {GridCell{.x = 127, .y = 131}, GridCell{.x = 132, .y = 126},
                                kWithTwoAttributes, kWithWater, GridCell{.x = 125, .y = 125}}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        tool.Point(shown.PlaceOnGround(MiddleOf(cell)));
        // Two triangles, of three corners each.
        const std::vector<Vec2> light = VerticesOf(tool, kPointedCellColor);
        REQUIRE(light.size() == 6);
        const std::array<GridCell, 4> around{{cell,
                                              {.x = cell.x + 1, .y = cell.y},
                                              {.x = cell.x + 1, .y = cell.y + 1},
                                              {.x = cell.x, .y = cell.y + 1}}};
        std::array<Vec2, 4> places{};
        for (std::size_t index = 0; index < around.size(); ++index) {
            const GridCell corner = around.at(index);
            places.at(index) =
                camera_of_the_plan::PlaceOf(CameraOver(tool, over), {corner.x * 100.0, corner.y * 100.0,
                                                                     heightOf(corner.x, corner.y)})
                    .value();
        }
        const auto isAt = [&light, &places](std::size_t vertex, std::size_t corner) {
            return Away(light.at(vertex), places.at(corner)) < 0.1F;
        };
        // They meet between the first corner and the one across, as the ground does.
        CHECK(isAt(0, 0));
        CHECK(isAt(1, 1));
        CHECK(isAt(2, 2));
        CHECK(isAt(3, 0));
        CHECK(isAt(4, 2));
        CHECK(isAt(5, 3));
        steepest = std::max(steepest, static_cast<float>(std::abs(heightOf(cell.x, cell.y) -
                                                                  heightOf(cell.x + 1, cell.y + 1))));
    }
    CHECK(steepest > 30.0F);

    // The light is on the picture of the cell, and nowhere else.
    const Vec2 place = shown.PlaceOnGround(MiddleOf({.x = 127, .y = 131}));
    tool.Point(map_shell::kOverTheMenu);
    CHECK(VerticesOf(tool, kPointedCellColor).empty());
    CHECK(Shows(tool.ShownText(), kHint));
    const Image without = tool.Picture();
    tool.Point(place);
    const Image with = tool.Picture();
    CHECK(PixelAt(with, place).g > PixelAt(without, place).g + 10);
    const Vec2 beside = shown.PlaceOnGround(MiddleOf({.x = 126, .y = 133}));
    CHECK(PixelAt(with, beside) == PixelAt(without, beside));

    // The same words in the two tabs.
    struct Line {
        GridCell cell;
        std::string_view words;
    };
    const std::array<Line, 3> lines{
        {{.cell = kWithTwoAttributes, .words = "Célula (131, 130), valor 5: sem passagem, zona segura"},
         {.cell = kWithWater, .words = "Célula (126, 127), valor 16: água"},
         {.cell = {.x = 127, .y = 131}, .words = "Célula (127, 131), valor 0: chão"}}};
    for (const Line& line : lines) {
        tool.Point(shown.PlaceOnGround(MiddleOf(line.cell)));
        CHECK(shown.Says(line.words));
        CHECK_FALSE(shown.Says(kHint));
    }
    shown.Show("Map");
    for (const Line& line : lines) {
        tool.Point(shown.PlaceFromAbove(MiddleOf(line.cell)));
        CHECK(shown.Says(line.words));
    }
}

TEST_CASE("[0010-CA-21] the cell under the pointer on a bank that goes down away from the camera has a mark "
          "only on the side that is seen") {
    MapOfCache map = PlainMap(1, kSmall);
    map.heights[kSmall.PlaceOf({.x = 19, .y = 25})] = 22.5F;
    Tool tool(CacheOf({FilesOf(map)}, {1}));
    tool.WaitForTheGround();
    // The first triangle of the cell (19, 24), a third of the way from each of its corners.
    const Vec2 over{20.0F, 24.0F};
    tool.Point(PlaceOf(tool, {19.6F, 24.3F}, over));
    const std::vector<Vec2> light = VerticesOf(tool, kPointedCellColor);
    REQUIRE(light.size() == 3);
    CHECK(Away(light.at(0), PlaceOf(tool, {19.0F, 24.0F}, over)) < 0.1F);
    CHECK(Away(light.at(1), PlaceOf(tool, {20.0F, 24.0F}, over)) < 0.1F);
    CHECK(Away(light.at(2), PlaceOf(tool, {20.0F, 25.0F}, over)) < 0.1F);
}

TEST_CASE("[0010-CA-21] the left button on the ground chooses the cell that the map from above chooses, with "
          "the same words in the Inspector and the same picture of that map") {
    // Each of the two tools chooses the cell in one of the tabs, and both end on the map from above.
    ToolWithSession fromTheGround;
    ToolWithSession fromAbove;
    fromAbove.Show("Map");
    fromTheGround.Show("Map");
    for (const GridCell cell : {kWithTwoAttributes, GridCell{.x = 125, .y = 131}}) {
        CAPTURE(cell.x);
        fromTheGround.Show("Ground");
        const Vec2 onGround = fromTheGround.PlaceOnGround(MiddleOf(cell));
        fromTheGround.tool.Click(onGround);
        // The two frames are around the cell on the ground, over its edges.
        const Vec2 corner =
            PlaceOf(fromTheGround.tool, {static_cast<float>(cell.x), static_cast<float>(cell.y)},
                    fromTheGround.Hero());
        fromTheGround.tool.Point(map_shell::kOverTheMenu);
        CHECK(HasColor(fromTheGround.tool.Picture(), corner, mu::maptool::kChosenCellColor));
        fromTheGround.Show("Map");
        const Vec2 place = fromAbove.PlaceFromAbove(MiddleOf(cell));
        fromAbove.tool.Click(place);
        REQUIRE(Chosen(fromAbove.tool).has_value());
        CHECK(Chosen(fromTheGround.tool) == Chosen(fromAbove.tool));
        fromTheGround.tool.Point(map_shell::kOverTheMenu);
        fromAbove.tool.Point(map_shell::kOverTheMenu);
        const std::string words = fromTheGround.tool.ShownText();
        CHECK(Shows(words, "Célula (" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ")"));
        CHECK(words == fromAbove.tool.ShownText());
        CHECK(fromTheGround.tool.Picture() == fromAbove.tool.Picture());
    }
    // The click is no order, and the camera goes on with the character.
    CHECK_FALSE(fromTheGround.Target().has_value());
    CHECK_FALSE(fromTheGround.Says(kDoesNotWalk));
}

TEST_CASE("[0010-CA-21] a click on a mark over the ground chooses its object, and not the cell under it") {
    ToolWithSession shown;
    const Vec2 monster = shown.PlaceOnGround({130.5F, 130.5F});
    REQUIRE(HasMarkAt(shown.tool, monster));
    shown.tool.Click(monster + Vec2{6.0F, 0.0F});
    CHECK(Chosen(shown.tool) == kMonster.value);
    // The frames are around the mark, which goes 9 pixels from its middle.
    shown.tool.Point(map_shell::kOverTheMenu);
    CHECK(HasColor(shown.tool.Picture(), monster + Vec2{10.0F, -10.0F}, mu::maptool::kChosenCellColor));
    // Out of the mark, the cell.
    shown.tool.Click(monster + Vec2{12.0F, 0.0F});
    CHECK(Chosen(shown.tool) != kMonster.value);
    // The mark of the character is its object too.
    shown.tool.Click(shown.PlaceOnGround(shown.Hero()));
    CHECK(Chosen(shown.tool) == kHero.value);
}

TEST_CASE("[0010-CA-21] the right button on the ground gives the order of the map from above for the same "
          "cell, and the way and the cell of the order are on the ground") {
    ToolWithSession fromTheGround;
    ToolWithSession fromAbove;
    fromAbove.Show("Map");
    // The last one has no passage, so the character stops beside it.
    for (const GridCell cell : {GridCell{.x = 131, .y = 129}, GridCell{.x = 127, .y = 133},
                                GridCell{.x = 129, .y = 130}, kWithTwoAttributes}) {
        CAPTURE(cell.x);
        CAPTURE(cell.y);
        fromTheGround.RightClick(fromTheGround.PlaceOnGround(MiddleOf(cell)));
        fromAbove.RightClick(fromAbove.PlaceFromAbove(MiddleOf(cell)));
        CHECK(fromTheGround.Target() == cell);
        CHECK(fromAbove.Target() == cell);
        fromTheGround.walks.Tick();
        fromAbove.walks.Tick();
        REQUIRE(fromTheGround.walks.server.orders.size() == 1);
        REQUIRE(fromAbove.walks.server.orders.size() == 1);
        CHECK(fromTheGround.walks.server.orders == fromAbove.walks.server.orders);
        // It chooses nothing, and the camera goes on with the character.
        CHECK_FALSE(Chosen(fromTheGround.tool).has_value());
        for (ToolWithSession* const shown : {&fromTheGround, &fromAbove}) {
            shown->walks.server.orders.clear();
            shown->walks.Tick({mu::world::ObjectStartedWalking{
                .id = kHero,
                .source = {static_cast<std::uint8_t>(shown->walks.client.WalkOfHero()->Walk().Cell().x),
                           static_cast<std::uint8_t>(shown->walks.client.WalkOfHero()->Walk().Cell().y)},
                .target = {static_cast<std::uint8_t>(cell.x), static_cast<std::uint8_t>(cell.y)},
                .rotation = 1}});
            shown->walks.Ticks(70);
            shown->walks.server.orders.clear();
            shown->tool.Frames(2);
        }
        REQUIRE(fromTheGround.Hero() == fromAbove.Hero());
        REQUIRE_FALSE(fromTheGround.walks.client.WalkOfHero()->Walk().IsWalking());
    }
}

TEST_CASE("[0010-CA-21] the way goes over the ground from the mark of the character, by the middles and the "
          "edges of the cells, to the cross of the order") {
    // Ridges along Y: the middles of the cells are all at 215, and the edges between them, at 165 or 265.
    MapOfCache map = PlainMap(1, ground_of_tests::kMapSize);
    for (std::size_t place = 1; place < map.heights.size(); place += 2) {
        map.heights[place] = 265.0F;
    }
    ToolWithSession shown(CacheOf({FilesOf(map)}, {1}));
    Tool& tool = shown.tool;
    constexpr GridCell kOrdered{.x = 134, .y = 127};
    shown.RightClick(shown.PlaceOnGround(MiddleOf(kOrdered)));
    shown.walks.Ticks(6);
    tool.alpha = 0.5F;
    tool.Point(map_shell::kOverTheMenu);
    const auto& walk = shown.walks.client.WalkOfHero()->Walk();
    REQUIRE(walk.IsWalking());
    // The cells of the way that is left, from the one of the step.
    std::vector<Vec2> way{shown.Hero(), MiddleOf(walk.Cell())};
    for (const GridCell cell : walk.CellsAhead()) {
        way.push_back(MiddleOf(cell));
    }
    REQUIRE(way.size() > 4);
    REQUIRE(way.back() == MiddleOf(kOrdered));
    const Image picture = tool.Picture();
    // The cross, whose arms go out along both axes.
    const Vec2 cross = shown.PlaceOnGround(MiddleOf(kOrdered));
    for (const Vec2 arm : {Vec2{5.0F, 5.0F}, Vec2{-5.0F, 5.0F}, Vec2{5.0F, -5.0F}, Vec2{-5.0F, -5.0F}}) {
        CHECK(HasColor(picture, cross + arm, kHeroMarkColor));
    }
    CHECK_FALSE(HasColor(picture, cross + Vec2{11.0F, 11.0F}, kHeroMarkColor));
    // The middle of each cell after the mark, and the edge between each two: the ground goes up and down
    // there, and a straight line between the middles would be away from the edge somewhere.
    float bend = 0.0F;
    for (std::size_t index = 2; index + 1 < way.size(); ++index) {
        CAPTURE(index);
        const Vec2 edge = (way[index] + way[index + 1]) * 0.5F;
        const Vec2 onEdge = shown.PlaceOnGround(edge);
        CHECK(HasColor(picture, shown.PlaceOnGround(way[index]), kHeroMarkColor));
        CHECK(HasColor(picture, onEdge, kHeroMarkColor));
        const Vec2 straight = (shown.PlaceOnGround(way[index]) + shown.PlaceOnGround(way[index + 1])) * 0.5F;
        bend = std::max(bend, Away(straight, onEdge));
    }
    CHECK(bend > 20.0F);
    CHECK(HasMarkAt(tool, shown.PlaceOnGround(shown.Hero())));

    // There, neither the way nor the cross stay.
    shown.walks.Ticks(80);
    tool.Frame();
    REQUIRE_FALSE(walk.IsWalking());
    const Vec2 stands = shown.PlaceOnGround(MiddleOf(kOrdered));
    CHECK_FALSE(HasColor(tool.Picture(), stands + Vec2{0.0F, 14.0F}, kHeroMarkColor));
}

TEST_CASE("[0010-CA-21] the character and the others have their marks over the ground, at its height where "
          "they are, in each part of each tick of their walks") {
    ToolWithSession shown;
    Tool& tool = shown.tool;
    shown.walks.Tick({world_events::Player(kOther, "other", {124, 131})});
    REQUIRE(shown.walks.client.OrderWalk({.x = 133, .y = 131}) == mu::online::OrderOutcome::Taken);
    shown.walks.Tick({mu::world::ObjectStartedWalking{
                          .id = kMonster, .source = {130, 130}, .target = {130, 136}, .rotation = 5},
                      mu::world::ObjectStartedWalking{
                          .id = kOther, .source = {124, 131}, .target = {129, 126}, .rotation = 2}});
    std::size_t wrong = 0;
    float highest = 0.0F;
    float lowest = 1'000.0F;
    for (int tick = 0; tick < 30; ++tick) {
        shown.walks.Tick();
        for (const float alpha : {0.0F, 0.4F, 1.0F}) {
            tool.alpha = alpha;
            tool.Frame();
            for (const mu::world::ObjectId id : {kHero, kMonster, kOther}) {
                const auto* const walk = shown.walks.client.WalkOf(id);
                REQUIRE(walk != nullptr);
                const Vec2 from = walking_world::MiddleOf(walk->PositionBefore());
                const Vec2 point = from + ((walking_world::MiddleOf(walk->Position()) - from) * alpha);
                wrong += HasMarkAt(tool, shown.PlaceOnGround(point)) ? 0U : 1U;
                highest = std::max(highest, tool.HeightAt(point));
                lowest = std::min(lowest, tool.HeightAt(point));
            }
        }
    }
    CHECK(wrong == 0);
    CHECK(highest - lowest > 100.0F);
    // The short line of a mark goes to where its step goes on the screen: up in the map is right and up.
    const auto* const walk = shown.walks.client.WalkOf(kMonster);
    REQUIRE(walk->IsWalking());
    const Vec2 from = walking_world::MiddleOf(walk->PositionBefore());
    const Vec2 point = from + ((walking_world::MiddleOf(walk->Position()) - from) * tool.alpha);
    const Vec2 mark = shown.PlaceOnGround(point);
    const Vec2 toward = shown.PlaceOnGround(point + Vec2{0.0F, 0.02F}) - mark;
    const Vec2 end = mark + (toward * (13.0F / Away(toward, Vec2{})));
    tool.Point(map_shell::kOverTheMenu);
    const Image picture = tool.Picture();
    CHECK(HasColor(picture, end, mu::maptool::kNpcOrMonsterMarkColor));
    CHECK_FALSE(HasColor(picture, mark + (mark - end), mu::maptool::kNpcOrMonsterMarkColor));
}

TEST_CASE("[0010-CA-21] a drag over the ground neither chooses nor orders, and a click with either button "
          "moves nothing") {
    ToolWithSession shown;
    Tool& tool = shown.tool;
    const Vec2 place = shown.PlaceOnGround(MiddleOf({.x = 130, .y = 125}));
    const Vec2 away = place + Vec2{60.0F, 30.0F};
    const DVec3 eye = tool.Eye();
    for (const MouseButton button : {MouseButton::Left, MouseButton::Right}) {
        CAPTURE(static_cast<int>(button));
        tool.Drag(place, away, button);
        // There and back.
        tool.Point(place);
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, button));
        tool.Point(away);
        tool.Point(place);
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place, button));
        // So fast that it ends in the frame of its motion.
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, button));
        static_cast<void>(tool.tools->OnEvent(viewer_shell::PointerAt(away)));
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, away, button));
        tool.Frames(2);
    }
    CHECK_FALSE(Chosen(tool).has_value());
    CHECK_FALSE(shown.Target().has_value());
    shown.walks.Ticks(2);
    CHECK(shown.walks.server.orders.empty());
    // Only the left one took the camera, back to where it was the second time. The button has it follow
    // again.
    CHECK(tool.Eye() != eye);
    tool.Click(tool.tools->GroundIn3D()->FollowButtonMiddle());
    tool.Frame();
    CHECK(tool.Eye() == eye);

    // With the right button only, the camera goes on with the character.
    tool.Drag(place, away, MouseButton::Right);
    CHECK(tool.Eye() == eye);
    // While one button is held, the other one does nothing.
    tool.Point(place);
    tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, MouseButton::Left));
    tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, MouseButton::Right));
    tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place, MouseButton::Right));
    CHECK_FALSE(shown.Target().has_value());
    tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place, MouseButton::Left));
    CHECK(Chosen(tool).has_value());

    // At the same place, the clicks do what they say, so what was missing above was the click.
    shown.RightClick(place);
    CHECK(shown.Target() == GridCell{.x = 130, .y = 125});
    CHECK(tool.Eye() == eye);
}

TEST_CASE("[0010-CA-21] a click on another panel, at the border of the ground or where there is only the "
          "background is none") {
    // The camera starts over the middle of a small map, and the corner of the map is in the area.
    MapOfCache map = PlainMap(1, {.columns = 12, .rows = 12});
    Tool tool(CacheOf({FilesOf(map)}, {1}));
    tool.WaitForTheGround();
    tool.FramesUntil([&tool] { return tool.tools->Opening().Asked().grid.has_value(); });
    const ClipRect area = tool.Area();
    const auto left = static_cast<float>(area.x);
    const auto top = static_cast<float>(area.y);
    const auto right = static_cast<float>(area.x + area.width);
    const auto bottom = static_cast<float>(area.y + area.height);
    const Vec2 middle = tool.MiddleOfArea();
    const std::vector<Vec2> places{// Just outside the ground, at its four sides.
                                   {left - 1.0F, middle.y},
                                   {right + 1.0F, middle.y},
                                   {middle.x, top - 2.0F},
                                   {middle.x, bottom + 1.0F},
                                   // The panels beside it, and the tabs.
                                   {120.0F, 650.0F},
                                   {1'150.0F, 650.0F},
                                   {800.0F, 30.0F},
                                   // The background, in the four corners of the area.
                                   {left + 3.0F, top + 3.0F},
                                   {right - 3.0F, top + 3.0F},
                                   {left + 3.0F, bottom - 3.0F},
                                   {right - 3.0F, bottom - 3.0F}};
    for (const Vec2 place : places) {
        CAPTURE(place.x);
        CAPTURE(place.y);
        tool.Click(place);
        CHECK(VerticesOf(tool, kPointedCellColor).empty());
        tool.Click(place, MouseButton::Right);
        CHECK_FALSE(Chosen(tool).has_value());
        CHECK_FALSE(Shows(tool.ShownText(), kDoesNotWalk));
        // A press there that ends on the ground, and the other way round.
        tool.Point(place);
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place));
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place));
        CHECK_FALSE(Chosen(tool).has_value());
    }
    // On the ground, the same clicks count.
    tool.Click(middle, MouseButton::Right);
    CHECK(Shows(tool.ShownText(), "O personagem não anda: não há uma sessão."));
    tool.Click(middle);
    CHECK(Chosen(tool).has_value());
    CHECK_FALSE(VerticesOf(tool, kPointedCellColor).empty());
}

TEST_CASE("[0010-CA-21] under a panel that floats over the ground, no cell is marked, chosen nor ordered") {
    Tool tool(OneMap());
    tool.WaitForTheGround();
    const Vec2 place{450.0F, 640.0F};
    tool.Point(place);
    REQUIRE_FALSE(VerticesOf(tool, kPointedCellColor).empty());
    // The panel Layers, taken by its tab and let go over the ground, away from where it would dock.
    tool.Drag({45.0F, 419.0F}, {400.0F, 560.0F});
    tool.Point(map_shell::kOverTheMenu);
    REQUIRE(tool.tools->ShowsGround());
    REQUIRE(tool.tools->Shell().IsPanelSeen("Layers"));
    const ClipRect area = tool.Area();
    REQUIRE(static_cast<float>(area.y + area.height) > place.y);
    const auto floats = tool.tools->Layers().SlopesKeyMiddle();
    REQUIRE(floats.has_value());
    REQUIRE(floats->x > 300.0F);
    for (const MouseButton button : {MouseButton::Left, MouseButton::Right}) {
        tool.Click(place, button);
        CHECK(VerticesOf(tool, kPointedCellColor).empty());
        CHECK(Shows(tool.ShownText(), kHint));
        CHECK_FALSE(Chosen(tool).has_value());
        CHECK_FALSE(Shows(tool.ShownText(), kDoesNotWalk));
    }
    // Beside it, the ground takes the click.
    const Vec2 beside{850.0F, 300.0F};
    tool.Click(beside);
    CHECK(Chosen(tool).has_value());
}

TEST_CASE("[0010-CA-21] while the ground loads, and when it is refused, nothing in its place is clicked, not "
          "even by a press that ends when the ground is there") {
    SUBCASE("while it loads") {
        Tool tool(OneMap(), nullptr, ground_test_cache::HeightPath(1));
        tool.FramesUntil([&tool] { return tool.cache.gate.started.load(); });
        tool.Frames(3);
        const Vec2 middle = tool.MiddleOfArea();
        tool.Click(middle);
        tool.Click(middle, MouseButton::Right);
        CHECK_FALSE(Chosen(tool).has_value());
        CHECK(VerticesOf(tool, kPointedCellColor).empty());
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, middle));
        tool.cache.gate.open = true;
        tool.WaitForTheGround();
        REQUIRE(tool.tools->ShowsGround());
        CHECK_FALSE(VerticesOf(tool, kPointedCellColor).empty());
        tool.Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, middle));
        CHECK_FALSE(Chosen(tool).has_value());
        CHECK_FALSE(Shows(tool.ShownText(), kDoesNotWalk));
        tool.Click(middle);
        CHECK(Chosen(tool).has_value());
    }
    SUBCASE("when it is refused") {
        Tool tool(CacheOf(
            {ground_test_cache::Without(FilesOf(PlainMap(1, kSmall)), ground_test_cache::GroundPath(1))},
            {1}));
        tool.WaitForTheGround();
        REQUIRE(tool.State() == AskedGroundState::Refused);
        REQUIRE(tool.tools->Opening().Asked().grid.has_value());
        const Vec2 middle = tool.MiddleOfArea();
        tool.Click(middle);
        tool.Click(middle, MouseButton::Right);
        CHECK_FALSE(Chosen(tool).has_value());
        CHECK_FALSE(Shows(tool.ShownText(), kDoesNotWalk));
        // The map from above takes them.
        tool.tools->Shell().BringToFront("Map");
        tool.Frames(3);
        tool.Click(middle);
        CHECK(Chosen(tool).has_value());
    }
}

TEST_CASE(
    "[0010-CA-21] where the right button does not have the character walk, the ground says why with the "
    "words of the map from above, in both tabs, and nothing leaves") {
    ToolWithSession shown;
    std::string_view reason;
    SUBCASE("in a replay") {
        shown.walks.server.takesOrders = false;
        reason = "O personagem não anda com o clique num replay: ele repete a gravação.";
    }
    SUBCASE("after the session ends") {
        shown.walks.server.state = ServerState::Ended;
        reason = "O personagem não anda: a sessão terminou.";
    }
    SUBCASE("after the session falls") {
        shown.walks.server.state = ServerState::Failed;
        reason = "O personagem não anda: a sessão terminou.";
    }
    CHECK_FALSE(shown.Says(kDoesNotWalk));
    shown.RightClick(shown.PlaceOnGround(MiddleOf({.x = 130, .y = 126})));
    shown.tool.Frame();
    CHECK(shown.Says(reason));
    CHECK_FALSE(shown.Target().has_value());
    shown.Show("Map");
    CHECK(shown.Says(reason));
    shown.walks.Ticks(2);
    CHECK(shown.walks.server.orders.empty());
}

TEST_CASE("[0010-CA-21] without a session, on another map and for a character that cannot move, the right "
          "button on the ground does what it does on the map from above") {
    SUBCASE("without a session") {
        Tool tool(OneMap());
        tool.WaitForTheGround();
        tool.Click(tool.MiddleOfArea(), MouseButton::Right);
        CHECK(Shows(tool.ShownText(), "O personagem não anda: não há uma sessão."));
        tool.tools->Shell().BringToFront("Map");
        tool.Frames(3);
        CHECK(Shows(tool.ShownText(), "O personagem não anda: não há uma sessão."));
    }
    SUBCASE("on another map") {
        // The camera starts over the middle of the other map, where the character is in its own.
        ToolWithSession shown(
            CacheOf({FilesOf(MapWithAttributes()), FilesOf(PlainMap(2, ground_of_tests::kMapSize))}, {1, 2}));
        const Vec2 hero = shown.PlaceOnGround(shown.Hero());
        REQUIRE(HasMarkAt(shown.tool, hero));
        shown.tool.OpenFromTheList(1);
        shown.tool.WaitForTheGround(2);
        // Nobody of the session is there.
        CHECK_FALSE(MarkAt(shown.tool, hero).has_value());
        CHECK(VerticesOf(shown.tool, kHeroMarkColor).empty());
        shown.RightClick(shown.tool.MiddleOfArea());
        shown.tool.Frame();
        CHECK(shown.Says("O personagem não anda: o mapa aberto não é o dele."));
        shown.walks.Ticks(2);
        CHECK(shown.walks.server.orders.empty());
    }
    SUBCASE("for a character that is stuck") {
        // It stands in a wall with walls around it, as somebody whom a server just started puts there.
        MapOfCache map = MapWithAttributes();
        for (std::int32_t y = 124; y <= 132; ++y) {
            for (std::int32_t x = 124; x <= 132; ++x) {
                map.attributes[map.size.PlaceOf({.x = x, .y = y})] = mu::world::kNoPassage;
            }
        }
        ToolWithSession fromTheGround(CacheOf({FilesOf(map)}, {1}));
        ToolWithSession fromAbove(CacheOf({FilesOf(map)}, {1}));
        fromAbove.Show("Map");
        const Vec2 wanted = MiddleOf({.x = 130, .y = 126});
        fromTheGround.RightClick(fromTheGround.PlaceOnGround(wanted));
        fromAbove.RightClick(fromAbove.PlaceFromAbove(wanted));
        CHECK(fromTheGround.Target() == fromAbove.Target());
        for (ToolWithSession* const shown : {&fromTheGround, &fromAbove}) {
            shown->walks.Ticks(3);
            shown->tool.Frame();
            CHECK_FALSE(shown->Says(kDoesNotWalk));
        }
        CHECK(fromTheGround.walks.server.orders == fromAbove.walks.server.orders);
        CHECK(fromTheGround.Hero() == Vec2{128.5F, 128.5F});
    }
}

TEST_CASE("[0010-CA-21] whoever is in a cell without ground or of the special height has no mark over the "
          "ground, and the panel says how many there are") {
    constexpr GridCell kHole{.x = 130, .y = 131};
    constexpr GridCell kHigh{.x = 126, .y = 126};
    MapOfCache map = HillyMap(1, ground_of_tests::kMapSize);
    map.attributes[map.size.PlaceOf(kHole)] = mu::world::kNoGround;
    map.attributes[map.size.PlaceOf(kHigh)] = mu::world::kSpecialHeight;
    ToolWithSession shown(CacheOf({FilesOf(map)}, {1}));
    constexpr std::string_view kWithout = "em célula sem chão ou de altura especial, sem marca.";
    const auto marks = [&shown] { return VerticesOf(shown.tool, mu::maptool::kOtherPlayerMarkColor).size(); };
    shown.walks.Tick({world_events::Player(kOther, "other", {131, 131})});
    shown.tool.Frame();
    CHECK(marks() > 0);
    CHECK_FALSE(shown.Says(kWithout));
    for (const mu::world::Cell cell : {mu::world::Cell{130, 131}, mu::world::Cell{126, 126}}) {
        CAPTURE(int{cell.x});
        shown.walks.Tick({mu::world::PositionCorrected{.id = kOther, .position = cell}});
        shown.tool.Frames(2);
        CHECK(marks() == 0);
        CHECK(shown.Says("1 objeto em célula sem chão ou de altura especial, sem marca."));
        // A click on the screen where the mark would be is not on it. The ground of the special height is far
        // above, out of the picture.
        if (cell.x == kHole.x) {
            shown.tool.Click(shown.PlaceOnGround(MiddleOf(kHole)));
            CHECK(Chosen(shown.tool) != kOther.value);
        }
        shown.Show("Map");
        CHECK(marks() > 0);
        shown.Show("Ground");
    }
    shown.walks.Tick({mu::world::PositionCorrected{.id = kMonster, .position = {130, 131}}});
    shown.tool.Frames(2);
    CHECK(shown.Says("2 objetos em célula sem chão ou de altura especial, sem marca."));
}

TEST_CASE(
    "[0010-CA-21] nothing over the ground is drawn over another panel, and whoever is behind the camera "
    "is nowhere") {
    ToolWithSession shown;
    Tool& tool = shown.tool;
    // Around the area, far to the sides, and behind the camera.
    std::vector<mu::world::WorldEvent> crowd;
    std::uint16_t id = 0x0300;
    for (int y = 90; y <= 166; y += 4) {
        for (int x = 90; x <= 166; x += 4) {
            crowd.emplace_back(
                world_events::Player(mu::world::ObjectId{id++}, "crowd",
                                     {static_cast<std::uint8_t>(x), static_cast<std::uint8_t>(y)}));
        }
    }
    tool.Point(map_shell::kOverTheMenu);
    const auto chooseAndOrder = [&shown] {
        // A way that goes out of the area, towards the camera and behind it.
        REQUIRE(shown.walks.client.OrderWalk({.x = 150, .y = 106}) == mu::online::OrderOutcome::Taken);
        shown.walks.Ticks(1);
    };
    chooseAndOrder();
    shown.walks.Tick(std::move(crowd));
    tool.Frames(2);
    const ClipRect area = tool.Area();
    const auto& overlay = tool.tools->Overlay();
    std::size_t inside = 0;
    std::size_t outside = 0;
    for (const auto& command : overlay.Commands()) {
        for (std::uint32_t index = 0; index < command.indexCount; ++index) {
            const auto& vertex =
                overlay.Vertices()[command.vertexOffset + overlay.Indices()[command.firstIndex + index]];
            const bool isOfTheGround =
                vertex.color == mu::maptool::kOtherPlayerMarkColor || vertex.color == kHeroMarkColor;
            // The marks beside the names of the panel "Em volta" have a clip of their own.
            if (!isOfTheGround || command.clip.x >= area.x + area.width) {
                continue;
            }
            const bool isCut = command.clip.x >= area.x && command.clip.y >= area.y &&
                               command.clip.x + command.clip.width <= area.x + area.width &&
                               command.clip.y + command.clip.height <= area.y + area.height;
            (isCut ? inside : outside) += 1;
        }
    }
    CHECK(inside > 1'000);
    CHECK(outside == 0);

    // Whoever has a mark is where the camera of the plan sees them; whoever is behind it has none.
    std::size_t behind = 0;
    std::size_t seen = 0;
    std::size_t wrong = 0;
    for (const auto& object : shown.walks.client.View().Objects()) {
        if (object.id == kHero || object.id == kMonster) {
            continue;
        }
        const Vec2 point = MiddleOf({.x = object.position.x, .y = object.position.y});
        const auto place = camera_of_the_plan::PlaceOf(
            CameraOver(tool, shown.Hero()), DVec3{point.x * 100.0, point.y * 100.0, tool.HeightAt(point)});
        if (!place) {
            ++behind;
        } else if (place->x > 275.0F && place->x < 960.0F) {
            ++seen;
            wrong += MarkAt(tool, *place).has_value() ? 0U : 1U;
        }
    }
    CHECK(wrong == 0);
    CHECK(seen > 30);
    CHECK(behind > 50);
    // No corner of any mark is far from every place of a mark: the ones behind are not on the other side.
    std::size_t lost = 0;
    for (const Vec2 corner : VerticesOf(tool, mu::maptool::kOtherPlayerMarkColor)) {
        const bool isNear = std::ranges::any_of(shown.walks.client.View().Objects(), [&](const auto& object) {
            const Vec2 point = MiddleOf({.x = object.position.x, .y = object.position.y});
            const auto place =
                camera_of_the_plan::PlaceOf(CameraOver(tool, shown.Hero()),
                                            DVec3{point.x * 100.0, point.y * 100.0, tool.HeightAt(point)});
            return place && Away(*place, corner) < 30.0F;
        });
        lost += isNear ? 0U : 1U;
    }
    CHECK(lost == 0);
}

TEST_CASE(
    "[0010-CA-21] the way of a recording stops at a cell of the special height, where the ground is not "
    "the one around it, and goes on after it") {
    // The server lets nobody walk there, but the cells of a recording come from outside (INV-12).
    MapOfCache map = HillyMap(1, ground_of_tests::kMapSize);
    map.attributes[map.size.PlaceOf({.x = 131, .y = 128})] = mu::world::kSpecialHeight;
    ToolWithSession shown(CacheOf({FilesOf(map)}, {1}));
    shown.walks.server.takesOrders = false;
    std::vector<GridCell> cells;
    for (std::int32_t x = 128; x <= 134; ++x) {
        cells.push_back({.x = x, .y = 128});
    }
    shown.walks.server.toRepeat = {map_shell::Require(mu::world::WalkCommand::Through(cells))};
    shown.walks.Tick();
    shown.tool.alpha = 0.0F;
    shown.tool.Point(map_shell::kOverTheMenu);
    REQUIRE(shown.walks.client.WalkOfHero()->Walk().CellsAhead().size() == 5);
    const Image picture = shown.tool.Picture();
    const auto isOnTheWay = [&](Vec2 point) {
        return HasColor(picture, shown.PlaceOnGround(point), kHeroMarkColor);
    };
    CHECK(isOnTheWay({130.5F, 128.5F}));
    CHECK(isOnTheWay({132.5F, 128.5F}));
    CHECK(isOnTheWay({133.0F, 128.5F}));
    // Straight between the two edges of the cell, where the line would go over it.
    const Vec2 before = shown.PlaceOnGround({130.99F, 128.5F});
    const Vec2 after = shown.PlaceOnGround({132.0F, 128.5F});
    CHECK_FALSE(HasColor(picture, (before + after) * 0.5F, kHeroMarkColor));
}
