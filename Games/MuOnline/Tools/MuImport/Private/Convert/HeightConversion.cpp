#include "MuImport/Convert/HeightConversion.hpp"

#include <cstdint>
#include <utility>

#include "MuImport/Convert/ConversionVersion.hpp"
#include "Nexum/Core/Assert.hpp"

namespace muimport::convert {

namespace {

// The side of the grid of a height file fits in a side of the grid of the engine.
static_assert(formats::kHeightGridSide <= nexum::assets::kLargestHeightFieldSide);
constexpr auto kSide = static_cast<std::uint16_t>(formats::kHeightGridSide);

} // namespace

nexum::assets::HeightField ConvertHeights(formats::SourceHeights heights,
                                          const nexum::core::Sha256Digest& source) {
    NEXUM_ASSERT(heights.heights.size() == formats::kHeightCellCount);
    nexum::assets::HeightField grid;
    grid.conversionVersion = kConversionVersion;
    grid.source = source;
    grid.columns = kSide;
    grid.rows = kSide;
    grid.heights = std::move(heights.heights);
    return grid;
}

} // namespace muimport::convert
