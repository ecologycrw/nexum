#pragma once

// Which cells of a map have someone on them. It is a layer apart from the attributes of the map
// (AttributeGrid.hpp): the game clears it and marks it again at each tick, and it is never saved. Who counts
// is a rule of the game (INV-03).

#include <cstdint>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace nexum::gridrpg {

// How many people are on each cell. The memory is asked for once, when it is created (INV-13).
class OccupancyGrid {
public:
    // A grid of this size with nobody on it.
    explicit OccupancyGrid(GridSize size);

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }

    // Takes everyone out of the grid.
    void Clear() noexcept;

    // Says that there is one more person on the cell. A cell outside the grid marks nothing (INV-12): the
    // place of someone comes from the server.
    void Mark(GridCell cell) noexcept;

    // Takes one person out of the cell, such as whoever looks for a way and is not an obstacle to it. The
    // others who were marked there stay. A cell with nobody stays as it is.
    void Unmark(GridCell cell) noexcept;

    // Whether someone is marked on the cell. A cell outside the grid has nobody.
    [[nodiscard]] bool IsOccupied(GridCell cell) const noexcept;

private:
    GridSize m_size;
    // One count for each cell, which stops at the largest number that it holds.
    std::vector<std::uint16_t> m_people;
};

} // namespace nexum::gridrpg
