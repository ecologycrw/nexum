#pragma once

// The grid of a map: one value from 0 to 255 for each cell, which says what the cell allows. The kit does not
// know what a value means. The game that uses it gives the rule of each question as data (INV-03), so the
// same grid answers the rules of any game.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace nexum::gridrpg {

// How a game tells, from the value of a cell, whether it can be walked on: the value, without the ignored
// bits, has to be less than the first one that blocks. A rule that nobody filled in lets nobody walk.
struct WalkRule {
    // The bits of a value that this rule does not look at.
    std::uint8_t ignoredBits = 0;
    // The first value that blocks. This one and every greater one block.
    std::uint8_t firstBlocked = 0;

    [[nodiscard]] constexpr bool Allows(std::uint8_t value) const noexcept {
        return (value & ~std::uint32_t{ignoredBits}) < firstBlocked;
    }
};

// The value of each cell of a map, as the file of the map gives it. No question asks for memory (INV-13).
class AttributeGrid {
public:
    // A grid of the values that came from elsewhere, such as a file: one for each cell, row by row, so the
    // cell (x, y) is the value y × columns + x. Returns an error when there are not exactly columns × rows of
    // them (INV-12). A side may be 0: that grid has no cells.
    [[nodiscard]] static core::Result<AttributeGrid> FromValues(std::uint16_t columns, std::uint16_t rows,
                                                                std::vector<std::uint8_t> values);

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }
    [[nodiscard]] std::uint16_t Columns() const noexcept { return m_size.columns; }
    [[nodiscard]] std::uint16_t Rows() const noexcept { return m_size.rows; }

    // The value of a cell, or nothing for a cell outside the grid.
    [[nodiscard]] std::optional<std::uint8_t> At(GridCell cell) const noexcept;

    // Whether the rule lets the cell be walked on. A cell outside the grid never is.
    [[nodiscard]] bool IsWalkable(GridCell cell, WalkRule rule) const noexcept;

    // How many cells the rule lets be walked on.
    [[nodiscard]] std::size_t CountWalkable(WalkRule rule) const noexcept;

private:
    AttributeGrid(GridSize size, std::vector<std::uint8_t> values) noexcept;

    GridSize m_size;
    std::vector<std::uint8_t> m_values;
};

} // namespace nexum::gridrpg
