#pragma once

// What the attributes of the cells of a MU map mean, and the two rules that say whether a cell can be walked
// on: the one of the client and the one of the server, which do not agree on every cell. The rules are data
// for the grid of the kit (Nexum/GridRpg/Grid/AttributeGrid.hpp), which compares and counts without knowing
// what a bit is (INV-03).
//
// The bits, their names and the rules come from the knowledge center, base c405ae907 of the client and
// b53c704c6 of the server: its spec of the terrain attributes ("Estrutura", for the bits, and section 5, for
// how each side reads them) and its spec of the protocol of M2 (section 8.2, what the server checks and how
// the client looks for a path).

#include <cstdint>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::world {

// The bits of the attribute of a cell, by the names of the knowledge center ("Estrutura"). A cell may have
// several of them, and a cell with none is common ground. The file of a map gives only the ones up to 0x40:
// its reading refuses a cell of 0x80 or more.
inline constexpr std::uint8_t kSafeZone = 0x01;
// The mark of a character. The client clears it in the whole map at each frame, before marking the living
// characters, so the one that comes from the file of a map has no effect on it.
inline constexpr std::uint8_t kCharacterMark = 0x02;
inline constexpr std::uint8_t kNoPassage = 0x04;
inline constexpr std::uint8_t kNoGround = 0x08;
inline constexpr std::uint8_t kWater = 0x10;
inline constexpr std::uint8_t kAction = 0x20;
inline constexpr std::uint8_t kSpecialHeight = 0x40;
inline constexpr std::uint8_t kHighCamera = 0x80;

// The rule of the client for the attribute that the file of a map gives (section 5 and section 8.2,
// "Bloqueio"): it leaves out the bits of the action, of the special height and of the high camera, and what
// is left has to be less than 2. The mark of a character is left out too, because the client clears the one
// of the file ("Estrutura"): the characters of the session are not in the file, and are not in this rule.
inline constexpr nexum::gridrpg::WalkRule kClientWalkRule{
    .ignoredBits = kCharacterMark | kAction | kSpecialHeight | kHighCamera, .firstBlocked = 2};

// The rule of the server (section 5 and section 8.2, "O que o servidor confere"): only the whole values 0 and
// 1 can be walked on, so every bit but the safe zone blocks. It lets nothing through that the client's does
// not, and a step on a cell that only the client lets through comes back corrected or cut short.
inline constexpr nexum::gridrpg::WalkRule kServerWalkRule{.ignoredBits = 0, .firstBlocked = 2};

// Whether only the client lets a cell with this value be walked on.
[[nodiscard]] constexpr bool OnlyClientWalks(std::uint8_t value) noexcept {
    return kClientWalkRule.Allows(value) && !kServerWalkRule.Allows(value);
}

} // namespace mu::world
