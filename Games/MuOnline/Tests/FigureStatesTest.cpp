// The states of the figures with the data file of the repository, Games/MuOnline/Data/characters.json (CA-06
// of slice 6): the action of each class in each state, the same for each of its forms, the states of the
// Skeleton, and the speed and the end that each state plays. The tables below are written from the spec of
// the animations of the knowledge center apart from the file (sections 3, 3.2, 3.3, 8.3 and 8.5; the plan of
// slice 6, "Suficiência das descrições"), so a number typed wrong in the file, or a rule that takes the wrong
// one, fails here.
#include <array>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iterator>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

#include <doctest/doctest.h>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/FigureStates.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"

using mu::characters::CharactersData;
using mu::characters::ClassStates;
using mu::characters::FigureState;
using mu::characters::MonsterStates;
using mu::characters::ReadCharactersData;
using mu::characters::SpeedBonus;
using nexum::animation::ClipEnd;

namespace {

// The text of a file, as it is on the disk.
[[nodiscard]] std::string FileText(const char* path) {
    std::ifstream input(path, std::ios::binary);
    REQUIRE_MESSAGE(input.good(), "could not open ", path);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

// The data of the file of the repository, which the reader accepts.
[[nodiscard]] CharactersData RepositoryData() {
    const std::string text = FileText(NEXUM_CHARACTERS_FILE);
    auto data = ReadCharactersData(text);
    INFO("the reason: ", data ? std::string() : data.error().message);
    REQUIRE(data.has_value());
    return std::move(*data);
}

// The place of a class in the data, by its id.
[[nodiscard]] std::size_t ClassIndex(const CharactersData& data, std::string_view id) {
    for (std::size_t index = 0; index < data.classes.size(); ++index) {
        if (data.classes[index].id == id) {
            return index;
        }
    }
    FAIL("no class ", id);
    return 0;
}

// The place of a monster in the data, by its number on the server.
[[nodiscard]] std::size_t MonsterIndex(const CharactersData& data, std::uint16_t number) {
    for (std::size_t index = 0; index < data.monsters.size(); ++index) {
        if (data.monsters[index].number == number) {
            return index;
        }
    }
    FAIL("no monster ", number);
    return 0;
}

// The names of the states of a character, in the order of ClassState.
constexpr std::array<std::string_view, mu::characters::kClassStateCount> kClassStateNames{
    "Parado", "Andar", "Correr", "Soco", "Dano", "Morte"};

using ClassActions = std::array<std::uint16_t, mu::characters::kClassStateCount>;

// A row of the table of section 3.3 of the spec of the animations, outside the Chaos Castle: the class, its
// forms (the class and its evolutions, as the row names them) and its action in each state, in the order of
// ClassState: idle, walk, run, punch, shock and death.
struct ExpectedClass {
    std::string_view id;
    std::array<std::string_view, 3> forms;
    ClassActions actions;
};
constexpr std::array<ExpectedClass, 7> kClasses{{
    {"dark-wizard", {"Dark Wizard", "Soul Master", "Grand Master"}, {1, 15, 25, 38, 230, 231}},
    {"dark-knight", {"Dark Knight", "Blade Knight", "Blade Master"}, {1, 15, 25, 38, 230, 231}},
    {"fairy-elf", {"Fairy Elf", "Muse Elf", "High Elf"}, {2, 16, 25, 38, 230, 231}},
    {"magic-gladiator", {"Magic Gladiator", "Duel Master", ""}, {1, 15, 25, 38, 230, 231}},
    {"dark-lord", {"Dark Lord", "Lord Emperor", ""}, {1, 15, 25, 38, 230, 231}},
    {"summoner", {"Summoner", "Bloody Summoner", "Dimension Master"}, {3, 16, 25, 38, 230, 231}},
    {"rage-fighter", {"Rage Fighter", "Fist Master", ""}, {283, 15, 25, 38, 230, 231}},
}};

// The actions that the states give, in their order.
template <std::size_t Count>
[[nodiscard]] std::array<std::uint16_t, Count> ActionsOf(std::span<const FigureState> states) {
    REQUIRE(states.size() == Count);
    std::array<std::uint16_t, Count> actions{};
    for (std::size_t index = 0; index < Count; ++index) {
        actions[index] = states[index].action;
    }
    return actions;
}

// The names of the states, in their order.
template <std::size_t Count>
[[nodiscard]] std::array<std::string_view, Count> NamesOf(std::span<const FigureState> states) {
    REQUIRE(states.size() == Count);
    std::array<std::string_view, Count> names{};
    for (std::size_t index = 0; index < Count; ++index) {
        names[index] = states[index].name;
    }
    return names;
}

// How a state plays: its action, its speed, its end and the bonus that does not enter the speed.
struct ExpectedPlay {
    std::uint16_t action;
    float speed;
    ClipEnd end;
    SpeedBonus bonus;
};

void CheckPlay(const FigureState& state, const ExpectedPlay& expected) {
    CAPTURE(state.name);
    CHECK(state.action == expected.action);
    CHECK(state.timing.speed == expected.speed);
    CHECK(state.timing.end == expected.end);
    CHECK(state.bonus == expected.bonus);
}

} // namespace

TEST_CASE(
    "[0006-CA-06] each class of the characters file of the repository plays, in each state, the action of "
    "the table of the knowledge center") {
    const CharactersData data = RepositoryData();
    for (const ExpectedClass& expected : kClasses) {
        CAPTURE(expected.id);
        const auto states = ClassStates(data, ClassIndex(data, expected.id));
        CHECK(NamesOf<mu::characters::kClassStateCount>(states.States()) == kClassStateNames);
        CHECK(ActionsOf<mu::characters::kClassStateCount>(states.States()) == expected.actions);
    }
}

TEST_CASE(
    "[0006-CA-06] each of the 18 forms of the characters file of the repository plays the actions of the "
    "row of its class, so the evolution changes no choice") {
    const CharactersData data = RepositoryData();
    std::size_t forms = 0;
    for (std::size_t index = 0; index < data.classes.size(); ++index) {
        const auto states = ClassStates(data, index);
        const auto actions = ActionsOf<mu::characters::kClassStateCount>(states.States());
        for (const auto& form : data.classes[index].forms) {
            CAPTURE(form.name);
            // The row of section 3.3 that names the form.
            const ExpectedClass* row = nullptr;
            for (const ExpectedClass& expected : kClasses) {
                for (std::string_view name : expected.forms) {
                    if (!name.empty() && name == form.name) {
                        row = &expected;
                    }
                }
            }
            REQUIRE(row != nullptr);
            CHECK(actions == row->actions);
            ++forms;
        }
    }
    CHECK(forms == 18);
}

TEST_CASE(
    "[0006-CA-06] the states of a class of the characters file of the repository play the speed and the "
    "end of their action, with the walk and the run at the speeds of the class") {
    const CharactersData data = RepositoryData();
    const auto& elf = data.classes[ClassIndex(data, "fairy-elf")];

    // The spec of the animations, section 3: the idle of the Elf (2, 0,28), the punch (38, 0,60 plus the
    // bonus A of section 3.1, which does not enter), the shock (230, 0,40) and the death (231, 0,45, which
    // stops at the end); section 3.2: the walk (16) and the run (25) at 0,33 and 0,34, in place of the 0,30
    // of the actions; and the examples of section 3.3 (the Elf idle at 0,28 and dying at 0,45, stopping at
    // the end).
    const auto elfFigure = ClassStates(data, ClassIndex(data, "fairy-elf"));
    const auto elfStates = elfFigure.States();
    REQUIRE(elfStates.size() == mu::characters::kClassStateCount);
    CheckPlay(elfStates[0], {2, 0.28F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(elfStates[1], {16, 0.33F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(elfStates[2], {25, 0.34F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(elfStates[3], {38, 0.60F, ClipEnd::Repeat, SpeedBonus::Attack});
    CheckPlay(elfStates[4], {230, 0.40F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(elfStates[5], {231, 0.45F, ClipEnd::StopAtEnd, SpeedBonus::None});

    // The speed of the walk and of the run comes from the class, the action and the end from the action.
    CHECK(elfStates[1].speedSource == elf.source);
    CHECK(elfStates[2].speedSource == elf.source);
    for (const FigureState& state : elfStates) {
        CAPTURE(state.name);
        bool listed = false;
        for (const auto& action : data.playerActions) {
            if (action.action == state.action) {
                CHECK(state.actionSource == action.source);
                listed = true;
            }
        }
        CHECK(listed);
    }
    CHECK(elfStates[0].speedSource == elfStates[0].actionSource);
    CHECK(elfStates[5].speedSource == elfStates[5].actionSource);

    // Section 3.2 and the examples of section 3.3: the Rage Fighter walks at 0,32 and runs at 0,28, and
    // stands in its own idle (283, 0,16); the Summoner stands in the 3, at 0,24.
    const auto fighter = ClassStates(data, ClassIndex(data, "rage-fighter"));
    const auto fighterStates = fighter.States();
    REQUIRE(fighterStates.size() == mu::characters::kClassStateCount);
    CheckPlay(fighterStates[0], {283, 0.16F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(fighterStates[1], {15, 0.32F, ClipEnd::Repeat, SpeedBonus::None});
    CheckPlay(fighterStates[2], {25, 0.28F, ClipEnd::Repeat, SpeedBonus::None});
    const auto summoner = ClassStates(data, ClassIndex(data, "summoner"));
    const auto summonerStates = summoner.States();
    REQUIRE(summonerStates.size() == mu::characters::kClassStateCount);
    CheckPlay(summonerStates[0], {3, 0.24F, ClipEnd::Repeat, SpeedBonus::None});
}

TEST_CASE(
    "[0006-CA-06] the Skeleton of the characters file of the repository has the states of the body of the "
    "knowledge center, at the speeds of the player and of the class of the wizard") {
    const CharactersData data = RepositoryData();
    const auto skeleton = MonsterStates(data, MonsterIndex(data, 14));
    const auto states = skeleton.States();

    // The spec of the animations, section 8.5: idle 4 and, in the safe zone, 1; the walk 17 and the run 26
    // at the speeds of the class of the wizard, 0,33 and 0,34 (section 3.2); the two attacks 39 and 40 at
    // 0,25 plus the bonus A, which does not enter; the shock 230 at 0,40; and the appearance 229 at 0,32,
    // which stops at the end. The Skeleton has no death: it leaves at once.
    constexpr std::array<std::string_view, mu::characters::kBodyStateCount> kNames{
        "Parado", "Parado na zona segura", "Andar", "Correr", "Ataque 1", "Ataque 2", "Dano", "Aparecer"};
    CHECK(NamesOf<mu::characters::kBodyStateCount>(states) == kNames);
    const std::array<ExpectedPlay, mu::characters::kBodyStateCount> expected{{
        {4, 0.26F, ClipEnd::Repeat, SpeedBonus::None},
        {1, 0.28F, ClipEnd::Repeat, SpeedBonus::None},
        {17, 0.33F, ClipEnd::Repeat, SpeedBonus::None},
        {26, 0.34F, ClipEnd::Repeat, SpeedBonus::None},
        {39, 0.25F, ClipEnd::Repeat, SpeedBonus::Attack},
        {40, 0.25F, ClipEnd::Repeat, SpeedBonus::Attack},
        {230, 0.40F, ClipEnd::Repeat, SpeedBonus::None},
        {229, 0.32F, ClipEnd::StopAtEnd, SpeedBonus::None},
    }};
    REQUIRE(states.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CheckPlay(states[index], expected[index]);
    }
    const auto& wizard = data.classes[ClassIndex(data, "dark-wizard")];
    CHECK(states[2].speedSource == wizard.source);
    CHECK(states[3].speedSource == wizard.source);
    CHECK(states[0].speedSource == states[0].actionSource);
}

TEST_CASE("the monsters of the characters file of the repository play the 7 actions of the cycle of their "
          "monster model, with its speed and end") {
    const CharactersData data = RepositoryData();

    // The cycle of section 8 of the spec of the animations: the actions 0 to 6 are idle, the second idle, the
    // walk, the two attacks, the shock and the death.
    constexpr std::array<std::string_view, mu::characters::kMonsterActionCount> kNames{
        "Parado", "Parado 2", "Andar", "Ataque 1", "Ataque 2", "Dano", "Morte"};
    constexpr std::array<std::uint16_t, mu::characters::kMonsterActionCount> kActions{0, 1, 2, 3, 4, 5, 6};
    for (std::size_t index = 0; index < data.monsters.size(); ++index) {
        if (data.monsters[index].number == 14) {
            continue;
        }
        CAPTURE(data.monsters[index].name);
        const auto monster = MonsterStates(data, index);
        CHECK(NamesOf<mu::characters::kMonsterActionCount>(monster.States()) == kNames);
        CHECK(ActionsOf<mu::characters::kMonsterActionCount>(monster.States()) == kActions);
    }

    // Section 8.3: the Assassin keeps the speeds of the default but its second idle, 0,35, and stops at the
    // end of the second idle and of the death (section 8.5); the Spider walks at 1,2; the Giant plays each
    // action but the death at its own speed. The monster models have no bonus.
    const auto assassinFigure = MonsterStates(data, MonsterIndex(data, 21));
    const auto assassin = assassinFigure.States();
    REQUIRE(assassin.size() == mu::characters::kMonsterActionCount);
    const std::array<ExpectedPlay, mu::characters::kMonsterActionCount> expected{{
        {0, 0.25F, ClipEnd::Repeat, SpeedBonus::None},
        {1, 0.35F, ClipEnd::StopAtEnd, SpeedBonus::None},
        {2, 0.34F, ClipEnd::Repeat, SpeedBonus::None},
        {3, 0.33F, ClipEnd::Repeat, SpeedBonus::None},
        {4, 0.33F, ClipEnd::Repeat, SpeedBonus::None},
        {5, 0.5F, ClipEnd::Repeat, SpeedBonus::None},
        {6, 0.55F, ClipEnd::StopAtEnd, SpeedBonus::None},
    }};
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CheckPlay(assassin[index], expected[index]);
    }
    const auto spider = MonsterStates(data, MonsterIndex(data, 3));
    CheckPlay(spider.States()[2], {2, 1.2F, ClipEnd::Repeat, SpeedBonus::None});
    const auto giant = MonsterStates(data, MonsterIndex(data, 7));
    CheckPlay(giant.States()[0], {0, 0.175F, ClipEnd::Repeat, SpeedBonus::None});

    // The sources of the action and of the speed of a monster are those of its monster model.
    const auto* place =
        std::get_if<mu::characters::MonsterModelIndex>(&data.monsters[MonsterIndex(data, 21)].figure);
    REQUIRE(place != nullptr);
    const auto& model = data.monsterModels[place->index];
    CHECK(assassin[1].actionSource == model.source);
    CHECK(assassin[1].speedSource == model.source);
}
