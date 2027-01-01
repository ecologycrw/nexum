#pragma once

// The conversion of the ground of a map, as the reading gives it (GroundFile.hpp), to the tile grid of the
// engine (Nexum/Assets/TileField.hpp), as the plan of slice 10 asks ("O chão no cache" and CA-12): the grid
// of 256 × 256, with the two layers and the blend in the order of the reading, row by row from y = 0; the
// conversion version of the importer (ConversionVersion.hpp); and the SHA-256 of the whole file. The three
// parts have the same meaning in the file and in the grid, so no number changes: which image a texture number
// is comes from the game.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "MuImport/Formats/Ground/GroundFile.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/TileField.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// The count of the cells where both textures of a ground show, one over the other.
inline constexpr std::string_view kCountGroundMixedCells = "mixed cells";

enum class GroundLayer : std::uint8_t { Lower, Upper };

// A texture number in one of the layers of a ground. In the upper layer, formats::kNoUpperGroundTexture is
// the cells without a second texture.
struct GroundTexture {
    GroundLayer layer = GroundLayer::Lower;
    std::uint8_t number = 0;

    friend bool operator==(const GroundTexture&, const GroundTexture&) = default;
};

// The name of the count of the cells with a texture: "lower texture 005" or "upper texture 013", always with
// three digits, so the order of the bytes of the names is the order of the numbers.
[[nodiscard]] std::string GroundTextureCountName(GroundTexture texture);

// The other way of GroundTextureCountName: the texture whose count has this name, and nothing for any name
// that it does not give.
[[nodiscard]] std::optional<GroundTexture> GroundTextureOfCount(std::string_view name);

// Converts the ground that ReadGroundFile gave, and takes for granted what that reading promises:
// formats::kGroundCellCount values in each part. `source` is the SHA-256 of the whole ground file. The three
// parts are moved, not copied, and the grid they give passes the rules of nexum::assets::WriteTileField.
[[nodiscard]] nexum::assets::TileField ConvertGround(formats::SourceGround ground,
                                                     const nexum::core::Sha256Digest& source);

// The counts that the entry of a converted ground keeps in the index, for the report (the plan of slice 10,
// "O chão no cache", "O relatório"), in the order of the bytes of their names. `grid` is one that
// ConvertGround gave:
// - for each texture that the lower layer has, its cells, and the same for the upper layer
//   (GroundTextureCountName). The cells of a layer add up to all the cells of the grid;
// - the cells where the original game draws the upper texture over the lower one
//   (kCountGroundMixedCells), by the rule of the game (Mu/Ground/GroundCells.hpp): the cell has an upper
//   texture, which covers something at one of its four corners and not everything at all of them. The last
//   column and the last row have no corners after them, and are not drawn. Whether the map has ground there
//   is not in its file, and does not count.
[[nodiscard]] std::vector<nexum::assets::CacheCount> CountGround(const nexum::assets::TileField& grid);

} // namespace muimport::convert
