// The loops of the actions against the knowledge center (CA-05 of slice 6): with the speed and the end that
// each state plays, from the data file of the repository (FigureStates.hpp), and the keys of its action that
// the knowledge center counted, the advance of Engine/Animation, tick by tick from the frame 0 with the rules
// of the MU models (ModelAnimation.hpp), takes the ticks of the tables of the spec of the animations of the
// knowledge center: the 7 actions of the 17 monster models (section 8.3), with the loops that take 1 tick
// more because the frame sums in 32-bit floats, and the examples of the classes (section 3.3) and of the
// Skeleton (section 8.5). The keys, the lock of the root, the end and the ticks below are written from those
// sections apart from the file; the plan of slice 6, "Suficiência das descrições", has the examples.
//
// The knowledge center counts a loop as the ticks from the frame 0 until the frame reaches the period of an
// action that repeats (N, or N − 1 with the lock of the root), which takes it back to the start, or N in an
// action that stops at the end, where the frame stays at N − 0,01 (section 8.3, "Como os ticks foram
// contados").
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <string_view>
#include <variant>

#include <doctest/doctest.h>

#include "Mu/Assets/ModelAnimation.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/FigureStates.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "RepositoryCharacters.hpp"

using mu::assets::kModelClipRules;
using mu::characters::CharactersData;
using mu::characters::ClassState;
using mu::characters::ClassStates;
using mu::characters::FigureState;
using mu::characters::MonsterStates;
using nexum::animation::AdvanceCursor;
using nexum::animation::ClipCursor;
using nexum::animation::ClipEnd;
using nexum::animation::ClipTiming;
using repository_characters::ClassIndex;
using repository_characters::MonsterIndex;
using repository_characters::RepositoryData;

