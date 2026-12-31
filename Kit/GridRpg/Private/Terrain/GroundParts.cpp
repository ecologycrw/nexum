#include "Nexum/GridRpg/Terrain/GroundParts.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <string_view>
#include <utility>

namespace nexum::gridrpg {

namespace {

constexpr std::size_t kCellCorners = 4;
constexpr std::size_t kMostCornersOfPart = std::size_t{kGroundPartSide} * kGroundPartSide * kCellCorners;

// From a cell to its four corners, in the order of GroundPart::corners.
constexpr std::array<GridStep, kCellCorners> kAroundCell{
    {{.x = 0, .y = 0}, {.x = 1, .y = 0}, {.x = 1, .y = 1}, {.x = 0, .y = 1}}};

[[nodiscard]] std::string TextOf(GridCell cell) {
    return "(" + std::to_string(cell.x) + ", " + std::to_string(cell.y) + ")";
}

[[nodiscard]] core::Result<void> CheckCount(GridSize size, std::size_t count, std::string_view what) {
    if (count != size.CellCount()) {
        return core::MakeError("a ground of " + std::to_string(size.columns) + " x " +
                               std::to_string(size.rows) + " needs " + std::to_string(size.CellCount()) +
                               " " + std::string(what) + ", not " + std::to_string(count));
    }
    return {};
}

[[nodiscard]] core::Result<void> CheckCover(GridSize size, const GroundCover& cover) {
    if (auto counted = CheckCount(size, cover.surfaces.size(), "surfaces, one for each cell"); !counted) {
        return counted;
    }
    if (auto counted = CheckCount(size, cover.topAlphas.size(), "alphas, one for each corner"); !counted) {
        return counted;
    }
    const auto wrong = std::ranges::find_if(cover.textureSteps, [](const core::Vec2& step) {
        return !std::isfinite(step.x) || !std::isfinite(step.y);
    });
    if (wrong != cover.textureSteps.end()) {
        return core::MakeError("the step of the texture " +
                               std::to_string(wrong - cover.textureSteps.begin()) +
                               " is not a finite number");
    }
    return {};
}

// The place of a corner of the map in the image of a texture. It is worked out in double, from the start of
// the map, and rounded once: the two cells beside a corner give it the same place.
[[nodiscard]] core::Vec2 PlaceIn(const core::Vec2& step, GridCell corner) noexcept {
    return {static_cast<float>(corner.x * double{step.x}), static_cast<float>(corner.y * double{step.y})};
}

// Makes the parts one after the other, from what was already checked.
class PartMaker {
public:
    PartMaker(const HeightGrid& heights, const GroundCover& cover) noexcept
        : m_heights(heights), m_size(heights.Size()), m_cover(cover) {}

    // The part that starts at this cell, which may have nothing to draw.
    [[nodiscard]] core::Result<GroundPart> Make(GridCell firstCell) const {
        GroundPart part{.firstCell = firstCell, .box = {}, .corners = {}};
        for (std::int32_t y = firstCell.y; y < firstCell.y + kGroundPartSide; ++y) {
            for (std::int32_t x = firstCell.x; x < firstCell.x + kGroundPartSide; ++x) {
                if (auto added = AddCell(part, {.x = x, .y = y}); !added) {
                    return tl::unexpected(added.error());
                }
            }
        }
        return part;
    }

private:
    // Adds the four corners of a cell that is drawn, and nothing for one that is not.
    [[nodiscard]] core::Result<void> AddCell(GroundPart& part, GridCell cell) const {
        const std::optional<CellGround> ground = m_heights.GroundOf(cell);
        if (!ground) {
            return {};
        }
        const CellSurface& surface = m_cover.surfaces[m_size.PlaceOf(cell)];
        if (!surface.hasGround) {
            return {};
        }
        const std::uint8_t top = surface.topTexture.value_or(surface.baseTexture);
        const std::uint8_t last = std::max(surface.baseTexture, top);
        if (last >= m_cover.textureSteps.size()) {
            return core::MakeError("the cell " + TextOf(cell) + " has the texture " + std::to_string(last) +
                                   ", and there are " + std::to_string(m_cover.textureSteps.size()) +
                                   " textures");
        }
        if (part.corners.empty()) {
            part.corners.reserve(kMostCornersOfPart);
        }
        const std::array<float, kCellCorners> heights{ground->corner, ground->cornerAlongX,
                                                      ground->cornerAcross, ground->cornerAlongY};
        for (std::size_t number = 0; number < kCellCorners; ++number) {
            AddCorner(part, surface, cell + kAroundCell.at(number), heights.at(number));
        }
        return {};
    }

    void AddCorner(GroundPart& part, const CellSurface& surface, GridCell corner, float height) const {
        const double side = m_heights.CellSide();
        const core::Vec3 position{static_cast<float>(corner.x * side), static_cast<float>(corner.y * side),
                                  height};
        const std::uint8_t top = surface.topTexture.value_or(surface.baseTexture);
        if (part.corners.empty()) {
            part.box = {.least = position, .most = position};
        }
        WorldBox& box = part.box;
        box.least = {std::min(box.least.x, position.x), std::min(box.least.y, position.y),
                     std::min(box.least.z, position.z)};
        box.most = {std::max(box.most.x, position.x), std::max(box.most.y, position.y),
                    std::max(box.most.z, position.z)};
        // The corner is one of the grid, whose sides fit in 16 bits.
        part.corners.push_back(GroundCorner{
            .position = position,
            .baseUv = PlaceIn(m_cover.textureSteps[surface.baseTexture], corner),
            .topUv = PlaceIn(m_cover.textureSteps[top], corner),
            .column = static_cast<std::uint16_t>(corner.x),
            .row = static_cast<std::uint16_t>(corner.y),
            .baseTexture = surface.baseTexture,
            .topTexture = top,
            .topAlpha = surface.topTexture ? m_cover.topAlphas[m_size.PlaceOf(corner)] : std::uint8_t{0},
            .baseMoves = surface.baseMoves,
            .topMoves = surface.topTexture && surface.topMoves});
    }

    const HeightGrid& m_heights;
    GridSize m_size;
    GroundCover m_cover;
};

} // namespace

core::Result<std::vector<GroundPart>> MakeGroundParts(const HeightGrid& heights, const GroundCover& cover) {
    const GridSize size = heights.Size();
    if (auto checked = CheckCover(size, cover); !checked) {
        return tl::unexpected(checked.error());
    }
    const PartMaker maker(heights, cover);
    std::vector<GroundPart> parts;
    for (std::int32_t y = 0; y < size.rows; y += kGroundPartSide) {
        for (std::int32_t x = 0; x < size.columns; x += kGroundPartSide) {
            auto part = maker.Make({.x = x, .y = y});
            if (!part) {
                return tl::unexpected(part.error());
            }
            if (!part->corners.empty()) {
                parts.push_back(*std::move(part));
            }
        }
    }
    return parts;
}

} // namespace nexum::gridrpg
