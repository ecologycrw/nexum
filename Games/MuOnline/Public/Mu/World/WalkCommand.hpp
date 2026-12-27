#pragma once

// The order to walk that the game gives to the server: the cell where the hero starts, and the direction of
// each step (Mu/World/Directions.hpp). It knows no packet, whose bytes are of Mu/Translate. As the events
// (Mu/World/WorldEvent.hpp), it is a plain value of fixed size, so holding one never asks for memory.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::world {

class WalkCommand {
public:
    // The server counts the steps of a request with 4 bits (protocol spec of the knowledge center,
    // docs/specs/protocolo/protocolo-106-3-m2.md, section 8). The requests of the game are shorter
    // (Mu/Rules/WalkNumbers.hpp).
    static constexpr std::size_t kMostSteps = 15;
    // The cells of the longest walk, counting the one where it starts.
    static constexpr std::size_t kMostCells = kMostSteps + 1;

    // The walk through these cells, from the one where the hero stands to the last one. What a
    // request cannot carry never becomes a command: a path without a step or with more than 15, a cell
    // outside 0 to 255, and a step to a cell that is not a neighbor are refused, with the reason (INV-12).
    [[nodiscard]] static nexum::core::Result<WalkCommand>
    Through(std::span<const nexum::gridrpg::GridCell> cells);

    // The walk that starts in `source` and takes these directions, as a recording keeps it
    // (Mu/Recording/Recording.hpp). It refuses what Through refuses, for the same reasons, and a number that
    // is no direction.
    [[nodiscard]] static nexum::core::Result<WalkCommand> Along(Cell source,
                                                                std::span<const std::uint8_t> directions);

    // The cell where the first step starts.
    [[nodiscard]] Cell Source() const noexcept { return m_source; }

    // The number of the direction of each step, in order: from 1 to 15 of them.
    [[nodiscard]] std::span<const std::uint8_t> Directions() const noexcept {
        return std::span(m_directions).first(m_stepCount);
    }

    // The cells that the walk goes through, from the one where it starts to the last one, written in `room`.
    [[nodiscard]] std::span<const nexum::gridrpg::GridCell>
    CellsIn(std::span<nexum::gridrpg::GridCell, kMostCells> room) const noexcept;

    friend bool operator==(const WalkCommand&, const WalkCommand&) = default;

private:
    WalkCommand() = default;

    Cell m_source;
    std::size_t m_stepCount = 0;
    std::array<std::uint8_t, kMostSteps> m_directions{};
};

} // namespace mu::world