namespace {

// The most ticks that a loop is followed: the longest of the tables takes 150.
constexpr int kMostTicks = 1000;

// The frames are floats: 29,99 is the float nearest to it, within this.
constexpr double kFrameTolerance = 0.00001;

// How an action plays in the tables of the knowledge center: its number, its keys (N), whether it locks the
// root, how it ends and the ticks of its first loop from the frame 0.
struct ExpectedLoop {
    std::uint16_t action;
    std::uint16_t keys;
    bool lockRootXY;
    ClipEnd end;
    int ticks;
};

// How the clip of a state moves: at its speed and with its end, from the data file, with the keys and the
// lock of the root of the tables and the rules of the MU models.
[[nodiscard]] ClipTiming TimingOf(const FigureState& state, const ExpectedLoop& expected) {
    return {.keyCount = expected.keys,
            .lockRootXY = expected.lockRootXY,
            .end = state.timing.end,
            .endNotice = 0.0F,
            .rules = kModelClipRules};
}

// The first loop of a clip from the frame 0: the tick in which it finished, 0 if it did not in kMostTicks,
// and where it was then.
struct Loop {
    int ticks = 0;
    ClipCursor cursor;
};

[[nodiscard]] Loop FirstLoop(float speed, const ClipTiming& timing) {
    Loop loop;
    for (int tick = 1; tick <= kMostTicks; ++tick) {
        if (AdvanceCursor(loop.cursor, speed, timing)) {
            loop.ticks = tick;
            return loop;
        }
    }
    return loop;
}

// The state plays the action of the tables, with the end of the tables, and its first loop, by the advance of
// Engine/Animation, takes the ticks of the tables. An action that repeats is then back at the start, below
// its speed, and one that stops at the end stays at N − 0,01 at each tick that follows.
void CheckLoop(const FigureState& state, const ExpectedLoop& expected) {
    CAPTURE(state.name);
    CAPTURE(state.action);
    CAPTURE(state.timing.speed);
    CHECK(state.action == expected.action);
    CHECK(state.timing.end == expected.end);
    const ClipTiming timing = TimingOf(state, expected);
    const Loop loop = FirstLoop(state.timing.speed, timing);
    CHECK(loop.ticks == expected.ticks);
    if (expected.end == ClipEnd::Repeat) {
        CHECK(loop.cursor.frame < state.timing.speed);
        return;
    }
    const double stop = static_cast<double>(expected.keys) - 0.01;
    CHECK(std::abs(static_cast<double>(loop.cursor.frame) - stop) < kFrameTolerance);
    ClipCursor after = loop.cursor;
    CHECK(AdvanceCursor(after, state.timing.speed, timing));
    CHECK(after.frame == loop.cursor.frame);
}

// A cell of the table of section 8.3 of the spec of the animations: the keys of the action (N) and the ticks
// of its first loop.
struct MonsterCell {
    std::uint16_t keys;
    int ticks;
};

// A row of the table of section 8.3: the model in the cache (section 8.2) and the cell of each of its 7
// actions. Each action 2 locks the root and repeats; each action 6 stops at the end, and so does the second
// idle (1) of the Assassin, and only these (sections 8.3 and 8.5).
struct MonsterRow {
    std::string_view model;
    std::array<MonsterCell, mu::characters::kMonsterActionCount> cells;
    bool secondIdleStops = false;
};

// The rows of section 8.3, in its order. The cells with a star in the knowledge center take 1 tick more than
// N ÷ speed, because the frame sums in 32-bit floats: the second idle of the Hound, of the Spider, of the
// Goblin, of the Chain Scorpion, of the Worm and of the Ice Monster, and the walk of the Goblin.
constexpr std::array<MonsterRow, 17> kMonsterRows{{
    {"monster/monster01", {{{20, 80}, {30, 150}, {7, 18}, {9, 28}, {9, 28}, {13, 26}, {9, 17}}}},
    {"monster/monster02", {{{7, 28}, {15, 76}, {7, 18}, {9, 28}, {9, 28}, {13, 26}, {13, 24}}}},
    {"monster/monster03", {{{6, 24}, {30, 150}, {7, 9}, {7, 22}, {7, 22}, {7, 14}, {7, 13}}}},
    {"monster/monster10", {{{6, 24}, {6, 31}, {5, 4}, {7, 22}, {7, 22}, {7, 14}, {13, 24}}}},
    {"monster/monster05", {{{20, 80}, {20, 100}, {7, 18}, {12, 37}, {8, 25}, {20, 40}, {12, 22}}}},
    {"monster/monster06", {{{20, 115}, {20, 143}, {7, 26}, {8, 35}, {8, 35}, {20, 58}, {11, 20}}}},
    {"monster/monster20", {{{12, 48}, {12, 61}, {7, 11}, {6, 19}, {6, 19}, {7, 14}, {8, 15}}}},
    {"monster/monster21", {{{6, 24}, {6, 31}, {6, 13}, {6, 19}, {6, 19}, {6, 12}, {7, 13}}}},
    {"monster/monster22", {{{20, 80}, {20, 100}, {7, 12}, {6, 19}, {6, 19}, {6, 12}, {13, 24}}}},
    {"monster/monster23", {{{25, 100}, {25, 125}, {7, 18}, {6, 19}, {6, 19}, {6, 12}, {7, 13}}}},
    {"monster/monster24", {{{30, 120}, {30, 150}, {7, 18}, {6, 19}, {6, 19}, {6, 12}, {9, 17}}}},
    {"monster/monster25", {{{20, 80}, {20, 100}, {7, 18}, {7, 22}, {7, 22}, {6, 12}, {13, 24}}}},
    {"monster/monster26", {{{20, 115}, {20, 143}, {7, 26}, {6, 26}, {6, 26}, {6, 18}, {6, 11}}}},
    {"monster/monster18", {{{12, 48}, {12, 61}, {7, 12}, {9, 28}, {9, 28}, {13, 26}, {11, 20}}}},
    {"monster/monster16", {{{6, 24}, {6, 31}, {7, 18}, {7, 22}, {7, 22}, {7, 14}, {7, 13}}}},
    {"monster/monster15", {{{20, 80}, {10, 29}, {7, 18}, {7, 22}, {7, 22}, {7, 14}, {7, 13}}}, true},
    {"monster/monster19", {{{20, 80}, {20, 100}, {13, 36}, {8, 25}, {8, 25}, {8, 16}, {31, 57}}}},
}};

// How the action `action` of a row plays, from its cell and the rules of section 8.3.
[[nodiscard]] ExpectedLoop MonsterLoop(const MonsterRow& row, std::size_t action) {
    const bool stops = action == 6 || (action == 1 && row.secondIdleStops);
    return {.action = static_cast<std::uint16_t>(action),
            .keys = row.cells[action].keys,
            .lockRootXY = action == 2,
            .end = stops ? ClipEnd::StopAtEnd : ClipEnd::Repeat,
            .ticks = row.cells[action].ticks};
}

// The row of section 8.3 of the model in the cache `model`, or none.
[[nodiscard]] const MonsterRow* RowOf(std::string_view model) {
    for (const MonsterRow& row : kMonsterRows) {
        if (row.model == model) {
            return &row;
        }
    }
    return nullptr;
}

// The state `action` of the monster whose number on the server is `number`, as the tables give it.
void CheckMonsterAction(const CharactersData& data, std::uint16_t number, std::size_t action) {
    const std::size_t monster = MonsterIndex(data, number);
    CAPTURE(data.monsters[monster].name);
    const auto* place = std::get_if<mu::characters::MonsterModelIndex>(&data.monsters[monster].figure);
    REQUIRE(place != nullptr);
    const MonsterRow* row = RowOf(data.monsterModels[place->index].look.model);
    REQUIRE(row != nullptr);
    const auto figure = MonsterStates(data, monster);
    const auto states = figure.States();
    REQUIRE(states.size() == mu::characters::kMonsterActionCount);
    CheckLoop(states[action], MonsterLoop(*row, action));
}

// The state `state` of the class `id`, from the data file of the repository.
[[nodiscard]] FigureState ClassStateOf(const CharactersData& data, std::string_view id, ClassState state) {
    const auto figure = ClassStates(data, ClassIndex(data, id));
    const auto states = figure.States();
    REQUIRE(states.size() == mu::characters::kClassStateCount);
    return states[static_cast<std::size_t>(state)];
}

} // namespace

