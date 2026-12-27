// The panel "Em volta" of the map tool (CA-14 of slice 8), in a shell with the five panels of the tool, drawn
// by the GPU (MapShell.hpp): the state of the session, from a server of the test; the character and the list
// of the objects, with events that are written here, also with names that are not UTF-8; the clicks, as the
// platform would send them; many objects; and the reference recording of the repository, played by the online
// client. What the panel shows is read from the text of ImGui and from the pixels that the GPU drew.
#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ReplayServer.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "RepositoryCharacters.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using map_shell::HasLine;
using map_shell::MapShell;
using map_shell::ServerOfTest;
using mu::assets::AttributeGridNumbers;
using mu::online::ServerState;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using nexum::time::Seconds;
using world_events::Hero;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr AttributeGridNumbers kLorencia{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kSecond{.folder = 2, .grid = 2};
constexpr world::ObjectId kOther{0x0201};

using Lines = std::vector<std::string>;

// The index and the grids of two maps as large as those of the game.
[[nodiscard]] std::vector<map_test_cache::CacheFile> TwoMaps() {
    std::vector<map_test_cache::CacheFile> files;
    files.push_back(map_test_cache::IndexFile(
        {{nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf(kLorencia)},
         {nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf(kSecond)}}));
    for (const AttributeGridNumbers map : {kLorencia, kSecond}) {
        files.push_back(
            map_test_cache::GridFile(map, 256, 256, std::vector<std::uint8_t>(std::size_t{256} * 256)));
    }
    return files;
}

// A line without the bars that ImGui writes around the columns of a table, with one space between the words.
[[nodiscard]] std::string WithoutBars(const std::string& line) {
    std::istringstream words(line);
    std::string text;
    for (std::string word; words >> word;) {
        if (word != "|") {
            text += (text.empty() ? "" : " ") + word;
        }
    }
    return text;
}

// The part of what the tool shows that is of the panel, after its title.
[[nodiscard]] Lines LinesOfPanel(MapShell& tool) {
    Lines lines = tool.ShownLines();
    const auto title = std::ranges::find_if(lines, [](const std::string& line) {
        return line.ends_with(mu::maptool::AroundPanel::kEntry.title);
    });
    REQUIRE(title != lines.end());
    lines.erase(lines.begin(), title + 1);
    std::ranges::transform(lines, lines.begin(), WithoutBars);
    return lines;
}

// The lines of the list, after the one with the titles of its columns.
[[nodiscard]] Lines ListOf(MapShell& tool) {
    const Lines lines = LinesOfPanel(tool);
    const auto titles = std::ranges::find(lines, "Nome Célula Passos");
    REQUIRE(titles != lines.end());
    return {titles + 1, lines.end()};
}

[[nodiscard]] Vec2 MiddleOfLine(const MapShell& tool, world::ObjectId id) {
    const std::optional<Vec2> line = tool.around->LineMiddle(id);
    REQUIRE(line.has_value());
    return *line;
}

// Clicks the line of an object. The panel Map comes before this one, so it moves in the next frame.
void ClickOn(MapShell& tool, world::ObjectId id) {
    tool.Frame();
    tool.Click(MiddleOfLine(tool, id));
    tool.Frame();
}

// The cell in the middle of the panel Map.
[[nodiscard]] std::optional<GridCell> CellInTheMiddle(const MapShell& tool) {
    return tool.view.CellAt(map_shell::MiddleOf(tool.view.Area()) + Vec2{1.0F, -1.0F});
}

// Whether the panel says that the marks are not on the map that is open.
[[nodiscard]] bool SaysThatTheMarksAreNotThere(MapShell& tool) {
    // The start of the notice, which goes on in the next line.
    return std::ranges::any_of(LinesOfPanel(tool), [](const std::string& line) {
        return line.starts_with("O mapa aberto não é o do");
    });
}

// The character in (145, 123), another player and a monster, on the map of the character.
void EnterWithTwoOthers(MapShell& tool) {
    tool.Apply({Hero(), Player(kHero, "test0Dk", {145, 123}), Player(kOther, "test1Dk", {150, 130}),
                Monster(kMonster, 14, {135, 124})});
    tool.WaitForTheSession();
}

} // namespace

