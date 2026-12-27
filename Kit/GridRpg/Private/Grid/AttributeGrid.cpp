#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace nexum::gridrpg {

AttributeGrid::AttributeGrid(GridSize size, std::vector<std::uint8_t> values) noexcept
    : m_size(size), m_values(std::move(values)) {}

core::Result<AttributeGrid> AttributeGrid::FromValues(std::uint16_t columns, std::uint16_t rows,
                                                      std::vector<std::uint8_t> values) {
    const GridSize size{.columns = columns, .rows = rows};
    const std::size_t cells = size.CellCount();
    if (values.size() != cells) {
        return core::MakeError("a grid of " + std::to_string(columns) + " x " + std::to_string(rows) +
                               " needs " + std::to_string(cells) + " values, one for each cell, not " +
                               std::to_string(values.size()));
    }
    return AttributeGrid(size, std::move(values));
}

std::optional<std::uint8_t> AttributeGrid::At(GridCell cell) const noexcept {
    if (!m_size.Contains(cell)) {
        return std::nullopt;
    }
    return m_values[m_size.PlaceOf(cell)];
}

bool AttributeGrid::IsWalkable(GridCell cell, WalkRule rule) const noexcept {
    const std::optional<std::uint8_t> value = At(cell);
    return value.has_value() && rule.Allows(*value);
}

std::size_t AttributeGrid::CountWalkable(WalkRule rule) const noexcept {
    return static_cast<std::size_t>(
        std::ranges::count_if(m_values, [rule](std::uint8_t value) { return rule.Allows(value); }));
}

} // namespace nexum::gridrpg
