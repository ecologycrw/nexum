#pragma once

// The conversion of the attributes of a map, as the reading gives them (AttributeFile.hpp), to the cell grid
// of the engine (Nexum/Assets/CellField.hpp), as the plan of slice 8 asks ("Os atributos no muimport" and
// CA-08): the grid of 256 × 256, with the attributes in the order of the reading, row by row from y = 0; the
// conversion version of the importer (ConversionVersion.hpp); and the SHA-256 of the whole file. The grid
// keeps each attribute as the reading gave it, the low byte of its cell: what an attribute means comes from
// the game.

#include <string_view>

#include "MuImport/Formats/Attributes/AttributeFile.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The count that the entry of converted attributes keeps in the index (the plan of slice 8, "Os atributos no
// muimport", "A entrada no índice"): the bytes of each cell in the original file, 1 or 2, which its size
// decides (formats::SourceAttributes::bytesPerCell). The grid of the cache has 1 for each cell either way.
inline constexpr std::string_view kCountAttributeBytesPerCell = "bytes per cell";

// Converts the attributes that ReadAttributeFile gave, and takes for granted what that reading promises:
// formats::kAttributeCellCount attributes. `source` is the SHA-256 of the whole attribute file. The
// attributes are moved, not copied, and the grid they give passes the rules of nexum::assets::WriteCellField.
[[nodiscard]] nexum::assets::CellField ConvertAttributes(formats::SourceAttributes attributes,
                                                         const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