TEST_CASE("[0008-CA-14] the panel Em volta says the state of the session, with the reason of one that "
          "failed") {
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    const auto shownIn = [&](ServerState state) {
        server.state = state;
        return LinesOfPanel(tool);
    };
    CHECK(shownIn(ServerState::Connecting) == Lines{"Sessão: entrando no mundo..."});
    CHECK(shownIn(ServerState::InWorld) == Lines{"Sessão: no mundo"});
    CHECK(shownIn(ServerState::Ended) == Lines{"Sessão: terminou"});
    server.reason = "100%s of the reason";
    CHECK(shownIn(ServerState::Failed) == Lines{"Sessão: falhou: 100%s of the reason"});
    CHECK_FALSE(tool.around->FollowKeyMiddle().has_value());
}

TEST_CASE("[0008-CA-14] without a session, the panel Em volta only says so") {
    MapShell tool(TwoMaps(), map_shell::SessionOfTool{});
    CHECK(LinesOfPanel(tool) == Lines{"Sem uma sessão, não há ninguém em volta."});
}

TEST_CASE(
    "[0008-CA-14] the panel Em volta shows the character and each object with its name or the number of "
    "its type, its cell and its steps, the players first and in the order of their ids") {
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    tool.characters = repository_characters::RepositoryData();
    // Before the object of the character: its cell is known, and its name is not.
    tool.Apply({Hero()});
    tool.WaitForTheSession();
    Lines shown = LinesOfPanel(tool);
    CHECK(HasLine(shown, "ainda fora da visão (145, 123)"));
    CHECK(HasLine(shown, "0 objetos em volta"));

    tool.Apply({Player(kHero, "test0Dk", {145, 123}), Monster({0x0030}, 257, {145, 123})});
    CHECK(HasLine(LinesOfPanel(tool), "1 objeto em volta"));
    tool.Apply({Monster(kMonster, 3, {135, 124})});
    shown = LinesOfPanel(tool);
    CHECK(HasLine(shown, "Seu personagem:"));
    CHECK(HasLine(shown, "test0Dk (145, 123)"));
    CHECK(HasLine(shown, "2 objetos em volta"));
    // The greater of the two differences: 10 and 1.
    CHECK(ListOf(tool) == Lines{"Spider 135, 124 10", "tipo 257 145, 123 0"});

    tool.Apply({Player({0x7001}, "Jo\xE3o\xFF", {140, 103}), Player(kOther, "%s##a\n", {146, 122})});
    CHECK(ListOf(tool) ==
          Lines{"%s##a? 146, 122 1", "Jo?o? 140, 103 20", "Spider 135, 124 10", "tipo 257 145, 123 0"});

    // The cells where they go, that of the character too.
    tool.Apply({world::ObjectStartedWalking{.id = kHero, .source = {145, 123}, .target = {143, 124}},
                world::ObjectStartedWalking{.id = kMonster, .source = {135, 124}, .target = {138, 122}}});
    CHECK(HasLine(LinesOfPanel(tool), "test0Dk (143, 124)"));
    CHECK(ListOf(tool) ==
          Lines{"%s##a? 146, 122 3", "Jo?o? 140, 103 21", "Spider 138, 122 5", "tipo 257 145, 123 2"});
    tool.Apply({world::PositionCorrected{.id = kMonster, .position = {143, 125}},
                world::ObjectLeft{.id = {0x7001}}, world::ObjectLeft{.id = {0x0030}}});
    CHECK(ListOf(tool) == Lines{"%s##a? 146, 122 3", "Spider 143, 125 1"});

    tool.characters = nexum::core::MakeError("the reason of the test");
    CHECK(ListOf(tool) == Lines{"%s##a? 146, 122 3", "tipo 3 143, 125 1"});
}

