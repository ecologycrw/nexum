#pragma once

// Which cells of a map have someone on them. It is a layer apart from the attributes of the map
// (AttributeGrid.hpp): the game clears it and marks it again at each tick, and it is never saved. Who counts
// is a rule of the game (INV-03).

#include <cstdint>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace nexum::gridrpg {

// One mark for each cell. The memory is asked for once, when it is created (INV-13).
class OccupancyGrid {
public:
    // A grid of this size with nobody on it.
    explicit OccupancyGrid(GridSize size);

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }

    // Takes everyone out of the grid.
    void Clear() noexcept;

    // Says that there is someone on the cell. A cell outside the grid marks nothing (INV-12): the place of
    // someone comes from the server.
    void Mark(GridCell cell) noexcept;

    // Whether someone was marked on the cell since the last Clear. A cell outside the grid has nobody.
    [[nodiscard]] bool IsOccupied(GridCell cell) const noexcept;

private:
    GridSize m_size;
    // 1 for a cell with someone and 0 for the others.
    std::vector<std::uint8_t> m_marks;
};

} // namespace nexum::gridrpg
