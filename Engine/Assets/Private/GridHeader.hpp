#pragma once

// The header that the grids of the cache share: the height grid (ADR 0052), the cell grid (ADR 0054) and the
// tile grid (ADR 0058). It is the start of every header (HeaderStart.hpp), with the SHA-256 of the source,
// and then the column count and the row count. What comes after it is of each format.

#include <cstddef>
#include <cstdint>
#include <span>

#include "HeaderStart.hpp"
#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/ByteWriter.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// The bytes of the header, with 2 for the column count and 2 for the row count.
inline constexpr std::size_t kGridHeaderSize = kHeaderOriginSize + 2 + 2;
// The most columns and the most rows of a grid.
inline constexpr std::uint16_t kLargestGridSide = 4096;

struct GridHeader {
    Origin origin;
    std::uint16_t columns = 0;
    std::uint16_t rows = 0;
};

// Both sides go from 1 to kLargestGridSide. The writing and the reading of every grid share this rule, with
// the same reason.
[[nodiscard]] core::Result<void> CheckGridSides(std::uint16_t columns, std::uint16_t rows);

// Reads the whole header, as a part of its own, and checks the sides, so a format works out the size of what
// comes after it from good ones. Refuses, with the reason and in this order: fewer bytes than the header;
// what ReadHeaderOrigin refuses; and the sides that CheckGridSides refuses.
[[nodiscard]] core::Result<GridHeader> ReadGridHeader(core::ByteReader& reader, const CacheFormat& format);

// The origin of a grid from the start of its file, with the refusals of ReadGridHeader. Reads nothing after
// the header.
[[nodiscard]] core::Result<Origin> ReadGridOrigin(std::span<const std::byte> start,
                                                  const CacheFormat& format);

// Writes what ReadGridHeader reads. The sides are already checked.
void WriteGridHeader(core::ByteWriter& writer, const CacheFormat& format, const GridHeader& header);

} // namespace nexum::assets
