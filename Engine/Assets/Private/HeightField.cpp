#include "Nexum/Assets/HeightField.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "GridHeader.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::ByteWriter;
using core::MakeError;
using core::Result;

// "NXHEIGH" and the byte 1A.
constexpr CacheFormat kFormat{.mark = {std::byte{0x4E}, std::byte{0x58}, std::byte{0x48}, std::byte{0x45},
                                       std::byte{0x49}, std::byte{0x47}, std::byte{0x48}, std::byte{0x1A}},
                              .version = kHeightFieldFormatVersion};
constexpr std::size_t kBytesPerHeight = 4;

static_assert(kHeightFieldHeaderSize == kGridHeaderSize);
static_assert(kLargestHeightFieldSide == kLargestGridSide);

// The rules that the writing and the reading share: what WriteHeightField refuses is exactly what
// ParseHeightField refuses after the layout, with the same reason.

// Gives the first rule the grid breaks: the sides, one height for each cell, and a height that is not a
// finite number, named by its cell.
[[nodiscard]] Result<void> CheckHeightField(const HeightField& grid) {
    if (auto sides = CheckGridSides(grid.columns, grid.rows); !sides) {
        return sides;
    }
    const std::size_t cells = std::size_t{grid.columns} * grid.rows;
    if (grid.heights.size() != cells) {
        return MakeError("the grid has " + std::to_string(grid.heights.size()) + " heights, not " +
                         std::to_string(cells) + ", one for each cell");
    }
    const auto notFinite =
        std::ranges::find_if(grid.heights, [](float height) { return !std::isfinite(height); });
    if (notFinite != grid.heights.end()) {
        const auto index = static_cast<std::size_t>(notFinite - grid.heights.begin());
        return MakeError("the height of the cell (" + std::to_string(index % grid.columns) + ", " +
                         std::to_string(index / grid.columns) + ") is not a finite number");
    }
    return {};
}

// The heights, whose count is checked against the bytes that are left before any memory is asked for them.
[[nodiscard]] Result<void> ReadHeights(ByteReader& reader, HeightField& grid) {
    const std::size_t cells = std::size_t{grid.columns} * grid.rows;
    if (auto fits = reader.CheckFits(cells, kBytesPerHeight, "the heights"); !fits) {
        return fits;
    }
    grid.heights.reserve(cells);
    for (std::size_t cell = 0; cell < cells; ++cell) {
        const auto height = reader.ReadFloat("the heights");
        if (!height) {
            return tl::unexpected(height.error());
        }
        grid.heights.push_back(*height);
    }
    return {};
}

} // namespace

Result<std::vector<std::byte>> WriteHeightField(const HeightField& grid) {
    if (auto valid = CheckHeightField(grid); !valid) {
        return tl::unexpected(valid.error());
    }
    ByteWriter writer;
    WriteGridHeader(writer, kFormat,
                    GridHeader{.origin = {.conversionVersion = grid.conversionVersion, .source = grid.source},
                               .columns = grid.columns,
                               .rows = grid.rows});
    for (const float height : grid.heights) {
        writer.WriteFloat(height);
    }
    return writer.TakeBytes();
}

Result<HeightField> ParseHeightField(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    const auto header = ReadGridHeader(reader, kFormat);
    if (!header) {
        return tl::unexpected(header.error());
    }
    HeightField grid{.conversionVersion = header->origin.conversionVersion,
                     .source = header->origin.source,
                     .columns = header->columns,
                     .rows = header->rows,
                     .heights = {}};
    if (auto heights = ReadHeights(reader, grid); !heights) {
        return tl::unexpected(heights.error());
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    if (auto rules = CheckHeightField(grid); !rules) {
        return tl::unexpected(rules.error());
    }
    return grid;
}

Result<Origin> ParseHeightFieldOrigin(std::span<const std::byte> start) {
    return ReadGridOrigin(start, kFormat);
}

} // namespace nexum::assets
