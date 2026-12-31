#pragma once

// What covers each cell of a map of the MU, for the ground of the kit (Nexum/GridRpg/Terrain): which of the
// two textures of the map is at the base, which one is over it, which of them move, and the cells without
// ground. The numbers are in GroundNumbers.hpp.
//
// "The spec" is the one of the ground of a map of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md), base c405ae907 of the client.

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace mu::ground {

// The textures of a map, as its file gives them and the tile grid of the cache keeps them
// (Nexum/Assets/TileField.hpp): in each of the three, one number for each cell, row by row from y = 0.
struct GroundLayers {
    nexum::gridrpg::GridSize size;
    std::span<const std::uint8_t> lower;
    // kNoUpperTexture where there is none.
    std::span<const std::uint8_t> upper;
    // How much the upper one covers at the first corner of the cell: from 0, nothing, to kWholeBlend.
    std::span<const std::uint8_t> blend;
};

// What covers a cell (the spec, section 3, and section 7 for what moves), as if the cell had ground: the
// layers do not say it (HasGround).
// - Where the upper texture is whole at the four corners, it is the base, and the lower one is not seen. By
//   the letter of the spec, this is so also where there is no upper texture. No map of the game has such a
//   cell, and SurfacesOf refuses it.
// - Everywhere else, the lower one is the base. The upper one goes over it when there is one and it covers
//   something at one of the corners, even when the two are the same.
// - The water moves at the base when it is the lower texture, and on top when the base is water too.
//
// Nothing for a cell outside the map or in its last column or its last row: the corners after them are not
// in the file, and the spec recommends not to draw these cells (section 9). Each layer has to have one number
// for each cell.
[[nodiscard]] std::optional<nexum::gridrpg::CellSurface> SurfaceOf(const GroundLayers& layers,
                                                                   nexum::gridrpg::GridCell cell) noexcept;

// Whether a cell with this attribute has ground. Without it, the background is seen there (the spec, section
// 9).
[[nodiscard]] constexpr bool HasGround(std::uint8_t attribute) noexcept {
    return (attribute & world::kNoGround) == 0;
}

// What covers every cell of a map, for the kit. The cells that are not drawn have no ground: the ones of the
// last column and of the last row, and the ones whose attribute says so.
//
// Returns an error, with the reason, when a layer or the attributes do not have the size of the map, and when
// a cell that is drawn has a texture that is not one of the game (kGroundTextureCount). The original does not
// look at it, and takes some other texture (the spec, section 1).
[[nodiscard]] nexum::core::Result<std::vector<nexum::gridrpg::CellSurface>>
SurfacesOf(const GroundLayers& layers, const nexum::gridrpg::AttributeGrid& attributes);

// How much of a texture a cell covers, for the kit: always 64 x 64 of its pixels (the spec, section 4). The
// size is the one of the original image, also when the cache keeps it enlarged. A texture that is missing has
// no size, and stays at the same place: it has one color.
[[nodiscard]] nexum::core::Vec2 TextureStepOf(nexum::render::TextureSize original) noexcept;

} // namespace mu::ground
