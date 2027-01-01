#include "ProofTerrain.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <string>
#include <utility>

#include "Mu/Ground/GroundTextures.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"
#include "Nexum/Assets/HeightField.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace mu::maptool {

namespace core = nexum::core;
using core::Image;
using core::Rgba8;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;

namespace {

constexpr std::uint32_t kConversionVersion = 1;

// A texture is drawn in squares of 4 x 4 pixels, 64 to each side, and repeats: one image covers 4 x 4 cells,
// and a square is about 5 pixels of the capture.
constexpr int kSquares = 64;
constexpr std::uint32_t kPixelsPerSquare = 4;
constexpr std::uint32_t kTextureSide = kSquares * kPixelsPerSquare;
// The letter takes 8 x 8 cells, with the grass twice along each side.
constexpr std::uint32_t kLetterSide = 2 * kTextureSide;

constexpr Rgba8 kGrassColor{.r = 92, .g = 140, .b = 70, .a = 255};
constexpr Rgba8 kGrassDark{.r = 70, .g = 114, .b = 54, .a = 255};
constexpr Rgba8 kGrassLight{.r = 124, .g = 170, .b = 90, .a = 255};
constexpr Rgba8 kSandColor{.r = 200, .g = 172, .b = 122, .a = 255};
constexpr Rgba8 kSandDark{.r = 168, .g = 138, .b = 94, .a = 255};
constexpr Rgba8 kSandLight{.r = 224, .g = 200, .b = 156, .a = 255};
constexpr Rgba8 kWaterColor{.r = 44, .g = 98, .b = 160, .a = 255};
constexpr Rgba8 kWaterDark{.r = 32, .g = 78, .b = 136, .a = 255};
constexpr Rgba8 kWaterLight{.r = 120, .g = 178, .b = 220, .a = 255};
constexpr Rgba8 kPavingColor{.r = 168, .g = 164, .b = 156, .a = 255};
constexpr Rgba8 kPavingJoint{.r = 112, .g = 108, .b = 102, .a = 255};
constexpr Rgba8 kRockColor{.r = 138, .g = 128, .b = 116, .a = 255};
constexpr Rgba8 kRockDark{.r = 104, .g = 94, .b = 84, .a = 255};
constexpr Rgba8 kRockLight{.r = 170, .g = 160, .b = 146, .a = 255};
constexpr Rgba8 kLetterColor{.r = 250, .g = 240, .b = 214, .a = 255};

// A texture in squares. What goes past an edge comes back at the other side, so the image repeats without a
// seam.
class Squares {
public:
    explicit Squares(Rgba8 color) : m_image(kTextureSide, kTextureSide, color) {}

    void Put(int column, int row, int columns, int rows, Rgba8 color) {
        for (int y = 0; y < rows; ++y) {
            for (int x = 0; x < columns; ++x) {
                PutOne(column + x, row + y, color);
            }
        }
    }

    // Squares that touch by their corners, which the camera of the game, turned by 45°, shows as an upright
    // line: up on the screen is to the left and down in the image.
    void PutUpright(int column, int row, int count, Rgba8 color) {
        for (int step = 0; step < count; ++step) {
            PutOne(column - step, row + step, color);
        }
    }

    [[nodiscard]] Image Take() { return std::move(m_image); }

private:
    void PutOne(int column, int row, Rgba8 color) {
        const auto left = static_cast<std::uint32_t>((column + kSquares) % kSquares) * kPixelsPerSquare;
        const auto top = static_cast<std::uint32_t>((row + kSquares) % kSquares) * kPixelsPerSquare;
        for (std::uint32_t y = 0; y < kPixelsPerSquare; ++y) {
            for (std::uint32_t x = 0; x < kPixelsPerSquare; ++x) {
                m_image.At(left + x, top + y) = color;
            }
        }
    }