TEST_CASE(
    "[0008-CA-14] a click on a line chooses the object and puts it in the middle, that of the character "
    "too, and the key follows it again") {
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    EnterWithTwoOthers(tool);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 145, .y = 123});

    ClickOn(tool, kMonster);
    CHECK(tool.choice->Object() == kMonster);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 135, .y = 124});
    CHECK_FALSE(tool.session.FollowsHero());
    CHECK(HasLine(tool.ShownLines(), "NPC ou monstro: tipo 14"));
    ClickOn(tool, kOther);
    CHECK(tool.choice->Object() == kOther);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 150, .y = 130});

    // The character goes to the middle, and the view does not follow it by itself.
    ClickOn(tool, kHero);
    CHECK(tool.choice->Object() == kHero);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 145, .y = 123});
    CHECK_FALSE(tool.session.FollowsHero());

    const std::optional<Vec2> key = tool.around->FollowKeyMiddle();
    REQUIRE(key.has_value());
    tool.Click(*key);
    CHECK(tool.session.FollowsHero());
    tool.Apply({world::PositionCorrected{.id = kHero, .position = {100, 90}}});
    tool.Frame();
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 100, .y = 90});
    tool.Click(*key);
    CHECK_FALSE(tool.session.FollowsHero());
}

TEST_CASE("[0008-CA-14] the line of the chosen object is marked, whoever chose it, and no other one is") {
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    EnterWithTwoOthers(tool);
    // In the middle of the line, which the name does not reach, with the pointer far from the list.
    const auto colorOf = [&tool](world::ObjectId id) {
        tool.PointAt(map_shell::kOverTheMenu);
        return map_shell::PixelAt(tool.Picture(), MiddleOfLine(tool, id));
    };
    const Rgba8 plain = colorOf(kMonster);
    CHECK(colorOf(kOther) == plain);
    CHECK(colorOf(kHero) == plain);
    tool.choice->ChooseObject(kMonster);
    CHECK(colorOf(kMonster) != plain);
    CHECK(colorOf(kOther) == plain);
    CHECK(colorOf(kHero) == plain);
}

TEST_CASE("[0008-CA-14] with the map of another place open, the panel Em volta says that the marks are not "
          "on it, and a click on an object brings the map of the character back") {
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    EnterWithTwoOthers(tool);
    CHECK_FALSE(SaysThatTheMarksAreNotThere(tool));
    tool.Open(kSecond);
    CHECK(SaysThatTheMarksAreNotThere(tool));

    ClickOn(tool, kMonster);
    tool.WaitForTheMap();
    CHECK(tool.opening.Asked().numbers == kLorencia);
    CHECK(tool.choice->Object() == kMonster);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 135, .y = 124});
    CHECK_FALSE(SaysThatTheMarksAreNotThere(tool));
}

TEST_CASE(
    "[0008-CA-14] of many objects, only the lines in sight are drawn, and the wheel brings the others") {
    constexpr std::uint16_t kCount = 2000;
    constexpr world::ObjectId kFirst{0x1000};
    constexpr world::ObjectId kLast{0x1000 + kCount - 1};
    ServerOfTest server;
    MapShell tool(TwoMaps(), {.server = &server});
    tool.Apply({Hero(), Player(kHero, "test0Dk", {145, 123})});
    for (std::uint16_t index = 0; index < kCount; ++index) {
        tool.Apply(
            {Monster(world::ObjectId{static_cast<std::uint16_t>(kFirst.value + index)}, index, {140, 120})});
    }
    tool.WaitForTheSession();
    CHECK(tool.around->LinesDrawn() > 3);
    CHECK(tool.around->LinesDrawn() < 40);
    CHECK_FALSE(tool.around->LineMiddle(kLast).has_value());
    CHECK(ListOf(tool).size() == kCount);

    tool.Frame();
    tool.TurnWheel(MiddleOfLine(tool, kFirst), -10000.0F);
    tool.Frames(2);
    CHECK_FALSE(tool.around->LineMiddle(kFirst).has_value());
    ClickOn(tool, kLast);
    CHECK(tool.choice->Object() == kLast);
}

