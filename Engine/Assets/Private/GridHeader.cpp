#include "GridHeader.hpp"

#include <string>

namespace nexum::assets {

using core::ByteReader;
using core::ByteWriter;
using core::MakeError;
using core::Result;

Result<void> CheckGridSides(std::uint16_t columns, std::uint16_t rows) {
    const auto inside = [](std::uint16_t side) { return side >= 1 && side <= kLargestGridSide; };
    if (!inside(columns) || !inside(rows)) {
        return MakeError("the column count is " + std::to_string(columns) + " and the row count is " +
                         std::to_string(rows) + ", but each goes from 1 to " +
                         std::to_string(kLargestGridSide));
    }
    return {};
}

// The header is read as a part of its own, so the reads of its fields never fail once the part is there.
Result<GridHeader> ReadGridHeader(ByteReader& reader, const CacheFormat& format) {
    auto part = reader.ReadPart(kGridHeaderSize, "the header");
    if (!part) {
        return tl::unexpected(part.error());
    }
    const auto origin = ReadHeaderOrigin(*part, format);
    if (!origin) {
        return tl::unexpected(origin.error());
    }
    const auto columns = part->Read<std::uint16_t>("the column count");
    if (!columns) {
        return tl::unexpected(columns.error());
    }
    const auto rows = part->Read<std::uint16_t>("the row count");
    if (!rows) {
        return tl::unexpected(rows.error());
    }
    if (auto sides = CheckGridSides(*columns, *rows); !sides) {
        return tl::unexpected(sides.error());
    }
    return GridHeader{.origin = *origin, .columns = *columns, .rows = *rows};
}

Result<Origin> ReadGridOrigin(std::span<const std::byte> start, const CacheFormat& format) {
    ByteReader reader(start);
    const auto header = ReadGridHeader(reader, format);
    if (!header) {
        return tl::unexpected(header.error());
    }
    return header->origin;
}

void WriteGridHeader(ByteWriter& writer, const CacheFormat& format, const GridHeader& header) {
    WriteHeaderOrigin(writer, format, header.origin);
    writer.Write(header.columns);
    writer.Write(header.rows);
}

} // namespace nexum::assets
