#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace nexum::gridrpg {

OccupancyGrid::OccupancyGrid(GridSize size) : m_size(size), m_people(size.CellCount()) {}

void OccupancyGrid::Clear() noexcept {
    std::ranges::fill(m_people, std::uint16_t{0});
}

void OccupancyGrid::Mark(GridCell cell) noexcept {
    if (!m_size.Contains(cell)) {
        return;
    }
    std::uint16_t& people = m_people[m_size.PlaceOf(cell)];
    if (people < std::numeric_limits<std::uint16_t>::max()) {
        ++people;
    }
}

void OccupancyGrid::Unmark(GridCell cell) noexcept {
    if (IsOccupied(cell)) {
        --m_people[m_size.PlaceOf(cell)];
    }
}

bool OccupancyGrid::IsOccupied(GridCell cell) const noexcept {
    return m_size.Contains(cell) && m_people[m_size.PlaceOf(cell)] != 0;
}

} // namespace nexum::gridrpg
