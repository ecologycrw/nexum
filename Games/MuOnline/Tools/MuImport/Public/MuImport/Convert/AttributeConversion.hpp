#pragma once

// The conversion of the attributes of a map, as the reading gives them (AttributeFile.hpp), to the cell grid
// of the engine (Nexum/Assets/CellField.hpp), as the plan of slice 8 asks ("Os atributos no muimport" and
// CA-08): the grid of 256 × 256, with the attributes in the order of the reading, row by row from y = 0; the
// conversion version of the importer (ConversionVersion.hpp); and the SHA-256 of the whole file. The grid
// keeps each attribute as the reading gave it, the low byte of its cell: what an attribute means comes from
// the game, and only the counts of the entry ask it, with the two rules of walking of the MU module
// (Mu/World/MapAttributes.hpp).

#include <cstdint>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The counts that the entry of converted attributes keeps in the index (the plan of slice 8, "Os atributos no
// muimport", "A entrada no índice"). In the order of the bytes of their names, as the index keeps the counts
// of an entry:
// - the bytes of each cell in the original file, 1 or 2, which its size decides
//   (formats::SourceAttributes::bytesPerCell). The grid of the cache has 1 for each cell either way;
// - how many cells the client lets be walked on (mu::world::kClientWalkRule);
// - how many cells the server lets be walked on (mu::world::kServerWalkRule).
inline constexpr std::string_view kCountAttributeBytesPerCell = "bytes per cell";
inline constexpr std::string_view kCountAttributeClientWalks = "client walks";
inline constexpr std::string_view kCountAttributeServerWalks = "server walks";
static_assert(kCountAttributeBytesPerCell < kCountAttributeClientWalks &&
              kCountAttributeClientWalks < kCountAttributeServerWalks);

// Converts the attributes that ReadAttributeFile gave, and takes for granted what that reading promises:
// formats::kAttributeCellCount attributes. `source` is the SHA-256 of the whole attribute file. The
// attributes are moved, not copied, and the grid they give passes the rules of nexum::assets::WriteCellField.
[[nodiscard]] nexum::assets::CellField ConvertAttributes(formats::SourceAttributes attributes,
                                                         const nexum::core::Sha256Digest& source);

// The three counts of the entry of converted attributes, in their order. `grid` is one that ConvertAttributes
// gave, and `bytesPerCell` the bytes of each cell in its original file. The cells are moved, not copied, to
// the grid of the kit, which counts them (nexum::gridrpg::AttributeGrid).
[[nodiscard]] std::vector<nexum::assets::CacheCount> CountAttributes(nexum::assets::CellField grid,
                                                                     std::uint8_t bytesPerCell);

} // namespace muimport::convert
