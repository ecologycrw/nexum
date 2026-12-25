#include "Mu/World/WalkCommand.hpp"

#include <limits>
#include <optional>
#include <string>

#include "Mu/World/Directions.hpp"

namespace mu::world {

using nexum::core::MakeError;
using nexum::core::Result;
using nexum::gridrpg::GridCell;

namespace {

// "(100, 113)".
[[nodiscard]] std::string TextOf(GridCell cell) {
    return "(" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ")";
}

// The cell as the server names it, whose numbers have a byte each, or nothing outside of them.
[[nodiscard]] std::optional<Cell> CellOf(GridCell cell) noexcept {
    constexpr std::int32_t kLast = std::numeric_limits<std::uint8_t>::max();
    if (cell.x < 0 || cell.y < 0 || cell.x > kLast || cell.y > kLast) {
        return std::nullopt;
    }
    return Cell{.x = static_cast<std::uint8_t>(cell.x), .y = static_cast<std::uint8_t>(cell.y)};
}

[[nodiscard]] tl::unexpected<nexum::core::Error> OutsideTheMap(GridCell cell) {
    return MakeError("the walk goes through the cell " + TextOf(cell) +
                     ", outside the cells from 0 to 255 of a map");
}

} // namespace

// Every request of the game passes here, so the text of an error is only built when there is one (INV-13).
Result<WalkCommand> WalkCommand::Through(std::span<const GridCell> cells) {
    if (cells.size() < 2) {
        return MakeError("the walk has no step");
    }
    const std::size_t steps = cells.size() - 1;
    if (steps > kMostSteps) {
        return MakeError("the walk has " + std::to_string(steps) + " steps, and the most is " +
                         std::to_string(kMostSteps));
    }
    const std::optional<Cell> source = CellOf(cells.front());
    if (!source) {
        return OutsideTheMap(cells.front());
    }
    WalkCommand command;
    command.m_source = *source;
    command.m_stepCount = steps;
    for (std::size_t step = 0; step < steps; ++step) {
        const GridCell from = cells[step];
        const GridCell to = cells[step + 1];
        if (!CellOf(to)) {
            return OutsideTheMap(to);
        }
        const std::optional<std::uint8_t> direction = DirectionOf({.x = to.x - from.x, .y = to.y - from.y});
        if (!direction) {
            return MakeError("the step " + std::to_string(step + 1) + " of the walk goes from " +
                             TextOf(from) + " to " + TextOf(to) + ", which is not a neighbor of it");
        }
        command.m_directions.at(step) = *direction;
    }
    return command;
}

} // namespace mu::world
