#include "Nexum/Assets/CellField.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "HeaderStart.hpp"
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

// The start of every header, with the SHA-256 of the source, the column count and the row count.
static_assert(kCellFieldHeaderSize == kHeaderOriginSize + 2 + 2);

// Both sides go from 1 to kLargestCellFieldSide. The writing and the reading share this rule, and the reading
// checks it before it works out the size of the cells.
[[nodiscard]] Result<void> CheckSides(std::uint16_t columns, std::uint16_t rows) {
    const auto inside = [](std::uint16_t side) { return side >= 1 && side <= kLargestCellFieldSide; };
    if (!inside(columns) || !inside(rows)) {
        return MakeError("the column count is " + std::to_string(columns) + " and the row count is " +
                         std::to_string(rows) + ", but each goes from 1 to " +
                         std::to_string(kLargestCellFieldSide));
    }
    return {};
}

// The reading. The header is read as a part of its own, so the reads of its fields never fail once the part
// is there.

[[nodiscard]] Result<void> ReadSides(ByteReader& header, CellField& grid) {
    const auto columns = header.Read<std::uint16_t>("the column count");
    if (!columns) {
        return tl::unexpected(columns.error());
    }
    const auto rows = header.Read<std::uint16_t>("the row count");
    if (!rows) {
        return tl::unexpected(rows.error());
    }
    if (auto sides = CheckSides(*columns, *rows); !sides) {
        return sides;
    }
    grid.columns = *columns;
    grid.rows = *rows;
    return {};
}

[[nodiscard]] Result<void> ReadHeader(ByteReader& reader, CellField& grid) {
    auto header = reader.ReadPart(kCellFieldHeaderSize, "the header");
    if (!header) {
        return tl::unexpected(header.error());
    }
    const auto origin = ReadHeaderOrigin(*header, kFormat);
    if (!origin) {
        return tl::unexpected(origin.error());
    }
    grid.conversionVersion = origin->conversionVersion;
    grid.source = origin->source;
    return ReadSides(*header, grid);
}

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
    if (auto sides = CheckSides(grid.columns, grid.rows); !sides) {
        return tl::unexpected(sides.error());
    }
    const std::size_t cells = std::size_t{grid.columns} * grid.rows;
    if (grid.cells.size() != cells) {
        return MakeError("the grid has " + std::to_string(grid.cells.size()) + " values, not " +
                         std::to_string(cells) + ", one for each cell");
    }
    ByteWriter writer;
    WriteHeaderOrigin(writer, kFormat,
                      Origin{.conversionVersion = grid.conversionVersion, .source = grid.source});
    writer.Write(grid.columns);
    writer.Write(grid.rows);
    writer.WriteBytes(std::as_bytes(std::span(grid.cells)));
    return writer.TakeBytes();
}

Result<CellField> ParseCellField(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    CellField grid;
    if (auto header = ReadHeader(reader, grid); !header) {
        return tl::unexpected(header.error());
    }
    if (auto cells = ReadCells(reader, grid); !cells) {
        return tl::unexpected(cells.error());
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    return grid;
}

Result<Origin> ParseCellFieldOrigin(std::span<const std::byte> start) {
    ByteReader reader(start);
    CellField grid;
    if (auto header = ReadHeader(reader, grid); !header) {
        return tl::unexpected(header.error());
    }
    return Origin{.conversionVersion = grid.conversionVersion, .source = grid.source};
}

} // namespace nexum::assets
