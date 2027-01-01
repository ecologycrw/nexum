#pragma once

// Where a model, a texture or a grid of the cache (of heights, of cells or of tiles) came from, as the header
// of its file keeps it: the conversion version and the SHA-256 of the whole source. The start of the file is
// enough to know it (ParseModelOrigin, ParseTextureOrigin, ParseHeightFieldOrigin, ParseCellFieldOrigin and
// ParseTileFieldOrigin), so a tool can check a result without reading all of it.

#include <cstdint>

#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

struct Origin {
    std::uint32_t conversionVersion = 0;
    core::Sha256Digest source;

    friend bool operator==(const Origin&, const Origin&) = default;
};

} // namespace nexum::assets
