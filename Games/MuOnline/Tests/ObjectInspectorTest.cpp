// The inspector of an object of the world in the map tool (CA-14 of slice 8, the part of the Inspector), in
// the shell of the tests of the map tool (MapShell.hpp), with a view of the world that is fed here with
// events, without packets and without a network: the character of the session, another player and a monster,
// each with what the server said of it; the names, that of a monster from the data file of the repository;
// the walk and the correction, with the online client and a server of test (WalkingWorld.hpp); and the object
// that left the view. The test chooses the object with the command of the tool; the clicks that choose one
// are in MapMarksTest.cpp, on its mark, and in AroundPanelTest.cpp, on the list. What the Inspector shows is
// read from the text of ImGui.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/Appearance.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Result.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "RepositoryCharacters.hpp"
#include "ViewerShell.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using map_shell::HasLine;
using map_shell::MapShell;
using mu::characters::FenrirVariant;
using mu::characters::WornSlot;
using world_events::Hero;
using world_events::kHero;
using world_events::kMonster;
using world_events::Monster;
using world_events::Player;

constexpr world::ObjectId kOther{0x0201};
constexpr const char* kNothing = "Nada foi escolhido.";
constexpr const char* kGone = "O objeto escolhido não está mais na visão.";

using Lines = std::vector<std::string>;

// What the tool shows with this object chosen.
[[nodiscard]] Lines ShownWith(MapShell& tool, world::ObjectId object) {
    tool.choice->ChooseObject(object);
    return tool.ShownLines();
}

void CheckHas(const Lines& shown, const Lines& expected) {
    for (const std::string& line : expected) {
        CAPTURE(line);
        CHECK(HasLine(shown, line));
    }
}

// The tool with a session, whose walks the client of `walks` has.
[[nodiscard]] MapShell ToolOver(walking_world::WalkingWorld& walks) {
    return MapShell({}, {}, map_shell::kStoreRoom, map_shell::kTarget, &walks.client);
}

// The server walks the monster from (135, 124) to (137, 125), turned to the direction 6, which none of its
// steps has.
[[nodiscard]] world::ObjectStartedWalking WalkOfTheMonster() {
    return {.id = kMonster, .source = {135, 124}, .target = {137, 125}, .rotation = 6};
}

[[nodiscard]] bool AnyStartsWith(const Lines& shown, std::string_view start) {
    for (const std::string& line : shown) {
        if (line.starts_with(start)) {
            return true;
        }
    }
    return false;
}

} // namespace

TEST_CASE(
    "[0008-CA-14] the Inspector of the character of the session shows its name, its cell, its items and "
    "its values") {
    MapShell tool({});
    world::ObjectEntered entered = Player(kHero, "test0Dk", {145, 123});
    entered.rotation = 3;
    entered.appearance.characterClass = 4;
    entered.appearance.worn[static_cast<std::size_t>(WornSlot::LeftHand)] = {
        .present = true, .group = 0, .number = 22, .glow = 4};
    // Before the data of the character, it is a player like the others.
    tool.Apply({entered});
    CHECK(HasLine(ShownWith(tool, kHero), "Jogador: test0Dk"));

    tool.Apply({Hero()});
    const Lines shown = ShownWith(tool, kHero);
    CheckHas(shown, {"Seu personagem: test0Dk", "Identificador: 0x0200", "Parado na célula (145, 123)",
                     "Direção: 3", "Classe no servidor: 4", "Pose: em pé", "Efeitos à vista: 0",
                     "Mão esquerda: grupo 0, número 22, brilho 4", "Mapa no servidor: 0", "Vida: 110 de 120",
                     "Mana: 20 de 30", "Escudo (SD): 0 de 0", "Habilidade (AG): 0 de 0",
                     "Velocidade: 29 de ataque, 29 de magia"});
    CHECK_FALSE(AnyStartsWith(shown, "Tipo no servidor"));
    CHECK_FALSE(AnyStartsWith(shown, "Mão direita"));

    world::HeroLoaded elsewhere = Hero();
    elsewhere.map = 3;
    elsewhere.maxima = {.health = 200, .shield = 21, .mana = 40, .ability = 9};
    tool.Apply(
        {elsewhere,
         world::HeroStatsChanged{
             .stats = {
                 .health = 90, .shield = 7, .mana = 15, .ability = 5, .attackSpeed = 31, .magicSpeed = 33}}});
    CheckHas(tool.ShownLines(),
             {"Mapa no servidor: 3", "Vida: 90 de 200", "Mana: 15 de 40", "Escudo (SD): 7 de 21",
              "Habilidade (AG): 5 de 9", "Velocidade: 31 de ataque, 33 de magia"});
}

