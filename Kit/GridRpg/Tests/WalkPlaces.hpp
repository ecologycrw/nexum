#pragma once

// What the tests of the walk and of its prediction share: the numbers of the test, which are not the ones of
// a game (INV-03), the paths made step by step and the places written as text.
//
// A place is written as "10,20>11,20 3/7": on the way from the cell (10, 20) to the cell (11, 20), with 3 of
// 7 walked. Whoever stands is only on a cell: "10,20".

#include <cstdint>
#include <string>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace walk_test {

inline constexpr nexum::gridrpg::StepLengths kLengths{.straight = 7, .diagonal = 10};
inline constexpr std::uint32_t kTick = 3;
inline constexpr nexum::gridrpg::GridCell kStart{.x = 10, .y = 20};

inline constexpr nexum::gridrpg::GridStep kEast{.x = 1, .y = 0};
inline constexpr nexum::gridrpg::GridStep kNorthEast{.x = 1, .y = 1};
inline constexpr nexum::gridrpg::GridStep kNorth{.x = 0, .y = 1};
inline constexpr nexum::gridrpg::GridStep kNorthWest{.x = -1, .y = 1};
inline constexpr nexum::gridrpg::GridStep kWest{.x = -1, .y = 0};
inline constexpr nexum::gridrpg::GridStep kSouthWest{.x = -1, .y = -1};
inline constexpr nexum::gridrpg::GridStep kSouth{.x = 0, .y = -1};
inline constexpr nexum::gridrpg::GridStep kSouthEast{.x = 1, .y = -1};

// The cells of a path, from `origin`, step by step.
[[nodiscard]] inline std::vector<nexum::gridrpg::GridCell>
PathFrom(nexum::gridrpg::GridCell origin, const std::vector<nexum::gridrpg::GridStep>& steps) {
    std::vector<nexum::gridrpg::GridCell> cells{origin};
    for (const nexum::gridrpg::GridStep step : steps) {
        cells.push_back(cells.back() + step);
    }
    return cells;
}

[[nodiscard]] inline std::string TextOf(nexum::gridrpg::GridCell cell) {
    return std::to_string(cell.x) + ',' + std::to_string(cell.y);
}

[[nodiscard]] inline std::string TextOf(const nexum::gridrpg::WalkPosition& position) {
    if (position.from == position.to) {
        // Whoever stands always has the same position, whatever the step that brought them.
        const bool stands = position == nexum::gridrpg::WalkPosition{.from = position.to, .to = position.to};
        return TextOf(position.to) + (stands ? "" : " with something walked");
    }
    return TextOf(position.from) + '>' + TextOf(position.to) + ' ' + std::to_string(position.walked) + '/' +
           std::to_string(position.length);
}

} // namespace walk_test
