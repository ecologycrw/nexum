#include "Nexum/Assets/TileField.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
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

// "NXTILES" and the byte 1A.
constexpr CacheFormat kFormat{.mark = {std::byte{0x4E}, std::byte{0x58}, std::byte{0x54}, std::byte{0x49},
                                       std::byte{0x4C}, std::byte{0x45}, std::byte{0x53}, std::byte{0x1A}},
                              .version = kTileFieldFormatVersion};

static_assert(kTileFieldHeaderSize == kGridHeaderSize);
static_assert(kLargestTileFieldSide == kLargestGridSide);

// The names of the three parts after the header, for the reasons of the writing and of the reading.
constexpr std::string_view kLowerLayer = "the lower layer";
constexpr std::string_view kUpperLayer = "the upper layer";
constexpr std::string_view kBlend = "the blend";

[[nodiscard]] std::size_t CellsOf(std::uint16_t columns, std::uint16_t rows) {
    return std::size_t{columns} * rows;
}

// One value for each cell.
[[nodiscard]] Result<void> CheckValues(const std::vector<std::uint8_t>& values, std::size_t cells,
                                       std::string_view part) {
    if (values.size() != cells) {
        return MakeError(std::string(part) + " has " + std::to_string(values.size()) + " values, not " +
                         std::to_string(cells) + ", one for each cell");
    }
    return {};
}

// The first rule the grid breaks.
[[nodiscard]] Result<void> CheckTileField(const TileField& grid) {
    if (auto sides = CheckGridSides(grid.columns, grid.rows); !sides) {
        return sides;
    }
    const std::size_t cells = CellsOf(grid.columns, grid.rows);
    if (auto lower = CheckValues(grid.lower, cells, kLowerLayer); !lower) {
        return lower;
    }
    if (auto upper = CheckValues(grid.upper, cells, kUpperLayer); !upper) {
        return upper;
    }
    return CheckValues(grid.blend, cells, kBlend);
}

[[nodiscard]] std::vector<std::uint8_t> ValuesOf(std::span<const std::byte> part) {
    std::vector<std::uint8_t> values(part.size());
    std::ranges::transform(part, values.begin(),
                           [](std::byte value) { return std::to_integer<std::uint8_t>(value); });
    return values;
}

} // namespace

Result<std::vector<std::byte>> WriteTileField(const TileField& grid) {
    if (auto valid = CheckTileField(grid); !valid) {
        return tl::unexpected(valid.error());
    }
    ByteWriter writer;
    WriteGridHeader(writer, kFormat,
                    GridHeader{.origin = {.conversionVersion = grid.conversionVersion, .source = grid.source},
                               .columns = grid.columns,
                               .rows = grid.rows});
    writer.WriteBytes(std::as_bytes(std::span(grid.lower)));
    writer.WriteBytes(std::as_bytes(std::span(grid.upper)));
    writer.WriteBytes(std::as_bytes(std::span(grid.blend)));
    return writer.TakeBytes();
}

Result<TileField> ParseTileField(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    const auto header = ReadGridHeader(reader, kFormat);
    if (!header) {
        return tl::unexpected(header.error());
    }
    const std::size_t cells = CellsOf(header->columns, header->rows);
    const auto lower = reader.ReadBytes(cells, kLowerLayer);
    if (!lower) {
        return tl::unexpected(lower.error());
    }
    const auto upper = reader.ReadBytes(cells, kUpperLayer);
    if (!upper) {
        return tl::unexpected(upper.error());
    }
    const auto blend = reader.ReadBytes(cells, kBlend);
    if (!blend) {
        return tl::unexpected(blend.error());
    }
    if (auto end = reader.CheckEnd(); !end) {
        return tl::unexpected(end.error());
    }
    // Until here, the three parts are only views of the bytes: a file that is refused asks for none of their
    // memory.
    return TileField{.conversionVersion = header->origin.conversionVersion,
                     .source = header->origin.source,
                     .columns = header->columns,
                     .rows = header->rows,
                     .lower = ValuesOf(*lower),
                     .upper = ValuesOf(*upper),
                     .blend = ValuesOf(*blend)};
}

Result<Origin> ParseTileFieldOrigin(std::span<const std::byte> start) {
    return ReadGridOrigin(start, kFormat);
}

} // namespace nexum::assets