TEST_CASE("[0008-CA-14] the Inspector of another player shows what the server said of its look, and none of "
          "the values of the character of the session") {
    MapShell tool({});
    world::ObjectEntered entered = Player(kOther, "test1Dk", {140, 120});
    entered.effectCount = 2;
    mu::characters::Appearance& look = entered.appearance;
    look.characterClass = 16;
    look.pose = 2;
    look.fullAncientSet = true;
    look.gameMaster = true;
    for (std::uint16_t slot = 0; slot < look.worn.size(); ++slot) {
        look.worn[slot] = {.present = true, .group = 7, .number = static_cast<std::uint16_t>(100 + slot)};
    }
    look.worn[static_cast<std::size_t>(WornSlot::Boots)].excellent = true;
    look.worn[static_cast<std::size_t>(WornSlot::Boots)].ancient = true;
    look.wings = {.present = true, .group = 12, .number = 36};
    look.pet = {.present = true, .group = 13, .number = 37};
    look.fenrir = FenrirVariant::Gold;
    tool.Apply({Hero(), Player(kHero, "test0Dk", {145, 123}), entered});
    const Lines shown = ShownWith(tool, kOther);
    CheckHas(shown,
             {"Jogador: test1Dk", "Identificador: 0x0201", "Parado na célula (140, 120)",
              "Classe no servidor: 16", "Pose: sentado", "Mestre do jogo (GM)", "Conjunto ancient completo",
              "Efeitos à vista: 2", "Mão esquerda: grupo 7, número 100", "Mão direita: grupo 7, número 101",
              "Elmo: grupo 7, número 102", "Armadura: grupo 7, número 103", "Calça: grupo 7, número 104",
              "Luvas: grupo 7, número 105", "Botas: grupo 7, número 106, excelente, ancient",
              "Asas: grupo 12, número 36", "Pet: grupo 13, número 37, Fenrir dourado"});
    CHECK_FALSE(AnyStartsWith(shown, "Vida"));
    CHECK_FALSE(AnyStartsWith(shown, "Mapa no servidor"));

    // The other poses, one that no spec names, and the other pets.
    for (const auto& [pose, name] : std::vector<std::pair<std::uint8_t, std::string>>{
             {std::uint8_t{3}, "encostado"}, {std::uint8_t{4}, "pendurado"}, {std::uint8_t{9}, "9"}}) {
        look.pose = pose;
        tool.Apply({entered});
        CHECK(HasLine(tool.ShownLines(), "Pose: " + name));
    }
    for (const auto& [variant, text] :
         std::vector<std::pair<FenrirVariant, std::string>>{{FenrirVariant::None, ""},
                                                            {FenrirVariant::Black, ", Fenrir preto"},
                                                            {FenrirVariant::Blue, ", Fenrir azul"}}) {
        look.fenrir = variant;
        tool.Apply({entered});
        CHECK(HasLine(tool.ShownLines(), "Pet: grupo 13, número 37" + text));
    }
}

TEST_CASE("[0008-CA-14] the Inspector gives a monster the name of the characters.json of the repository, and "
          "the number of its type when the file does not have it or was not read") {
    MapShell tool({});
    tool.characters = repository_characters::RepositoryData();
    tool.Apply({Monster(kMonster, 3, {135, 124}), Monster(kOther, 257, {130, 128})});
    const Lines spider = ShownWith(tool, kMonster);
    CheckHas(spider, {"NPC ou monstro: Spider", "Identificador: 0x0021", "Tipo no servidor: 3",
                      "Parado na célula (135, 124)", "Direção: 3"});
    CHECK_FALSE(AnyStartsWith(spider, "Classe no servidor"));
    CHECK_FALSE(AnyStartsWith(spider, "Sem os nomes"));
    CheckHas(ShownWith(tool, kOther), {"NPC ou monstro: tipo 257", "Tipo no servidor: 257"});

    tool.characters = nexum::core::MakeError("the reason of the test");
    CheckHas(ShownWith(tool, kMonster),
             {"NPC ou monstro: tipo 3", "Sem os nomes dos monstros: the reason of the test"});
}