TEST_CASE(
    "[0006-CA-05] each of the 7 actions of the 17 monster models of the characters file of the repository "
    "takes the ticks of the table of the knowledge center") {
    const CharactersData data = RepositoryData();
    std::array<bool, kMonsterRows.size()> used{};
    std::size_t monsters = 0;
    for (std::size_t monster = 0; monster < data.monsters.size(); ++monster) {
        const auto* place = std::get_if<mu::characters::MonsterModelIndex>(&data.monsters[monster].figure);
        if (place == nullptr) {
            continue;
        }
        CAPTURE(data.monsters[monster].name);
        const std::string_view model = data.monsterModels[place->index].look.model;
        CAPTURE(model);
        const MonsterRow* row = RowOf(model);
        REQUIRE(row != nullptr);
        used[static_cast<std::size_t>(row - kMonsterRows.data())] = true;
        const auto figure = MonsterStates(data, monster);
        const auto states = figure.States();
        REQUIRE(states.size() == mu::characters::kMonsterActionCount);
        for (std::size_t action = 0; action < states.size(); ++action) {
            CheckLoop(states[action], MonsterLoop(*row, action));
        }
        ++monsters;
    }
    // The 20 monsters but the Skeleton, whose body has the actions of the player; the two Bull Fighters and
    // the two Goblins share a model, so each of the 17 rows plays.
    CHECK(monsters == 19);
    for (std::size_t row = 0; row < used.size(); ++row) {
        CAPTURE(kMonsterRows[row].model);
        CHECK(used[row]);
    }
}

TEST_CASE(
    "[0006-CA-05] the Hound takes 76 ticks and not 75 in its second idle because the frame sums in 32-bit "
    "floats as in the knowledge center") {
    const CharactersData data = RepositoryData();
    const std::size_t hound = MonsterIndex(data, 1);
    const auto figure = MonsterStates(data, hound);
    const FigureState& secondIdle = figure.States()[1];

    // Section 8.3: 15 ÷ 0,2 is 75, but 75 sums of 0,2 in floats give 14,99999, below 15, so the 76th tick
    // ends the loop.
    const ExpectedLoop expected{
        .action = 1, .keys = 15, .lockRootXY = false, .end = ClipEnd::Repeat, .ticks = 76};
    const ClipTiming timing = TimingOf(secondIdle, expected);
    ClipCursor cursor;
    for (int tick = 1; tick <= 75; ++tick) {
        CAPTURE(tick);
        REQUIRE_FALSE(AdvanceCursor(cursor, secondIdle.timing.speed, timing));
    }
    CHECK(cursor.frame < 15.0F);
    CHECK(std::abs(static_cast<double>(cursor.frame) - 14.99999) < kFrameTolerance);
    CHECK(AdvanceCursor(cursor, secondIdle.timing.speed, timing));
    CheckLoop(secondIdle, expected);
}

