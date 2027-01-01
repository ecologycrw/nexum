#include "Nexum/Assets/CellField.hpp"

#include <algorithm>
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

// "NXCELLS" and the byte 1A.
constexpr CacheFormat kFormat{.mark = {std::byte{0x4E}, std::byte{0x58}, std::byte{0x43}, std::byte{0x45},
                                       std::byte{0x4C}, std::byte{0x4C}, std::byte{0x53}, std::byte{0x1A}},
                              .version = kCellFieldFormatVersion};

static_assert(kCellFieldHeaderSize == kGridHeaderSize);
static_assert(kLargestCellFieldSide == kLargestGridSide);

// The cells, which must all be in the bytes that are left before any memory is asked for them.
[[nodiscard]] Result<void> ReadCells(ByteReader& reader, CellField& grid) {
    const auto cells = reader.ReadBytes(std::size_t{grid.columns} * grid.rows, "the cells");
    if (!cells) {
        return tl::unexpected(cells.error());
    }
    grid.cells.resize(cells->size());
    std::ranges::transform(*cells, grid.cells.begin(),
                           [](std::byte cell) { return std::to_integer<std::uint8_t>(cell); });
    return {};
}

} // namespace

Result<std::vector<std::byte>> WriteCellField(const CellField& grid) {
    if (auto sides = CheckGridSides(grid.columns, grid.rows); !sides) {
        return tl::unexpected(sides.error());
    }
    const std::size_t cells = std::size_t{grid.columns} * grid.rows;
    if (grid.cells.size() != cells) {
        return MakeError("the grid has " + std::to_string(grid.cells.size()) + " values, not " +
                         std::to_string(cells) + ", one for each cell");
    }
    ByteWriter writer;
    WriteGridHeader(writer, kFormat,
                    GridHeader{.origin = {.conversionVersion = grid.conversionVersion, .source = grid.source},
                               .columns = grid.columns,
                               .rows = grid.rows});
    writer.WriteBytes(std::as_bytes(std::span(grid.cells)));
    return writer.TakeBytes();
}

Result<CellField> ParseCellField(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    const auto header = ReadGridHeader(reader, kFormat);
    if (!header) {
        return tl::unexpected(header.error());
    }
    CellField grid{.conversionVersion = header->origin.conversionVersion,
                   .source = header->origin.source,
                   .columns = header->columns,
                   .rows = header->rows,
                   .cells = {}};
    if (auto cells = ReadCells(reader, grid); !cells) {
        return tl::unexpected(cells.error());
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    return grid;
}

Result<Origin> ParseCellFieldOrigin(std::span<const std::byte> start) {
    return ReadGridOrigin(start, kFormat);
}

} // namespace nexum::assets