TEST_CASE(
    "[0008-CA-14] a name that came from outside is only a text in the Inspector: with ? where it is not "
    "UTF-8, and whole when it means something to ImGui") {
    MapShell tool({});
    tool.Apply({Player(kOther, "Jo\xE3o\xFF", {140, 120})});
    CHECK(HasLine(ShownWith(tool, kOther), "Jogador: Jo?o?"));
    for (const char* const name : {"%s%n%s%n", "%d%f", "a##b", "###c", "a\nb"}) {
        CAPTURE(name);
        tool.Apply({Player(kOther, name, {140, 120})});
        const std::string shown = std::string(name) == "a\nb" ? "a?b" : name;
        CHECK(HasLine(tool.ShownLines(), "Jogador: " + shown));
    }
    tool.Apply({Player(kOther, "", {140, 120})});
    CHECK(HasLine(tool.ShownLines(), "Jogador: sem nome"));
}

TEST_CASE(
    "[0008-CA-14] the Inspector follows an object that walks and is corrected, and shows nothing of one "
    "that left the view, nor of the next one with its id") {
    walking_world::WalkingWorld walks;
    MapShell tool = ToolOver(walks);
    walks.Tick({Hero(), Monster(kMonster, 14, {135, 124})});
    walks.GiveTheMap();
    CHECK(HasLine(ShownWith(tool, kMonster), "Parado na célula (135, 124)"));
    // The first step goes to the right.
    walks.Tick({WalkOfTheMonster()});
    CheckHas(tool.ShownLines(), {"Na célula (136, 124), indo à (137, 125)", "Direção: 3"});
    walks.Tick({world::PositionCorrected{.id = kMonster, .position = {135, 126}}});
    CHECK(HasLine(tool.ShownLines(), "Parado na célula (135, 126)"));

    walks.Tick({world::ObjectLeft{.id = kMonster}});
    CHECK(viewer_shell::Shows(tool.ShownText(), kGone));
    tool.Frame();
    CHECK_FALSE(tool.shell->Choice().Current().has_value());
    CHECK(HasLine(tool.ShownLines(), kNothing));
    // The server gives the id to another object, which nobody chose.
    walks.Tick({Monster(kMonster, 3, {10, 10})});
    CHECK(HasLine(tool.ShownLines(), kNothing));
    CHECK(walks.client.View().Objects().size() == 1);
}

TEST_CASE("[0010-CA-08] without the map of the character, the Inspector says that whoever the server walks "
          "stands in the last cell, turned to where the server said") {
    walking_world::WalkingWorld walks;
    MapShell tool = ToolOver(walks);
    walks.Tick({Hero(), Monster(kMonster, 14, {135, 124})});
    CheckHas(ShownWith(tool, kMonster), {"Parado na célula (135, 124)", "Direção: 3"});
    REQUIRE(walks.client.NeedsMapOfHero());
    walks.Tick({WalkOfTheMonster()});
    CheckHas(tool.ShownLines(), {"Parado na célula (137, 125)", "Direção: 6"});
}

TEST_CASE("[0008-CA-14] a cell and an object are never chosen together") {
    constexpr mu::assets::AttributeGridNumbers kMap{.folder = 1, .grid = 1};
    MapShell tool({map_test_cache::GridFile(kMap, 1, 1, {5})});
    tool.Apply({Player(kOther, "test1Dk", {0, 0})});
    tool.Open(kMap);
    CHECK(HasLine(ShownWith(tool, kOther), "Jogador: test1Dk"));
    CHECK_FALSE(tool.choice->Cell(tool.opening.Asked()).has_value());

    tool.Click(map_shell::MiddleOf(tool.view.Area()));
    const Lines cell = tool.ShownLines();
    CHECK(HasLine(cell, "Célula (0, 0)"));
    CHECK_FALSE(HasLine(cell, "Jogador: test1Dk"));

    const Lines object = ShownWith(tool, kOther);
    CHECK(HasLine(object, "Jogador: test1Dk"));
    CHECK_FALSE(HasLine(object, "Célula (0, 0)"));
}
