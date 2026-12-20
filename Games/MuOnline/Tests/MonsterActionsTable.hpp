#pragma once

// The table of section 8.3 of the spec of the animations of the knowledge center: for each of the 17 monster
// models of the M1, by its name in the cache (section 8.2), the keys (N) of each of its 7 actions and the
// ticks of its first loop from the frame 0. It is written from the section, apart from the data file. The
// test of the loops (FigureLoopsTest.cpp) plays each action with it, and the test of the real cache
// (RealCacheTest.cpp) compares the keys with those of the models that muimport converted.
//
// The rules of the table (sections 8.3 and 8.5): each action 2 locks the root and repeats, and no other
// action locks it; each action 6 stops at the end, and so does the second idle (1) of the Assassin, and only
// these. The cells with a star in the knowledge center take 1 tick more than N ÷ speed, because the frame
// sums in 32-bit floats: the second idle of the Hound, of the Spider, of the Goblin, of the Chain Scorpion,
// of the Worm and of the Ice Monster, and the walk of the Goblin.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Mu/Characters/CharactersData.hpp"

namespace monster_actions_table {

// A cell of the table: the keys of the action (N) and the ticks of its first loop.
struct MonsterCell {
    std::uint16_t keys;
    int ticks;
};

// A row of the table: the model in the cache and the cell of each of its 7 actions.
struct MonsterRow {
    std::string_view model;
    std::array<MonsterCell, mu::characters::kMonsterActionCount> cells;
    bool secondIdleStops = false;
};

// The only action of the monster models that locks the root.
inline constexpr std::size_t kLockedAction = 2;

// The rows of section 8.3, in its order.
inline constexpr std::array<MonsterRow, 17> kMonsterRows{{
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

// The row of the model in the cache `model`, or none.
[[nodiscard]] inline const MonsterRow* RowOf(std::string_view model) {
    for (const MonsterRow& row : kMonsterRows) {
        if (row.model == model) {
            return &row;
        }
    }
    return nullptr;
}

} // namespace monster_actions_table
