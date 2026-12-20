#pragma once

// The height file of the original game (World{N}/TerrainHeight.OZB), as the knowledge center describes it
// (docs/specs/formatos/heightmap-ozb.md, "Visão geral", "Estrutura" and "Leitura passo a passo"): one height
// for each cell of a map of 256 × 256, after a header that the reading ignores. Most maps keep one byte per
// cell, and three keep 3 bytes. The folder of the file decides how it is read, never its header.
//
// The reading gives the heights row by row from y = 0, the first row of the file, without turning the rows
// over: the cell (x, y) is the height y × 256 + x ("Ordem das células").

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// The ways a height file is read, which its folder decides ("Visão geral").
enum class HeightMode : std::uint8_t {
    // One byte per cell, from byte 1,084, times 1.5.
    EightBits,
    // One byte per cell, from byte 1,084, times 3.0: only the folder of the map 55.
    EightBitsTimesThree,
    // Three bytes per cell, from byte 58, the highest first, minus 500.
    TwentyFourBits,
};

// The columns and the rows of the grid of a height file, and its cells.
inline constexpr std::size_t kHeightGridSide = 256;
inline constexpr std::size_t kHeightCellCount = kHeightGridSide * kHeightGridSide;
// The bytes that a height file of each kind needs: the header and the cells ("Visão geral").
inline constexpr std::size_t kEightBitHeightFileSize = 66'620;
inline constexpr std::size_t kTwentyFourBitHeightFileSize = 196'666;

// The mode of the height file in the folder `folder`, the name of a folder right below the data folder, such
// as "World43" ("Visão geral" and, in the finding of the knowledge center, "Pasta de cada mapa"). The name is
// "World" without case and the number N of the folder as the game writes a number: decimal digits, the first
// one not 0. The folders World43, World64 and World67, of the maps 42, 63 and 66, keep 24 bits; World56, of
// the map 55 alone, keeps 8 bits times 3.0; and every other one keeps 8 bits times 1.5, also the folders that
// several maps share, which hold only maps of that mode. Nothing for a folder that is not World{N}.
[[nodiscard]] std::optional<HeightMode> HeightModeOfFolder(std::string_view folder);

// The bits per cell of a mode: 8 or 24.
[[nodiscard]] std::uint8_t HeightBitsOf(HeightMode mode) noexcept;

struct SourceHeights {
    HeightMode mode = HeightMode::EightBits;
    // kHeightCellCount heights, row by row from y = 0: the cell (x, y) is at y × kHeightGridSide + x.
    std::vector<float> heights;
    // What the reading noticed but did not refuse, in this order: the bytes after the heights; a header that
    // is not the one of a BMP of the bits of the mode; and a grid whose cells all have the same height.
    std::vector<std::string> warnings;
};

// Reads the bytes of a whole height file in the mode of its folder ("Leitura passo a passo"). Refuses, with
// the reason, a file smaller than the size of its mode, also in the mode of 24 bits, whose size the original
// game does not check. Every byte before the heights is ignored, and the header only gives a warning: the
// signature "BM" of a BMP at byte 4, after the 4 bytes of the prefix, and its bits per pixel, a 16-bit number
// at byte 32, which should be the bits of the mode (the public format of the BMP, a rule of the Nexum's own).
// Nothing is reserved for the heights before the size is checked.
[[nodiscard]] nexum::core::Result<SourceHeights> ReadHeightFile(std::span<const std::byte> file,
                                                                HeightMode mode);

} // namespace muimport::formats
