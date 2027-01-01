#pragma once

// A map of the size of the ones of the MU, made in the test, with the numbers of the MU. The heights come
// from the examples of the knowledge center or from the test itself, never from a file of the game (INV-17).

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"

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

    // One for each corner, row by row from y = 0.
    [[nodiscard]] const std::vector<float>& Heights() const { return m_heights; }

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

// The textures of a map, to be changed: the first one everywhere, with none over it.
class LayersOfTests {
public:
    void SetTextures(nexum::gridrpg::GridCell cell, std::uint8_t lower, std::uint8_t upper) {
        m_lower.at(kMapSize.PlaceOf(cell)) = lower;
        m_upper.at(kMapSize.PlaceOf(cell)) = upper;
    }

    void SetBlend(nexum::gridrpg::GridCell corner, std::uint8_t blend) {
        m_blend.at(kMapSize.PlaceOf(corner)) = blend;
    }

    // The textures of a cell and how much the upper one covers at its four corners, in the order of
    // MapOfTests::SetCell.
    void SetCell(nexum::gridrpg::GridCell cell, std::uint8_t lower, std::uint8_t upper,
                 const std::array<std::uint8_t, 4>& blend) {
        SetTextures(cell, lower, upper);
        SetBlend(cell, blend[0]);
        SetBlend({.x = cell.x + 1, .y = cell.y}, blend[1]);
        SetBlend({.x = cell.x + 1, .y = cell.y + 1}, blend[2]);
        SetBlend({.x = cell.x, .y = cell.y + 1}, blend[3]);
    }

    // Only while these layers exist and do not change.
    [[nodiscard]] mu::ground::GroundLayers View() const {
        return {.size = kMapSize, .lower = m_lower, .upper = m_upper, .blend = m_blend};
    }

private:
    std::vector<std::uint8_t> m_lower = std::vector<std::uint8_t>(kMapSize.CellCount());
    std::vector<std::uint8_t> m_upper =
        std::vector<std::uint8_t>(kMapSize.CellCount(), mu::ground::kNoUpperTexture);
    std::vector<std::uint8_t> m_blend = std::vector<std::uint8_t>(kMapSize.CellCount());
};

// The four corners of a cell in the parts that the kit makes of a level map, in the order of
// MapOfTests::SetCell. The steps are how much of each texture a cell covers (mu::ground::TextureStepOf), by
// their numbers.
[[nodiscard]] inline std::vector<nexum::gridrpg::GroundCorner>
CornersOf(const LayersOfTests& layers, const std::vector<nexum::core::Vec2>& steps,
          nexum::gridrpg::GridCell cell) {
    const std::vector<std::uint8_t> nothing(kMapSize.CellCount());
    const auto attributes =
        nexum::gridrpg::AttributeGrid::FromValues(kMapSize.columns, kMapSize.rows, nothing);
    REQUIRE(attributes.has_value());
    const auto surfaces = mu::ground::SurfacesOf(layers.View(), *attributes);
    REQUIRE(surfaces.has_value());
    const auto parts = nexum::gridrpg::MakeGroundParts(
        MapOfTests(165.0F).Read(),
        {.surfaces = *surfaces, .topAlphas = layers.View().blend, .textureSteps = steps});
    REQUIRE(parts.has_value());
    for (const nexum::gridrpg::GroundPart& part : *parts) {
        for (std::size_t first = 0; first < part.corners.size(); first += 4) {
            if (part.corners[first].column == cell.x && part.corners[first].row == cell.y) {
                const auto start = part.corners.begin() + static_cast<std::ptrdiff_t>(first);
                return {start, start + 4};
            }
        }
    }
    FAIL("the cell is in no part");
    return {};
}

} // namespace ground_of_tests
