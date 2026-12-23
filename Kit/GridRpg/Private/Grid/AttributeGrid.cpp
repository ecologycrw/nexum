#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

#include <algorithm>
#include <string>
#include <utility>

namespace nexum::gridrpg {

AttributeGrid::AttributeGrid(std::uint16_t columns, std::uint16_t rows,
                             std::vector<std::uint8_t> values) noexcept
    : m_columns(columns), m_rows(rows), m_values(std::move(values)) {}

core::Result<AttributeGrid> AttributeGrid::FromValues(std::uint16_t columns, std::uint16_t rows,
                                                      std::vector<std::uint8_t> values) {
    const std::size_t cells = std::size_t{columns} * rows;
    if (values.size() != cells) {
        return core::MakeError("a grid of " + std::to_string(columns) + " x " + std::to_string(rows) +
                               " needs " + std::to_string(cells) + " values, one for each cell, not " +
                               std::to_string(values.size()));
    }
    return AttributeGrid(columns, rows, std::move(values));
}

std::optional<std::uint8_t> AttributeGrid::At(GridCell cell) const noexcept {
    if (cell.x < 0 || cell.y < 0 || cell.x >= m_columns || cell.y >= m_rows) {
        return std::nullopt;
    }
    return m_values[(static_cast<std::size_t>(cell.y) * m_columns) + static_cast<std::size_t>(cell.x)];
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
