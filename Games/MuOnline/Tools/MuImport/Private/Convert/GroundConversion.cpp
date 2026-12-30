#include "MuImport/Convert/GroundConversion.hpp"

#include <algorithm>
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

#include "MuImport/Convert/ConversionVersion.hpp"
#include "Nexum/Core/Assert.hpp"

namespace muimport::convert {

namespace {

using nexum::assets::CacheCount;
using nexum::assets::TileField;

// The side of the grid of a ground file fits in a side of the grid of the engine.
static_assert(formats::kGroundGridSide <= nexum::assets::kLargestTileFieldSide);
constexpr auto kSide = static_cast<std::uint16_t>(formats::kGroundGridSide);
// "None" is the same number in the file and in the grid, so the upper layer goes as it is.
static_assert(formats::kNoUpperGroundTexture == nexum::assets::kNoUpperTile);

// The starts of the names of the counts of each layer, before the digits of the number.
constexpr std::string_view kLowerTextureStart = "lower texture ";
constexpr std::string_view kUpperTextureStart = "upper texture ";
static_assert(kLowerTextureStart < kCountGroundMixedCells && kCountGroundMixedCells < kUpperTextureStart);
constexpr std::size_t kNumberDigits = 3;

// The upper texture covers everything at a corner with this blend.
constexpr std::uint8_t kWholeBlend = 255;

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

// Whether the original game draws the upper texture of the cell over the lower one. The cell is not of the
// last column nor of the last row.
[[nodiscard]] bool IsMixed(const TileField& grid, std::size_t cell) {
    const std::size_t nextRow = cell + grid.columns;
    const auto [least, most] = std::ranges::minmax(
        std::array{grid.blend[cell], grid.blend[cell + 1], grid.blend[nextRow], grid.blend[nextRow + 1]});
    return grid.upper[cell] != nexum::assets::kNoUpperTile && most > 0 && least < kWholeBlend;
}

[[nodiscard]] std::uint64_t MixedCells(const TileField& grid) {
    std::uint64_t mixed = 0;
    for (std::size_t y = 0; y + 1 < grid.rows; ++y) {
        for (std::size_t x = 0; x + 1 < grid.columns; ++x) {
            if (IsMixed(grid, (y * grid.columns) + x)) {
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
