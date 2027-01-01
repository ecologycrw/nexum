// The proof scene of the ground (GroundCapture.hpp; specs/0010-chao-em-3d/spec.md, "Prova visual"): a map of
// 22 x 22 cells of the Nexum's own, seen by the camera of the game over its middle, with everything that the
// spec asks for in one image. On the screen, +Y goes up to the right and −X up to the left.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/GroundCapture.hpp"
#include "Mu/ProofFiles.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "ProofTerrain.hpp"

namespace mu::maptool {

namespace core = nexum::core;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;

namespace {

constexpr GridSize kSize{.columns = 22, .rows = 22};
constexpr assets::AttributeGridNumbers kMap{.folder = 1, .grid = 1};

// The cells from `first` up to the one before `end`, along X and along Y.
struct Block {
    GridCell first;
    GridCell end;

    [[nodiscard]] constexpr bool Has(GridCell cell) const noexcept {
        return cell.x >= first.x && cell.y >= first.y && cell.x < end.x && cell.y < end.y;
    }
};

// The river goes along X, between the rows of corners 4 and 9: its bed is level and lower than the field, and
// its banks go down to it along one cell and a half at each side.
constexpr float kRiverMiddle = 6.5F;
constexpr float kBedHalfWidth = 1.5F;
constexpr float kBankHalfWidth = 3.5F;
constexpr float kRiverDepth = 100.0F;
constexpr Block kWaterCells{.first = {.x = 0, .y = 4}, .end = {.x = kSize.columns, .y = 9}};
// How much sand there is at each row of corners from the river: none on its bed, and whole at the edge of the
// water, where it covers the last cells of it.
constexpr float kSandOverWater = 1.0F;
constexpr float kSandWhole = 2.5F;
constexpr float kSandOverGrass = 4.5F;

// The path leaves the river along Y, in soft bends, and the sand of it goes into the grass at its sides.
constexpr float kPathColumn = 16.3F;
constexpr float kPathBend = 0.9F;
constexpr float kPathTurn = 0.55F;
constexpr float kPathHalfWidth = 0.3F;
constexpr float kPathEnd = 1.8F;

// The hill, of rock at its top.
constexpr float kHillX = 5.0F;
constexpr float kHillY = 14.0F;
constexpr float kHillRadius = 3.0F;
constexpr float kHillHeight = 150.0F;
constexpr Block kHillCells{.first = {.x = 0, .y = 11}, .end = {.x = 9, .y = 19}};

// The cells whose texture has the letter. It repeats at every 8 cells, and these have it once.
constexpr Block kLetterCells{.first = {.x = 8, .y = 10}, .end = {.x = 14, .y = 16}};

constexpr Block kHole{.first = {.x = 9, .y = 18}, .end = {.x = 11, .y = 20}};

// The shade is only in the light of the map, over the path and the level field: nothing else is darker.
constexpr float kShadeX = 14.5F;
constexpr float kShadeY = 16.0F;
constexpr float kShadeWhole = 1.2F;
constexpr float kShadeEnd = 3.6F;
constexpr float kShade = 0.5F;

[[nodiscard]] float DistanceTo(GridCell corner, float x, float y) noexcept {
    return std::hypot(static_cast<float>(corner.x) - x, static_cast<float>(corner.y) - y);
}

// How much sand there is at a corner: the banks of the river, on both of their sides, and the path, which
// starts at the bank.
[[nodiscard]] float SandAt(GridCell corner) noexcept {
    const float fromRiver = std::abs(static_cast<float>(corner.y) - kRiverMiddle);
    const float bank = fromRiver < kSandWhole ? 1.0F - ProofFade(fromRiver, kSandOverWater, kSandWhole)
                                              : ProofFade(fromRiver, kSandWhole, kSandOverGrass);
    if (static_cast<float>(corner.y) < kRiverMiddle + kSandWhole) {
        return bank;
    }
    const float column = kPathColumn + (kPathBend * std::sin(static_cast<float>(corner.y) * kPathTurn));
    return std::max(bank,
                    ProofFade(std::abs(static_cast<float>(corner.x) - column), kPathHalfWidth, kPathEnd));
}

[[nodiscard]] float HillAt(GridCell corner) noexcept {
    return ProofFade(DistanceTo(corner, kHillX, kHillY), 0.0F, kHillRadius);
}

[[nodiscard]] ProofTerrain TerrainOfScene() {
    ProofTerrain terrain(kSize);
    terrain.ForEach([&terrain](GridCell cell, std::size_t place) {
        const float fromRiver = std::abs(static_cast<float>(cell.y) - kRiverMiddle);
        terrain.heights[place] += (kHillHeight * HillAt(cell)) -
                                  (kRiverDepth * ProofFade(fromRiver, kBedHalfWidth, kBankHalfWidth));
        terrain.light[place] =
            1.0F - (kShade * ProofFade(DistanceTo(cell, kShadeX, kShadeY), kShadeWhole, kShadeEnd));
        if (kWaterCells.Has(cell)) {
            terrain.lower[place] = kProofWater;
        } else if (kLetterCells.Has(cell)) {
            terrain.lower[place] = kProofLetter;
        }
        // At the corners where the cells with rock meet the ones with sand, there is none of the two.
        const bool onHill = kHillCells.Has(cell);
        terrain.upper[place] = onHill ? kProofRock : kProofSand;
        terrain.blend[place] = static_cast<std::uint8_t>(
            std::lround((onHill ? HillAt(cell) : SandAt(cell)) * static_cast<float>(ground::kWholeBlend)));
    });
    return terrain;
}

[[nodiscard]] std::vector<std::uint8_t> AttributesOfScene() {
    std::vector<std::uint8_t> attributes(kSize.CellCount());
    for (std::int32_t y = kHole.first.y; y < kHole.end.y; ++y) {
        for (std::int32_t x = kHole.first.x; x < kHole.end.x; ++x) {
            attributes[kSize.PlaceOf({.x = x, .y = y})] = world::kNoGround;
        }
    }
    return attributes;
}

} // namespace

core::Result<std::unique_ptr<nexum::assets::Vfs>> MakeGroundProofScene() {
    auto files = FilesOfProofMap(kMap, TerrainOfScene(), AttributesOfScene());
    if (!files) {
        return tl::unexpected(files.error());
    }
    auto index = IndexOfProofMaps(std::span(&kMap, 1));
    if (!index) {
        return tl::unexpected(index.error());
    }
    files->push_back(*std::move(index));
    return MountProofFiles(*std::move(files));
}

} // namespace mu::maptool