    Image m_image;
};

// Where the mark number `index` of a texture goes: scattered, without two in the same place, and always the
// same.
[[nodiscard]] std::pair<int, int> ScatteredPlace(int index) noexcept {
    return {(index * 27) % kSquares, ((index * 11) + (index * index * 5)) % kSquares};
}

[[nodiscard]] Image Grass() {
    Squares squares(kGrassColor);
    constexpr int kTufts = 30;
    for (int index = 0; index < kTufts; ++index) {
        const auto [column, row] = ScatteredPlace(index);
        // Two blades, one higher than the other.
        const Rgba8 color = index % 3 == 0 ? kGrassLight : kGrassDark;
        squares.PutUpright(column, row, 3, color);
        squares.PutUpright(column + 1, row + 1, 2, color);
    }
    return squares.Take();
}

[[nodiscard]] Image Sand() {
    Squares squares(kSandColor);
    constexpr int kPebbles = 26;
    for (int index = 0; index < kPebbles; ++index) {
        const auto [column, row] = ScatteredPlace(index);
        squares.Put(column, row, 2, index % 4 == 0 ? 2 : 1, index % 3 == 0 ? kSandLight : kSandDark);
    }
    return squares.Take();
}

// Lines along X, the way that the water goes: the wave moves each column of the map by its own amount, and
// bends them.
[[nodiscard]] Image Water() {
    Squares squares(kWaterColor);
    constexpr int kLines = 16;
    for (int index = 0; index < kLines; ++index) {
        const int column = (index * 23) % kSquares;
        squares.Put(column, index * 4, 14 + ((index * 7) % 15), 1, index % 2 == 0 ? kWaterLight : kWaterDark);
    }
    return squares.Take();
}

// Stones of 2 cells by 1, each row half a stone after the other one. Their joints are never at the edges of
// the cells.
[[nodiscard]] Image Paving() {
    Squares squares(kPavingColor);
    constexpr int kStoneColumns = 32;
    constexpr int kStoneRows = 16;
    constexpr int kAfterTheEdge = 5;
    for (int line = 0; line < kSquares / kStoneRows; ++line) {
        const int row = (line * kStoneRows) + kAfterTheEdge;
        squares.Put(0, row, kSquares, 1, kPavingJoint);
        const int first = kAfterTheEdge + (line % 2 == 0 ? 0 : kStoneColumns / 2);
        squares.Put(first, row, 1, kStoneRows, kPavingJoint);
        squares.Put(first + kStoneColumns, row, 1, kStoneRows, kPavingJoint);
    }
    return squares.Take();
}

[[nodiscard]] Image Rock() {
    Squares squares(kRockColor);
    constexpr int kCracks = 24;
    for (int index = 0; index < kCracks; ++index) {
        const auto [column, row] = ScatteredPlace(index);
        const Rgba8 color = index % 3 == 0 ? kRockLight : kRockDark;
        squares.Put(column, row, 4, 1, color);
        squares.Put(column + 3, row + 1, 1, 3, color);
    }
    return squares.Take();
}

// Whether this place is on the letter "F", from the middle of the letter, in cells, to the right and up as
// the camera of the game sees them.
[[nodiscard]] bool IsOnLetter(double right, double up) noexcept {
    constexpr double kHalfWidth = 1.35;
    constexpr double kHalfHeight = 2.0;
    constexpr double kStroke = 0.8;
    // The bar in the middle is shorter, and a little over the middle.
    constexpr double kShorter = 0.7;
    constexpr double kMiddleBar = 0.45;
    if (std::abs(right) > kHalfWidth || std::abs(up) > kHalfHeight) {
        return false;
    }
    const bool onStem = right < kStroke - kHalfWidth;
    const bool onTopBar = up > kHalfHeight - kStroke;
    const bool onMiddleBar = std::abs(up - kMiddleBar + (kStroke / 2.0)) < kStroke / 2.0;
    return onStem || onTopBar || (onMiddleBar && right < kHalfWidth - kShorter);
}

// The image goes with the map: its columns along X and its rows along Y. The camera looks from +X and −Y, so
// to the right is +X and +Y, and up is −X and +Y.
[[nodiscard]] Image Letter(const Image& grass) {
    constexpr double kMiddleX = 2.5;
    constexpr double kMiddleY = 5.0;
    Image image(kLetterSide, kLetterSide);
    for (std::uint32_t row = 0; row < kLetterSide; ++row) {
        for (std::uint32_t column = 0; column < kLetterSide; ++column) {
            const double x = ((column + 0.5) / ground::kTexelsPerCell) - kMiddleX;
            const double y = ((row + 0.5) / ground::kTexelsPerCell) - kMiddleY;
            image.At(column, row) = IsOnLetter((x + y) / std::numbers::sqrt2, (y - x) / std::numbers::sqrt2)
                                        ? kLetterColor
                                        : grass.At(column % kTextureSide, row % kTextureSide);
        }
    }
    return image;
}

[[nodiscard]] core::Error NotWritten(const std::string& what, const core::Error& reason) {
    return core::Error{"could not write " + what + " of the proof scene: " + reason.message};
}

// A file of the scene as its format wrote it: its path in the cache, what it is, and its bytes, or why there
// are none.
struct Written {
    std::string name;
    std::string what;
    core::Result<std::vector<std::byte>> bytes;
};

[[nodiscard]] core::Result<std::vector<std::byte>> BytesOfImage(const Image& image) {
    const nexum::assets::TextureSize size{.width = image.Width(), .height = image.Height()};
    return nexum::assets::WriteTexture({.image = image,
                                        .original = size,
                                        .logical = size,
                                        .hasAlpha = false,
                                        .hasHoles = false,
                                        .conversionVersion = kConversionVersion,
                                        .source = {}});
}

// The image of the light: one pixel for each corner, with the line y = 0 at the bottom.
[[nodiscard]] Image LightOf(const ProofTerrain& terrain) {
    Image image(terrain.size.columns, terrain.size.rows);
    terrain.ForEach([&](GridCell corner, std::size_t place) {
        const auto shade = static_cast<std::uint8_t>(std::lround(terrain.light[place] * 255.0F));
        image.At(static_cast<std::uint32_t>(corner.x),
                 static_cast<std::uint32_t>(terrain.size.rows - 1 - corner.y)) = {
            .r = shade, .g = shade, .b = shade, .a = 255};
    });
    return image;
}

// The textures of the scenes, each with its number.
[[nodiscard]] std::array<std::pair<std::uint8_t, Image>, 6> ProofTextures() {
    Image grass = Grass();
    Image letter = Letter(grass);
    return {{{kProofGrass, std::move(grass)},
             {kProofSand, Sand()},
             {kProofLetter, std::move(letter)},
             {kProofWater, Water()},
             {kProofPaving, Paving()},
             {kProofRock, Rock()}}};
}

} // namespace

