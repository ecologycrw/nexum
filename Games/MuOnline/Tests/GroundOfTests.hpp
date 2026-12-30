#pragma once

// A map of the size of the ones of the MU, made in the test, with the numbers of the MU. The heights come
// from the examples of the knowledge center or from the test itself, never from a file of the game (INV-17).

#include <doctest/doctest.h>

#include <cstdint>
#include <utility>
#include <vector>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace ground_of_tests {

inline constexpr nexum::gridrpg::GridSize kMapSize{.columns = 256, .rows = 256};

// The middle of a cell, in the unit of the map.
[[nodiscard]] inline nexum::core::Vec2 MiddleOf(nexum::gridrpg::GridCell cell) {
    return {(static_cast<float>(cell.x) + 0.5F) * mu::ground::kHeightRules.cellSide,
            (static_cast<float>(cell.y) + 0.5F) * mu::ground::kHeightRules.cellSide};
}

// A level map to be changed, and then read by the rules of the MU.
class MapOfTests {
public:
    explicit MapOfTests(float height)
        : m_heights(kMapSize.CellCount(), height), m_attributes(kMapSize.CellCount()) {}

    void SetHeight(nexum::gridrpg::GridCell corner, float height) {
        m_heights.at(kMapSize.PlaceOf(corner)) = height;
    }

    // The four corners of a cell, in the order of the examples of the knowledge center: around it, from
    // (x, y) to (x + 1, y), (x + 1, y + 1) and (x, y + 1).
    void SetCell(nexum::gridrpg::GridCell cell, float corner, float alongX, float across, float alongY) {
        SetHeight(cell, corner);
        SetHeight({.x = cell.x + 1, .y = cell.y}, alongX);
        SetHeight({.x = cell.x + 1, .y = cell.y + 1}, across);
        SetHeight({.x = cell.x, .y = cell.y + 1}, alongY);
    }

    void SetAttribute(nexum::gridrpg::GridCell cell, std::uint8_t value) {
        m_attributes.at(kMapSize.PlaceOf(cell)) = value;
    }

    [[nodiscard]] nexum::gridrpg::HeightGrid Read() const {
        const auto attributes =
            nexum::gridrpg::AttributeGrid::FromValues(kMapSize.columns, kMapSize.rows, m_attributes);
        REQUIRE(attributes.has_value());
        auto grid = nexum::gridrpg::HeightGrid::FromHeights(*attributes, m_heights, mu::ground::kHeightRules);
        REQUIRE(grid.has_value());
        return *std::move(grid);
    }

private:
    std::vector<float> m_heights;
    std::vector<std::uint8_t> m_attributes;
};

} // namespace ground_of_tests