TEST_CASE("[0006-CA-05] the examples of the monsters of the plan take the ticks of the knowledge center") {
    const CharactersData data = RepositoryData();
    // The plan of slice 6, "Suficiência das descrições", from section 8.3 of the spec of the animations: the
    // Bull Fighter is back at the start of its first attack on the 28th tick; the Spider walks a stride in 4
    // ticks; the Ice Queen dies in 57 ticks; and, from section 8.5, the second idle of the Assassin stays at
    // 9,99 on the 29th tick.
    CheckMonsterAction(data, 0, 3);
    CheckMonsterAction(data, 3, 2);
    CheckMonsterAction(data, 25, 6);
    CheckMonsterAction(data, 21, 1);
}

TEST_CASE("[0006-CA-05] the examples of the classes of the knowledge center take their ticks with the speeds "
          "of the "
          "characters file of the repository") {
    const CharactersData data = RepositoryData();
    constexpr ClipEnd kRepeat = ClipEnd::Repeat;

    // The examples of section 3.3 of the spec of the animations, with the keys and the lock of its table:
    // - the Elf stands in the 2 (N = 6, with the lock, 0,28) a loop each 18 ticks;
    CheckLoop(ClassStateOf(data, "fairy-elf", ClassState::Idle), {2, 6, true, kRepeat, 18});
    // - the Elf dies in the 231 (N = 30, 0,45, stopping at the end): on the 67th tick of the action, the
    // frame
    //   stays at 29,99;
    CheckLoop(ClassStateOf(data, "fairy-elf", ClassState::Death), {231, 30, false, ClipEnd::StopAtEnd, 67});
    // - the Rage Fighter walks in the 15 (N = 7, with the lock, 0,32) a stride each 19 ticks, and runs in the
    //   25 (N = 7, with the lock, 0,28) a stride each 22 ticks;
    CheckLoop(ClassStateOf(data, "rage-fighter", ClassState::Walk), {15, 7, true, kRepeat, 19});
    CheckLoop(ClassStateOf(data, "rage-fighter", ClassState::Run), {25, 7, true, kRepeat, 22});
    // - the Dark Knight walks in the 15 at 0,33 a stride each 19 ticks;
    CheckLoop(ClassStateOf(data, "dark-knight", ClassState::Walk), {15, 7, true, kRepeat, 19});
    // - the Summoner stands in the 3 (N = 8, 0,24) a loop each 34 ticks, after 22 ticks in the 1 (N = 6,
    // 0,28)
    //   when it comes into view, a first loop that the viewer does not play: the 1 is the idle of the Dark
    //   Wizard, of the Dark Knight, of the Magic Gladiator and of the Dark Lord.
    CheckLoop(ClassStateOf(data, "summoner", ClassState::Idle), {3, 8, false, kRepeat, 34});
    for (const std::string_view id : {"dark-wizard", "dark-knight", "magic-gladiator", "dark-lord"}) {
        CAPTURE(id);
        CheckLoop(ClassStateOf(data, id, ClassState::Idle), {1, 6, false, kRepeat, 22});
    }
}

TEST_CASE(
    "[0006-CA-05] the Skeleton of the characters file of the repository stops its appearance on the 38th "
    "tick as the knowledge center counts") {
    const CharactersData data = RepositoryData();
    const auto figure = MonsterStates(data, MonsterIndex(data, 14));
    const auto states = figure.States();
    REQUIRE(states.size() == mu::characters::kBodyStateCount);
    // Section 8.5 of the spec of the animations: the appearance is the 229 of the player (N = 12, 0,32),
    // which stops at the end, without the lock, as the 4 actions of the player that stop at the end: it stops
    // on the 38th tick, at 11,99.
    CheckLoop(states[static_cast<std::size_t>(mu::characters::BodyState::Appear)],
              {229, 12, false, ClipEnd::StopAtEnd, 38});
}
