#pragma once

// The ground of the proof scenes of the map tool (GroundCapture.hpp and MapCapture.hpp), only in the
// development build: a small map with textures, heights and a light of the Nexum's own, made in the code,
// with nothing of the game, and its files as muimport writes the ones of a map. So the scenes load it through
// the VFS and the workers, by the same code as a map of the cache.

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/ProofFiles.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::maptool {

// The textures of the scenes, by the numbers that the game gives to the ones of a map. Each one is flat
// colors in large squares, so the place where two of them meet says whether the image is sharp, and no two
// cells side by side show a seam.
inline constexpr std::uint8_t kProofGrass = 0;
inline constexpr std::uint8_t kProofSand = 2;
// The same grass with the letter "F" on it, upright for whoever looks through the camera of the game.
inline constexpr std::uint8_t kProofLetter = 3;
inline constexpr std::uint8_t kProofWater = ground::kWaterTexture;
inline constexpr std::uint8_t kProofPaving = 7;
inline constexpr std::uint8_t kProofRock = 8;

// The height of the field of a scene.
inline constexpr float kProofFieldHeight = 165.0F;

// The ground of a map: one number for each cell, or for its first corner, row by row from y = 0.
struct ProofTerrain {
    nexum::gridrpg::GridSize size;
    std::vector<std::uint8_t> lower;
    std::vector<std::uint8_t> upper;
    std::vector<std::uint8_t> blend;
    std::vector<float> heights;
    // The light of each corner, from 0 to 1.
    std::vector<float> light;

    // A level field of grass, with the whole light.
    explicit ProofTerrain(nexum::gridrpg::GridSize size);

    // Calls `visit` with each cell, which is also the corner (x, y) of the map, and its place in the lists.
    void ForEach(const std::function<void(nexum::gridrpg::GridCell, std::size_t)>& visit) const;
};

// How much of something there is at a place, from 1 at the distance `whole` or nearer to 0 at the distance
// `none` or farther, with soft ends.
[[nodiscard]] float ProofFade(float distance, float whole, float none) noexcept;

// The files of the map: the grid of the ground, the one of the attributes, the heights, the image of the
// light and every texture above.
[[nodiscard]] nexum::core::Result<std::vector<ProofFile>>
FilesOfProofMap(assets::AttributeGridNumbers map, const ProofTerrain& terrain,
                std::span<const std::uint8_t> attributes);

// The index of a cache with these maps, in their order, for the list of the maps.
[[nodiscard]] nexum::core::Result<ProofFile>
IndexOfProofMaps(std::span<const assets::AttributeGridNumbers> maps);

} // namespace mu::maptool
