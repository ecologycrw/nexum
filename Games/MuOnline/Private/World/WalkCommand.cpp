#include "Mu/World/WalkCommand.hpp"

#include <array>
#include <limits>
#include <optional>
#include <string>

#include "Mu/World/Directions.hpp"

namespace mu::world {

using nexum::core::MakeError;
using nexum::core::Result;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridStep;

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

[[nodiscard]] GridCell Next(GridCell cell, CellStep way) noexcept {
    return cell + GridStep{.x = way.x, .y = way.y};
}

[[nodiscard]] tl::unexpected<nexum::core::Error> OutsideTheMap(GridCell cell) {
    return MakeError("the walk goes through the cell " + TextOf(cell) +
                     ", outside the cells from 0 to 255 of a map");
}

[[nodiscard]] tl::unexpected<nexum::core::Error> TooManySteps(std::size_t steps) {
    return MakeError("the walk has " + std::to_string(steps) + " steps, and the most is " +
                     std::to_string(WalkCommand::kMostSteps));
}

} // namespace

// Every request of the game passes here, so the text of an error is only built when there is one (INV-13).
Result<WalkCommand> WalkCommand::Through(std::span<const GridCell> cells) {
    if (cells.size() < 2) {
        return MakeError("the walk has no step");
    }
    const std::size_t steps = cells.size() - 1;
    if (steps > kMostSteps) {
        return TooManySteps(steps);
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

// Walks the directions into cells, which Through then checks: the rules of a walk are only there.
Result<WalkCommand> WalkCommand::Along(Cell source, std::span<const std::uint8_t> directions) {
    if (directions.size() > kMostSteps) {
        return TooManySteps(directions.size());
    }
    std::array<GridCell, kMostCells> cells{};
    cells.front() = GridCellOf(source);
    for (std::size_t step = 0; step < directions.size(); ++step) {
        const std::optional<CellStep> way = StepOf(directions[step]);
        if (!way) {
            return MakeError("the step " + std::to_string(step + 1) + " of the walk has the direction " +
                             std::to_string(directions[step]) + ", and the last one is " +
                             std::to_string(kDirectionSteps.size() - 1));
        }
        cells.at(step + 1) = Next(cells.at(step), *way);
    }
    return Through(std::span(cells).first(directions.size() + 1));
}

std::span<const GridCell> WalkCommand::CellsIn(std::span<GridCell, kMostCells> room) const noexcept {
    const std::span<const std::uint8_t> directions = Directions();
    room.front() = GridCellOf(m_source);
    for (std::size_t step = 0; step < directions.size(); ++step) {
        // Every direction of a command is one of the table.
        room[step + 1] = Next(room[step], kDirectionSteps[directions[step]]);
    }
    return room.first(directions.size() + 1);
}

} // namespace mu::world
