#include "MuImport/Convert/AttributeConversion.hpp"

#include <cstdint>
#include <utility>

#include "MuImport/Convert/ConversionVersion.hpp"
#include "Nexum/Core/Assert.hpp"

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

} // namespace muimport::convert
