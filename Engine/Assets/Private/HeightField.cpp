#include "Nexum/Assets/HeightField.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <tuple>
#include <vector>

#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"

namespace nexum::assets {

namespace {

using core::ByteReader;
using core::ByteWriter;
using core::MakeError;
using core::Result;

// "NXHEIGH" and the byte 1A, which stops a text reader that opens the file by mistake.
constexpr std::array kMark{std::byte{0x4E}, std::byte{0x58}, std::byte{0x48}, std::byte{0x45},
                           std::byte{0x49}, std::byte{0x47}, std::byte{0x48}, std::byte{0x1A}};
constexpr std::size_t kBytesPerHeight = 4;

// The mark, the format version, the reserved field, the conversion version, the SHA-256 of the source, the
// column count and the row count.
static_assert(kHeightFieldHeaderSize ==
              kMark.size() + 2 + 2 + 4 + std::tuple_size_v<decltype(core::Sha256Digest::bytes)> + 2 + 2);

// The rules that the writing and the reading share: what WriteHeightField refuses is exactly what
// ParseHeightField refuses after the layout, with the same reason.

// Both sides go from 1 to kLargestHeightFieldSide. The reading checks them before it works out the size of
// the heights.
[[nodiscard]] Result<void> CheckSides(std::uint16_t columns, std::uint16_t rows) {
    const auto inside = [](std::uint16_t side) { return side >= 1 && side <= kLargestHeightFieldSide; };
    if (!inside(columns) || !inside(rows)) {
        return MakeError("the column count is " + std::to_string(columns) + " and the row count is " +
                         std::to_string(rows) + ", but each goes from 1 to " +
                         std::to_string(kLargestHeightFieldSide));
    }
    return {};
}

// Gives the first rule the grid breaks: the sides, one height for each cell, and a height that is not a
// finite number, named by its cell.
[[nodiscard]] Result<void> CheckHeightField(const HeightField& grid) {
    if (auto sides = CheckSides(grid.columns, grid.rows); !sides) {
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

// The reading. The header is read as a part of its own, so the reads of its fields never fail once the part
// is there.

[[nodiscard]] Result<void> ReadVersions(ByteReader& header, HeightField& grid) {
    const auto format = header.Read<std::uint16_t>("the format version");
    if (!format) {
        return tl::unexpected(format.error());
    }
    if (*format != kHeightFieldFormatVersion) {
        return MakeError("the format version " + std::to_string(*format) +
                         " is unknown: this Nexum reads the version " +
                         std::to_string(kHeightFieldFormatVersion));
    }
    const auto reserved = header.Read<std::uint16_t>("the reserved field of the header");
    if (!reserved) {
        return tl::unexpected(reserved.error());
    }
    if (*reserved != 0) {
        return MakeError("the reserved field of the header is " + std::to_string(*reserved) + ", not 0");
    }
    const auto conversion = header.Read<std::uint32_t>("the conversion version");
    if (!conversion) {
        return tl::unexpected(conversion.error());
    }
    grid.conversionVersion = *conversion;
    return {};
}

[[nodiscard]] Result<void> ReadSides(ByteReader& header, HeightField& grid) {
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

[[nodiscard]] Result<void> ReadHeader(ByteReader& reader, HeightField& grid) {
    auto header = reader.ReadPart(kHeightFieldHeaderSize, "the header");
    if (!header) {
        return tl::unexpected(header.error());
    }
    const auto mark = header->ReadBytes(kMark.size(), "the mark");
    if (!mark || !std::ranges::equal(*mark, kMark)) {
        return MakeError("the data does not start with the mark NXHEIGH");
    }
    if (auto versions = ReadVersions(*header, grid); !versions) {
        return versions;
    }
    const auto source = header->ReadBytes(grid.source.bytes.size(), "the SHA-256 of the source");
    if (!source) {
        return tl::unexpected(source.error());
    }
    std::ranges::copy(*source, grid.source.bytes.begin());
    return ReadSides(*header, grid);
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
    writer.WriteBytes(kMark);
    writer.Write(kHeightFieldFormatVersion);
    writer.Write(std::uint16_t{0});
    writer.Write(grid.conversionVersion);
    writer.WriteBytes(grid.source.bytes);
    writer.Write(grid.columns);
    writer.Write(grid.rows);
    for (const float height : grid.heights) {
        writer.WriteFloat(height);
    }
    return writer.TakeBytes();
}

Result<HeightField> ParseHeightField(std::span<const std::byte> bytes) {
    ByteReader reader(bytes);
    HeightField grid;
    if (auto header = ReadHeader(reader, grid); !header) {
        return tl::unexpected(header.error());
    }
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
    ByteReader reader(start);
    HeightField grid;
    if (auto header = ReadHeader(reader, grid); !header) {
        return tl::unexpected(header.error());
    }
    return Origin{.conversionVersion = grid.conversionVersion, .source = grid.source};
}

} // namespace nexum::assets
