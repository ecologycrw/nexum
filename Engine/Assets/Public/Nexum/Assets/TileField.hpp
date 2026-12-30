#pragma once

// The tile grid of the engine (.nxtiles), version 1 (ADR 0058): what covers the ground of a grid of columns
// by rows, in a binary file of the engine's own. Each cell has the number of the tile below, the number of
// the tile above and how much the one above covers at its first corner. The grid does not know which image a
// number is nor the size of a cell: the game gives them their meaning. A grid has a single way to be written,
// so reading a valid file and writing it again gives the same bytes. The reading checks the whole grid before
// giving it and refuses each invalid case with the exact reason (INV-12).
//
// The layout, all in little-endian. The reserved field is 0.
// - The header, 52 bytes: the mark "NXTILES" and the byte 1A; the format version (2); a reserved field (2);
//   the conversion version (4); the SHA-256 of the source (32); the column count (2) and the row count (2),
//   each from 1 to 4,096.
// - The lower layer, the upper layer and the blend, one after the other, 1 byte for each cell, row by row: in
//   each of the three, the cell (x, y) is the byte y × columns + x.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// The version of the format that this Nexum writes and reads. It grows when the layout of the file changes.
inline constexpr std::uint16_t kTileFieldFormatVersion = 1;
// The bytes of the header, which give the origin and the size of the grid.
inline constexpr std::size_t kTileFieldHeaderSize = 52;
// The most columns and the most rows a grid may have.
inline constexpr std::uint16_t kLargestTileFieldSide = 4096;
// The number of the upper layer in a cell with no tile above.
inline constexpr std::uint8_t kNoUpperTile = 255;

struct TileField {
    // Grows when the same source starts to give another result.
    std::uint32_t conversionVersion = 0;
    // Of the whole source file.
    core::Sha256Digest source;
    std::uint16_t columns = 0;
    std::uint16_t rows = 0;
    // The three have one number for each cell, row by row from y = 0: the cell (x, y) is at y × columns + x.
    // The format takes any number from 0 to 255 in each of them: which tiles exist is of the game.
    // The number of the tile below.
    std::vector<std::uint8_t> lower;
    // The number of the tile above, or kNoUpperTile.
    std::vector<std::uint8_t> upper;
    // How much the tile above covers at the corner (x, y) of the cell (x, y), the one with the lowest x and
    // y: from 0, only the tile below, to 255, only the tile above.
    std::vector<std::uint8_t> blend;

    friend bool operator==(const TileField&, const TileField&) = default;
};

// The bytes of the file. Refuses, with the reason, a grid that breaks a rule of the format: a column count or
// a row count outside 1 to kLargestTileFieldSide, and a layer or a blend with a number of values other than
// columns × rows.
[[nodiscard]] core::Result<std::vector<std::byte>> WriteTileField(const TileField& grid);

// Checks the whole file, in this order: the bytes of the header; the mark, the format version, the reserved
// field and the sides, which are checked before the size of the layers is worked out; the lower layer, the
// upper layer and the blend, which must all be there; and the bytes left over at the end. Only then it asks
// for memory for the three. Gives the first reason it found.
[[nodiscard]] core::Result<TileField> ParseTileField(std::span<const std::byte> bytes);

// The origin of the grid, from the start of its file: its first kTileFieldHeaderSize bytes, or more. Checks
// the header as ParseTileField does, and nothing after it. Gives the first reason it found.
[[nodiscard]] core::Result<Origin> ParseTileFieldOrigin(std::span<const std::byte> start);

} // namespace nexum::assets
