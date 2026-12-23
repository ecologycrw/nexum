#include "MuImport/Convert/AttributeConversion.hpp"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "Mu/World/MapAttributes.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace muimport::convert {

namespace {

// The side of the grid of an attribute file fits in a side of the grid of the engine.
static_assert(formats::kAttributeGridSide <= nexum::assets::kLargestCellFieldSide);
constexpr auto kSide = static_cast<std::uint16_t>(formats::kAttributeGridSide);

} // namespace

nexum::assets::CellField ConvertAttributes(formats::SourceAttributes attributes,
                                           const nexum::core::Sha256Digest& source) {
    NEXUM_ASSERT(attributes.cells.size() == formats::kAttributeCellCount);
    nexum::assets::CellField grid;
    grid.conversionVersion = kConversionVersion;
    grid.source = source;
    grid.columns = kSide;
    grid.rows = kSide;
    grid.cells = std::move(attributes.cells);
    return grid;
}

std::vector<nexum::assets::CacheCount> CountAttributes(nexum::assets::CellField grid,
                                                       std::uint8_t bytesPerCell) {
    const auto attributes =
        nexum::gridrpg::AttributeGrid::FromValues(grid.columns, grid.rows, std::move(grid.cells));
    NEXUM_ASSERT(attributes.has_value());
    return {{.name = std::string(kCountAttributeBytesPerCell), .value = bytesPerCell},
            {.name = std::string(kCountAttributeClientWalks),
             .value = attributes->CountWalkable(mu::world::kClientWalkRule)},
            {.name = std::string(kCountAttributeServerWalks),
             .value = attributes->CountWalkable(mu::world::kServerWalkRule)}};
}

} // namespace muimport::convert
