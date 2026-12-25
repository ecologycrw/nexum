#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"

#include <algorithm>

namespace nexum::gridrpg {

OccupancyGrid::OccupancyGrid(GridSize size) : m_size(size), m_marks(size.CellCount()) {}

void OccupancyGrid::Clear() noexcept {
    std::ranges::fill(m_marks, std::uint8_t{0});
}

void OccupancyGrid::Mark(GridCell cell) noexcept {
    if (m_size.Contains(cell)) {
        m_marks[m_size.PlaceOf(cell)] = 1;
    }
}

bool OccupancyGrid::IsOccupied(GridCell cell) const noexcept {
    return m_size.Contains(cell) && m_marks[m_size.PlaceOf(cell)] != 0;
}

} // namespace nexum::gridrpg
