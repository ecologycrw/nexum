#pragma once

// The eight directions of the MU, as the server numbers them: the same number says where a step of a walk
// goes and where an object is turned to (ObjectEntered::rotation and ObjectStartedWalking::rotation).
//
// The table comes from the knowledge center, base c405ae907 of the client and b53c704c6 of the server: the
// spec of the protocol of the M2 (section 8.1, "Direções do andar").

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::world {

// How many cells a direction goes along each axis of the map: -1, 0 or 1.
struct CellStep {
    std::int8_t x = 0;
    std::int8_t y = 0;

    friend constexpr bool operator==(CellStep, CellStep) noexcept = default;
};

// The step of each direction, by its number.
inline constexpr std::array<CellStep, 8> kDirectionSteps{{
    {.x = -1, .y = -1},
    {.x = 0, .y = -1},
    {.x = 1, .y = -1},
    {.x = 1, .y = 0},
    {.x = 1, .y = 1},
    {.x = 0, .y = 1},
    {.x = -1, .y = 1},
    {.x = -1, .y = 0},
}};

// The step of a direction that came from outside, or nothing for a number that is no direction (INV-12).
[[nodiscard]] constexpr std::optional<CellStep> StepOf(std::uint8_t direction) noexcept {
    return direction < kDirectionSteps.size() ? std::optional(kDirectionSteps[direction]) : std::nullopt;
}

// The number of the direction of a step between two cells, or nothing for one that does not go to a neighbor.
[[nodiscard]] constexpr std::optional<std::uint8_t> DirectionOf(nexum::gridrpg::GridStep step) noexcept {
    for (std::size_t direction = 0; direction < kDirectionSteps.size(); ++direction) {
        if (kDirectionSteps[direction].x == step.x && kDirectionSteps[direction].y == step.y) {
            return static_cast<std::uint8_t>(direction);
        }
    }
    return std::nullopt;
}

} // namespace mu::world