ProofTerrain::ProofTerrain(GridSize ofMap)
    : size(ofMap), lower(ofMap.CellCount(), kProofGrass), upper(ofMap.CellCount(), ground::kNoUpperTexture),
      blend(ofMap.CellCount()), heights(ofMap.CellCount(), kProofFieldHeight),
      light(ofMap.CellCount(), 1.0F) {}

void ProofTerrain::ForEach(const std::function<void(GridCell, std::size_t)>& visit) const {
    for (std::int32_t y = 0; y < size.rows; ++y) {
        for (std::int32_t x = 0; x < size.columns; ++x) {
            const GridCell cell{.x = x, .y = y};
            visit(cell, size.PlaceOf(cell));
        }
    }
}

float ProofFade(float distance, float whole, float none) noexcept {
    const float part = std::clamp((none - distance) / (none - whole), 0.0F, 1.0F);
    return part * part * (3.0F - (2.0F * part));
}

core::Result<std::vector<ProofFile>> FilesOfProofMap(assets::AttributeGridNumbers map,
                                                     const ProofTerrain& terrain,
                                                     std::span<const std::uint8_t> attributes) {
    const std::uint16_t columns = terrain.size.columns;
    const std::uint16_t rows = terrain.size.rows;
    std::vector<Written> written;
    written.push_back(
        {.name = assets::AttributeGridCacheName(map.folder, map.grid),
         .what = "the attributes",
         .bytes = nexum::assets::WriteCellField({.conversionVersion = kConversionVersion,
                                                 .source = {},
                                                 .columns = columns,
                                                 .rows = rows,
                                                 .cells = {attributes.begin(), attributes.end()}})});
    written.push_back({.name = assets::GroundGridCacheName(map.folder),
                       .what = "the ground",
                       .bytes = nexum::assets::WriteTileField({.conversionVersion = kConversionVersion,
                                                               .source = {},
                                                               .columns = columns,
                                                               .rows = rows,
                                                               .lower = terrain.lower,
                                                               .upper = terrain.upper,
                                                               .blend = terrain.blend})});
    written.push_back(
        {.name = assets::HeightFieldCacheName("World" + std::to_string(map.folder) + "/TerrainHeight"),
         .what = "the heights",
         .bytes = nexum::assets::WriteHeightField({.conversionVersion = kConversionVersion,
                                                   .source = {},
                                                   .columns = columns,
                                                   .rows = rows,
                                                   .heights = terrain.heights})});
    written.push_back({.name = ground::GroundLightCacheName(map.folder),
                       .what = "the light",
                       .bytes = BytesOfImage(LightOf(terrain))});
    for (const auto& [number, image] : ProofTextures()) {
        written.push_back({.name = ground::GroundTextureCacheName(map.folder, number),
                           .what = "a texture",
                           .bytes = BytesOfImage(image)});
    }
    std::vector<ProofFile> files;
    for (Written& file : written) {
        if (!file.bytes) {
            return tl::unexpected(NotWritten(file.what, file.bytes.error()));
        }
        files.push_back(ProofFile{.name = std::move(file.name), .bytes = *std::move(file.bytes)});
    }
    return files;
}

core::Result<ProofFile> IndexOfProofMaps(std::span<const assets::AttributeGridNumbers> maps) {
    nexum::assets::CacheIndex index;
    index.conversionVersion = kConversionVersion;
    for (const assets::AttributeGridNumbers& map : maps) {
        nexum::assets::CacheEntry entry;
        // The sources are in the order of the maps, as the index asks.
        entry.source = "proof/map" + std::to_string(index.entries.size());
        entry.outcome = nexum::assets::CacheOutcome::Converted;
        entry.resultKind = nexum::assets::CacheResultKind::CellField;
        entry.result = assets::AttributeGridCacheName(map.folder, map.grid);
        index.entries.push_back(std::move(entry));
    }
    auto bytes = nexum::assets::WriteCacheIndex(index);
    if (!bytes) {
        return tl::unexpected(NotWritten("the index", bytes.error()));
    }
    return ProofFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = *std::move(bytes)};
}

} // namespace mu::maptool
