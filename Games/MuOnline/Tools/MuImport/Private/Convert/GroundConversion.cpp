#include "MuImport/Convert/GroundConversion.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "MuImport/Convert/ConversionVersion.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace muimport::convert {

namespace {

using nexum::assets::CacheCount;
using nexum::assets::TileField;

// The side of the grid of a ground file fits in a side of the grid of the engine.
static_assert(formats::kGroundGridSide <= nexum::assets::kLargestTileFieldSide);
constexpr auto kSide = static_cast<std::uint16_t>(formats::kGroundGridSide);
// "None" is the same number in the file and in the grid, so the upper layer goes as it is, and the game reads
// it from the grid.
static_assert(formats::kNoUpperGroundTexture == nexum::assets::kNoUpperTile);
static_assert(mu::ground::kNoUpperTexture == nexum::assets::kNoUpperTile);

// The starts of the names of the counts of each layer, before the digits of the number.
constexpr std::string_view kLowerTextureStart = "lower texture ";
constexpr std::string_view kUpperTextureStart = "upper texture ";
static_assert(kLowerTextureStart < kCountGroundMixedCells && kCountGroundMixedCells < kUpperTextureStart);
constexpr std::size_t kNumberDigits = 3;

void AddLayerCounts(std::vector<CacheCount>& counts, GroundLayer layer,
                    const std::vector<std::uint8_t>& cells) {
    std::array<std::uint64_t, 256> cellsOfNumber{};
    for (const std::uint8_t number : cells) {
        ++cellsOfNumber[number];
    }
    for (std::size_t number = 0; number < cellsOfNumber.size(); ++number) {
        if (cellsOfNumber[number] != 0) {
            const GroundTexture texture{.layer = layer, .number = static_cast<std::uint8_t>(number)};
            counts.push_back(
                CacheCount{.name = GroundTextureCountName(texture), .value = cellsOfNumber[number]});
        }
    }
}

// The cells that the game draws with one texture over the other, by its own rule. The last column and the
// last row are not drawn.
[[nodiscard]] std::uint64_t MixedCells(const TileField& grid) {
    const mu::ground::GroundLayers layers{.size = {.columns = grid.columns, .rows = grid.rows},
                                          .lower = grid.lower,
                                          .upper = grid.upper,
                                          .blend = grid.blend};
    std::uint64_t mixed = 0;
    for (std::int32_t y = 0; y < grid.rows; ++y) {
        for (std::int32_t x = 0; x < grid.columns; ++x) {
            const auto surface = mu::ground::SurfaceOf(layers, {.x = x, .y = y});
            if (surface && surface->topTexture) {
                ++mixed;
            }
        }
    }
    return mixed;
}

} // namespace

std::string GroundTextureCountName(GroundTexture texture) {
    std::string digits = std::to_string(texture.number);
    digits.insert(0, kNumberDigits - digits.size(), '0');
    return std::string(texture.layer == GroundLayer::Lower ? kLowerTextureStart : kUpperTextureStart) +
           digits;
}

std::optional<GroundTexture> GroundTextureOfCount(std::string_view name) {
    if (name.size() < kNumberDigits) {
        return std::nullopt;
    }
    GroundTexture texture;
    texture.layer = name.starts_with(kUpperTextureStart) ? GroundLayer::Upper : GroundLayer::Lower;
    const std::string_view digits = name.substr(name.size() - kNumberDigits);
    // from_chars reads between two pointers and takes no sign for an unsigned number.
    const auto read =
        std::from_chars(std::to_address(digits.begin()), std::to_address(digits.end()), texture.number);
    // The number counts only when it gives the same name back: that leaves out whatever else the name has.
    if (read.ec != std::errc{} || GroundTextureCountName(texture) != name) {
        return std::nullopt;
    }
    return texture;
}

TileField ConvertGround(formats::SourceGround ground, const nexum::core::Sha256Digest& source) {
    NEXUM_ASSERT(ground.lower.size() == formats::kGroundCellCount);
    NEXUM_ASSERT(ground.upper.size() == formats::kGroundCellCount);
    NEXUM_ASSERT(ground.blend.size() == formats::kGroundCellCount);
    TileField grid;
    grid.conversionVersion = kConversionVersion;
    grid.source = source;
    grid.columns = kSide;
    grid.rows = kSide;
    grid.lower = std::move(ground.lower);
    grid.upper = std::move(ground.upper);
    grid.blend = std::move(ground.blend);
    return grid;
}

std::vector<CacheCount> CountGround(const TileField& grid) {
    std::vector<CacheCount> counts;
    AddLayerCounts(counts, GroundLayer::Lower, grid.lower);
    counts.push_back(CacheCount{.name = std::string(kCountGroundMixedCells), .value = MixedCells(grid)});
    AddLayerCounts(counts, GroundLayer::Upper, grid.upper);
    return counts;
}

} // namespace muimport::convert