// The reference recording (Recordings/openmu-two-players.mucap): about 20 s in the world of the local OpenMU
// 0.10.1 with test0Dk, who walks between two points, while test1Dk appears in view and leaves it. The names,
// the ids and the cells of the others are those that the server sent, as the log of the replay has them. The
// character is in the cell of the step that they give, worked out from the time of their last order and the
// length of the steps.
TEST_CASE("[0008-CA-14] the reference recording shows its map, its character and the objects around it, and "
          "the other player only while it is in view") {
    const auto recorded = mu::recording::ReadRecording(NEXUM_REFERENCE_RECORDING);
    REQUIRE_MESSAGE(recorded.has_value(), (recorded ? "" : recorded.error().message));
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    mu::online::ReplayServer server(*recorded, log);
    mu::online::OnlineClient client(server, log, std::nullopt);
    MapShell tool(TwoMaps(), {.server = &server, .client = &client});
    CHECK(LinesOfPanel(tool) == Lines{"Sessão: entrando no mundo..."});

    // The ticks of the session, one for each 40 ms, until `done`.
    int ticks = 0;
    const auto now = [&ticks] { return Seconds{0.04 * ticks}; };
    client.Start(now());
    const auto playUntil = [&](const auto& done) {
        while (ticks < 600 && !done()) {
            ++ticks;
            client.TakeEvents(now());
            client.AdvanceClock(now());
            client.Tick(now());
        }
        REQUIRE(done());
    };
    constexpr world::ObjectId kComes{0x033B};

    // 0.25 s after the order to go from (140, 124) to (144, 130), in its first step, a straight one to the
    // right, which takes 0.33 s.
    playUntil([&] { return client.View().Find(kComes) != nullptr; });
    tool.WaitForTheSession();
    CHECK(tool.opening.Asked().numbers == kLorencia);
    CHECK(CellInTheMiddle(tool) == GridCell{.x = 141, .y = 124});
    Lines shown = LinesOfPanel(tool);
    CHECK(HasLine(shown, "Sessão: no mundo"));
    CHECK(HasLine(shown, "Seu personagem, indo à (144, 130):"));
    CHECK(HasLine(shown, "test0Dk (141, 124)"));
    CHECK(HasLine(shown, "5 objetos em volta"));
    CHECK(ListOf(tool) == Lines{"test1Dk 137, 134 10", "tipo 257 130, 128 11", "tipo 543 141, 143 19",
                                "tipo 371 130, 126 11", "tipo 547 139, 138 14"});
    // At 16 pixels for each cell, 10 cells above the character.
    const Vec2 middleOfTheOther{137.5F, 134.5F};
    const Vec2 placeOfTheOther = tool.view.PlaceOf(middleOfTheOther);
    CHECK(std::abs(placeOfTheOther.y - (map_shell::MiddleOf(tool.view.Area()).y - 160.0F)) <= 1.0F);
    const Rgba8 colorOfTheOther = mu::maptool::kOtherPlayerMarkColor;
    tool.Frame();
    CHECK(map_shell::Close(map_shell::PixelAt(tool.Picture(), placeOfTheOther), colorOfTheOther));

    // 1.2 s after the last order, again to (144, 130): the straight step and the two by the corner after it
    // take 1.28 s. The end of the session takes the rest of the way, and the character only ends the third
    // one.
    playUntil([&] { return server.Status().state == ServerState::Ended; });
    shown = LinesOfPanel(tool);
    CHECK(HasLine(shown, "Sessão: terminou"));
    CHECK(HasLine(shown, "Seu personagem, indo à (143, 126):"));
    CHECK(HasLine(shown, "test0Dk (143, 126)"));
    CHECK(HasLine(shown, "5 objetos em volta"));
    CHECK(ListOf(tool) == Lines{"tipo 257 130, 128 13", "tipo 543 141, 143 17", "tipo 371 130, 126 13",
                                "tipo 547 139, 138 12", "tipo 568 131, 139 13"});
    // The map follows the character, so the cell of the other player is in another place of the panel now.
    tool.Frame();
    const Vec2 placeWithoutTheOther = tool.view.PlaceOf(middleOfTheOther);
    CHECK_FALSE(map_shell::Close(map_shell::PixelAt(tool.Picture(), placeWithoutTheOther), colorOfTheOther));
    CHECK(client.Status(now()) == mu::online::OnlineStatus::ServerEnded);
}
