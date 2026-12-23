#pragma once

// The conversion of the heights of a map, as the reading gives them (HeightFile.hpp), to the height grid of
// the engine (Nexum/Assets/HeightField.hpp), as the plan of slice 7 asks ("As alturas no muimport" and
// CA-06): the grid of 256 × 256, with the heights in the order of the reading, row by row from y = 0; the
// conversion version of the importer (ConversionVersion.hpp); and the SHA-256 of the whole file. The grid
// keeps the heights as the reading worked them out, with the factor of the mode: the size of a cell and the
// special height come from the game (the plan of slice 7, "Visão de destino").

#include <string_view>

#include "MuImport/Formats/Height/HeightFile.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The one count that the entry of converted heights keeps in the index (the plan of slice 7, "A entrada no
// índice"): the bits per cell of the mode of its folder, 8 or 24 (formats::HeightBitsOf).
inline constexpr std::string_view kCountHeightBits = "bits";

// Converts the heights that ReadHeightFile gave, and takes for granted what that reading promises:
// formats::kHeightCellCount heights, each a finite number. `source` is the SHA-256 of the whole height file.
// The heights are moved, not copied, and the grid they give passes the rules of
// nexum::assets::WriteHeightField.
[[nodiscard]] nexum::assets::HeightField ConvertHeights(formats::SourceHeights heights,
                                                        const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
