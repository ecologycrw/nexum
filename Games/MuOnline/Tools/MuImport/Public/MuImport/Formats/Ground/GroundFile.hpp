#pragma once

// The ground file of the original game (World{N}/EncTerrain{N}.map), as the knowledge center describes it
// (docs/specs/formatos/chao-do-mapa-map.md, "Visão geral" and section 1): which textures cover each cell of a
// map of 256 × 256, and how the two of a cell mix. The whole file is under the map cipher alone
// (Formats/Crypto), without the BUX of the attributes.
//
// The reading gives three layers row by row from y = 0: the cell (x, y) is the value y × 256 + x of each one.
// It does not say which image a texture number is.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// The columns and the rows of the grid of a ground file, and its cells.
inline constexpr std::size_t kGroundGridSide = 256;
inline constexpr std::size_t kGroundCellCount = kGroundGridSide * kGroundGridSide;
// The bytes that every ground file has: the header and one byte per cell in each layer ("Visão geral").
inline constexpr std::size_t kGroundFileSize = 196'610;
// The textures of the ground are the numbers from 0 to this one (section 2).
inline constexpr std::uint8_t kLastGroundTexture = 29;
// The number of the upper layer in a cell without a second texture (section 1).
inline constexpr std::uint8_t kNoUpperGroundTexture = 255;

struct SourceGround {
    // kGroundCellCount values in each layer: the cell (x, y) is at y × kGroundGridSide + x. The reading keeps
    // every number as the file has it, also one that is of no texture.
    // The texture number of the first layer of the file.
    std::vector<std::uint8_t> lower;
    // The texture number of the second layer, or kNoUpperGroundTexture.
    std::vector<std::uint8_t> upper;
    // How much the upper layer covers at the corner (x, y) of the cell (x, y), and not over the whole cell:
    // from 0, nothing, to 255, everything.
    std::vector<std::uint8_t> blend;
    // What the reading noticed but did not refuse, in this order: a version other than 0; the cells of the
    // lower layer whose number is of no texture; and the ones of the upper layer whose number is neither of a
    // texture nor kNoUpperGroundTexture. Each of the last two has how many they are and the first of them.
    std::vector<std::string> warnings;
};

// Reads the bytes of a whole ground file, the one of the folder World{folderNumber} (section 1). Refuses,
// with the reason, in this order: a size other than kGroundFileSize, before anything else, which the original
// game does not check; and a map number in the header other than the one of the folder, on which the original
// game closes. The original game checks neither the version nor the texture numbers, so here they are
// warnings.
[[nodiscard]] nexum::core::Result<SourceGround> ReadGroundFile(std::span<const std::byte> file,
                                                               std::uint32_t folderNumber);

} // namespace muimport::formats
