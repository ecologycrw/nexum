#pragma once

// The height grid of the engine (.nxheight), version 1 (the plan of slice 7, "A grade de alturas (.nxheight),
// versão 1"): one height for each cell of a grid of columns by rows, in a binary file of the engine's own.
// The grid does not know where its heights came from nor the size of a cell: the game gives them their
// meaning. A grid has a single way to be written, so reading a valid file and writing it again gives the same
// bytes. The reading checks the whole grid before giving it and refuses each invalid case with the exact
// reason (INV-12).
//
// The layout, all in little-endian. Every height is a finite 32-bit float, and the reserved field is 0.
// - The header, 52 bytes: the mark "NXHEIGH" and the byte 1A; the format version (2); a reserved field (2);
//   the conversion version (4); the SHA-256 of the source (32); the column count (2) and the row count (2),
//   each from 1 to 4,096.
// - The heights, 4 bytes each, row by row: the cell (x, y) is the height y × columns + x.

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// The version of the format that this Nexum writes and reads. It grows when the layout of the file changes.
inline constexpr std::uint16_t kHeightFieldFormatVersion = 1;
// The bytes of the header, which give the origin and the size of the grid.
inline constexpr std::size_t kHeightFieldHeaderSize = 52;
// The most columns and the most rows a grid may have.
inline constexpr std::uint16_t kLargestHeightFieldSide = 4096;

struct HeightField {
    // Grows when the same source starts to give another result.
    std::uint32_t conversionVersion = 0;
    // Of the whole source file.
    core::Sha256Digest source;
    std::uint16_t columns = 0;
    std::uint16_t rows = 0;
    // One for each cell, row by row from y = 0: the cell (x, y) is at y × columns + x.
    std::vector<float> heights;

    friend bool operator==(const HeightField&, const HeightField&) = default;
};

// The bytes of the file. Refuses, with the reason, a grid that breaks a rule of the format: a column count or
// a row count outside 1 to kLargestHeightFieldSide, a height count other than columns × rows, and a height
// that is not a finite number.
[[nodiscard]] core::Result<std::vector<std::byte>> WriteHeightField(const HeightField& grid);

// Checks the whole file, in this order: the bytes of the header; the mark, the format version, the reserved
// field and the sides, which are checked before the size of the heights is worked out; the heights, which
// must all be there before any memory is asked for them; the bytes left over at the end; and then the rules
// of WriteHeightField. Gives the first reason it found.
[[nodiscard]] core::Result<HeightField> ParseHeightField(std::span<const std::byte> bytes);

// The origin of the grid, from the start of its file: its first kHeightFieldHeaderSize bytes, or more. Checks
// the header as ParseHeightField does, and nothing after it. Gives the first reason it found.
[[nodiscard]] core::Result<Origin> ParseHeightFieldOrigin(std::span<const std::byte> start);

} // namespace nexum::assets
