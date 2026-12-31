#include "Mu/Ground/GroundCells.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <string>
#include <string_view>

#include "Mu/CellText.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::ground {

namespace {

using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;

[[nodiscard]] std::string TextOf(GridSize size) {
    return std::to_string(size.columns) + " x " + std::to_string(size.rows);
}

[[nodiscard]] nexum::core::Result<void> CheckLayer(GridSize size, std::span<const std::uint8_t> layer,
                                                   std::string_view name) {
    if (layer.size() != size.CellCount()) {
        return nexum::core::MakeError("the " + std::string(name) + " of the ground has " +
                                      std::to_string(layer.size()) + " numbers, and a map of " +
                                      TextOf(size) + " needs " + std::to_string(size.CellCount()));
    }
    return {};
}

[[nodiscard]] nexum::core::Result<void> CheckLayers(const GroundLayers& layers) {
    struct Named {
        std::string_view name;
        std::span<const std::uint8_t> layer;
    };
    for (const Named& each : {Named{"lower layer", layers.lower}, Named{"upper layer", layers.upper},
                              Named{"blend", layers.blend}}) {
        if (auto checked = CheckLayer(layers.size, each.layer, each.name); !checked) {
            return checked;
        }
    }
    return {};
}

} // namespace

std::optional<CellSurface> SurfaceOf(const GroundLayers& layers, GridCell cell) noexcept {
    const GridSize size = layers.size;
    NEXUM_ASSERT(layers.lower.size() == size.CellCount());
    NEXUM_ASSERT(layers.upper.size() == size.CellCount());
    NEXUM_ASSERT(layers.blend.size() == size.CellCount());
    // The cell first: the one across from it has a name only when it is one of the map.
    if (!size.Contains(cell) || !size.Contains({.x = cell.x + 1, .y = cell.y + 1})) {
        return std::nullopt;
    }
    const std::size_t place = size.PlaceOf(cell);
    const std::size_t nextRow = place + size.columns;
    const auto [least, most] = std::ranges::minmax(std::array{
        layers.blend[place], layers.blend[place + 1], layers.blend[nextRow], layers.blend[nextRow + 1]});
    const std::uint8_t lower = layers.lower[place];
    const std::uint8_t upper = layers.upper[place];
    CellSurface surface{.hasGround = true};
    if (least == kWholeBlend) {
        surface.baseTexture = upper;
        return surface;
    }
    surface.baseTexture = lower;
    surface.baseMoves = lower == kWaterTexture;
    if (most > 0 && upper != kNoUpperTexture) {
        surface.topTexture = upper;
        surface.topMoves = surface.baseMoves && upper == kWaterTexture;
    }
    return surface;
}

nexum::core::Result<std::vector<CellSurface>> SurfacesOf(const GroundLayers& layers,
                                                         const nexum::gridrpg::AttributeGrid& attributes) {
    if (auto checked = CheckLayers(layers); !checked) {
        return tl::unexpected(checked.error());
    }
    const GridSize size = layers.size;
    if (attributes.Size() != size) {
        return nexum::core::MakeError("the attributes are of a map of " + TextOf(attributes.Size()) +
                                      " cells, and the ground is of one of " + TextOf(size));
    }
    std::vector<CellSurface> surfaces(size.CellCount());
    for (std::int32_t y = 0; y < size.rows; ++y) {
        for (std::int32_t x = 0; x < size.columns; ++x) {
            const GridCell cell{.x = x, .y = y};
            const std::optional<CellSurface> surface = SurfaceOf(layers, cell);
            if (!surface || !HasGround(attributes.At(cell).value_or(world::kNoGround))) {
                continue;
            }
            const std::uint8_t last = std::max(surface->baseTexture, surface->topTexture.value_or(0));
            if (last >= kGroundTextureCount) {
                return nexum::core::MakeError(
                    "the cell " + CellText(cell) + " of the ground has the texture " + std::to_string(last) +
                    ", and the game has only " + std::to_string(kGroundTextureCount) + " of them, from 0");
            }
            surfaces[size.PlaceOf(cell)] = *surface;
        }
    }
    return surfaces;
}

nexum::core::Vec2 TextureStepOf(nexum::render::TextureSize original) noexcept {
    if (original.width == 0 || original.height == 0) {
        return {};
    }
    return {static_cast<float>(double{kTexelsPerCell} / original.width),
            static_cast<float>(double{kTexelsPerCell} / original.height)};
}

} // namespace mu::ground
