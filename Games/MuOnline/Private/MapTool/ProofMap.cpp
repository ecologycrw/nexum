// The proof scene of the map tool (MapCapture.hpp): a map, a session and names of the Nexum's own, made in
// the code. The map is kept in memory in the files of a cache, so the tools list it and open it through the
// VFS and the workers, as they do with a cache that muimport made.

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/ProofFiles.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "ProofTerrain.hpp"

namespace mu::maptool {

namespace core = nexum::core;
using assets::AttributeGridNumbers;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using world::Cell;
using world::ObjectId;

namespace {

// The size of the map. At the 16 pixels for each cell with which the map of a session opens
// (SessionMap::kPixelsPerCell), it is a little wider than the panel, which is what keeps that whole zoom: a
// map that fits is shown as large as the panel. Seen from above, its lower and upper edges are in the image.
constexpr GridSize kSize{.columns = 45, .rows = 41};

// Where everybody is. The character and a monster begin to walk in the same tick, and in the middle of the
// tick 38, the moment of the capture, both are in the middle of a step: the character half way to its cell,
// exactly, and the monster near half of its last step.
constexpr int kWalkTicks = 38;
constexpr std::uint8_t kMonsterSteps = 4;
struct Cast {
    Cell heroStart;
    GridCell heroTarget;
    // Of the character at that moment.
    Cell heroCell;
    Cell otherPlayer;
    Cell standingMonster;
    Cell monsterStart;
    Cell monsterTarget;
    std::optional<GridCell> pointed;
};

// Seen from above, the character is in the middle of the map, which keeps the edges of the cells on whole
// pixels. Its way leaves the safe zone, goes around the water, and ends between it and the cells without
// ground. The other player is on the water, and the standing monster on the F, whose color is the nearest to
// the one of its mark.
constexpr Cast kCastSeenFromAbove{.heroStart = {.x = 17, .y = 20},
                                  .heroTarget = {.x = 37, .y = 25},
                                  .heroCell = {.x = 22, .y = 20},
                                  .otherPlayer = {.x = 35, .y = 16},
                                  .standingMonster = {.x = 10, .y = 25},
                                  .monsterStart = {.x = 30, .y = 26},
                                  .monsterTarget = {.x = 26, .y = 29},
                                  .pointed = std::nullopt};

// The camera of the game sees about 14 cells around the character, so on the ground everybody is nearer: the
// character between the water, the safe zone and the cells without ground, and its way goes up the hill. The
// pointer is on the bank of the water.
constexpr Cast kCastOnGround{.heroStart = {.x = 36, .y = 25},
                             .heroTarget = {.x = 24, .y = 28},
                             .heroCell = {.x = 31, .y = 25},
                             .otherPlayer = {.x = 26, .y = 24},
                             .standingMonster = {.x = 30, .y = 31},
                             .monsterStart = {.x = 38, .y = 24},
                             .monsterTarget = {.x = 34, .y = 27},
                             .pointed = GridCell{.x = 34, .y = 23}};

// The maps of the list, in its order: the one of the scene first, one with a number of two digits, and one
// with a grid of a state of its map.
constexpr std::array<AttributeGridNumbers, 4> kMaps{{{.folder = 1, .grid = 1},
                                                     {.folder = 2, .grid = 2},
                                                     {.folder = 31, .grid = 31},
                                                     {.folder = 31, .grid = 311}}};
// The number on the server of the map of the first of them (Mu/World/MapFolders.hpp).
constexpr std::uint16_t kMapOnServer = 0;

// The cells from (left, bottom), as many as the two sizes say, with one value.
struct Region {
    std::size_t left = 0;
    std::size_t bottom = 0;
    std::size_t columns = 0;
    std::size_t rows = 0;
    std::uint8_t value = 0;
};

// The regions, painted in this order over the common ground. X grows to the right and Y grows up. The
// special height and the action are also where only the client walks.
constexpr std::array<Region, 9> kRegions{{
    // The F, at the left: the stem, the bar at the top and the one in the middle.
    {.left = 4, .bottom = 13, .columns = 3, .rows = 23, .value = world::kNoPassage},
    {.left = 7, .bottom = 33, .columns = 8, .rows = 3, .value = world::kNoPassage},
    {.left = 7, .bottom = 24, .columns = 5, .rows = 3, .value = world::kNoPassage},
    {.left = 17, .bottom = 15, .columns = 11, .rows = 11, .value = world::kSafeZone},
    // In a corner of the safe zone, the cells with two attributes.
    {.left = 25, .bottom = 23, .columns = 2, .rows = 2, .value = world::kSafeZone | world::kNoPassage},
    {.left = 32, .bottom = 28, .columns = 9, .rows = 8, .value = world::kNoGround},
    {.left = 33, .bottom = 9, .columns = 8, .rows = 14, .value = world::kWater},
    {.left = 4, .bottom = 4, .columns = 9, .rows = 5, .value = world::kSpecialHeight},
    {.left = 18, .bottom = 4, .columns = 9, .rows = 5, .value = world::kAction},
}};

// The objects around the character, each turned to a side of its own (Mu/World/Directions.hpp).
constexpr ObjectId kHero{0x0200};
constexpr ObjectId kOtherPlayer{0x0201};
constexpr ObjectId kStandingMonster{0x0021};
constexpr ObjectId kWalkingMonster{0x0022};
constexpr std::uint16_t kStandingType = 1;
constexpr std::uint16_t kWalkingType = 2;
constexpr std::uint8_t kTurnedDown = 1;
constexpr std::uint8_t kTurnedRight = 3;
constexpr std::uint8_t kTurnedUp = 5;
constexpr std::uint8_t kTurnedLeft = 7;

[[nodiscard]] std::vector<std::uint8_t> ProofAttributes() {
    std::vector<std::uint8_t> cells(kSize.CellCount());
    for (const Region& region : kRegions) {
        for (std::size_t y = region.bottom; y < region.bottom + region.rows; ++y) {
            for (std::size_t x = region.left; x < region.left + region.columns; ++x) {
                cells[(y * kSize.columns) + x] = region.value;
            }
        }
    }
    return cells;
}

// How far a corner is from a region, in cells; 0 at its edges and inside it.
[[nodiscard]] float DistanceTo(const Region& region, GridCell corner) noexcept {
    const auto outside = [](std::int32_t place, std::size_t first, std::size_t count) {
        const auto start = static_cast<std::int32_t>(first);
        return std::max({start - place, place - (start + static_cast<std::int32_t>(count)), 0});
    };
    return std::hypot(static_cast<float>(outside(corner.x, region.left, region.columns)),
                      static_cast<float>(outside(corner.y, region.bottom, region.rows)));
}

// What is seen on the ground of a region: a texture, which goes softly into the grass around it.
struct Covering {
    std::size_t region = 0;
    std::uint8_t texture = 0;
};
constexpr std::size_t kSafeZoneRegion = 3;
constexpr std::size_t kWaterRegion = 6;
constexpr std::array<Covering, 7> kCoverings{{{.region = 0, .texture = kProofRock},
                                              {.region = 1, .texture = kProofRock},
                                              {.region = 2, .texture = kProofRock},
                                              {.region = kSafeZoneRegion, .texture = kProofPaving},
                                              {.region = kWaterRegion, .texture = kProofSand},
                                              {.region = 7, .texture = kProofRock},
                                              {.region = 8, .texture = kProofSand}}};
// How far around the regions their textures go, in cells. The sand of the water goes farther, over its bank.
constexpr float kCoveringEnd = 1.0F;
constexpr float kBankEnd = 2.0F;

// How far the sand goes over the water, from its edge.
constexpr float kSandOverWater = 1.5F;

// The water is lower than the field, and its bank goes down to it.
constexpr float kWaterDepth = 75.0F;
// A hill, where the way of the character ends on the ground.
constexpr float kHillX = 24.0F;
constexpr float kHillY = 29.0F;
constexpr float kHillRadius = 4.0F;
constexpr float kHillHeight = 100.0F;

// How far a corner of the water is from its edge.
[[nodiscard]] float DepthInWater(GridCell corner) noexcept {
    const Region& water = kRegions.at(kWaterRegion);
    const auto inside = [](std::int32_t place, std::size_t first, std::size_t count) {
        const auto start = static_cast<std::int32_t>(first);
        return std::min(place - start, start + static_cast<std::int32_t>(count) - place);
    };
    return static_cast<float>(
        std::min(inside(corner.x, water.left, water.columns), inside(corner.y, water.bottom, water.rows)));
}

// What covers the grass at a corner, and how much, from 0 to 1. The regions are too far from each other for
// two of them to meet there.
struct CoverAtCorner {
    std::uint8_t texture = ground::kNoUpperTexture;
    float part = 0.0F;
};
[[nodiscard]] CoverAtCorner CoverAt(GridCell corner) noexcept {
    CoverAtCorner most;
    for (const Covering& covering : kCoverings) {
        const bool isWater = covering.region == kWaterRegion;
        const float distance = DistanceTo(kRegions.at(covering.region), corner);
        float part = ProofFade(distance, 0.0F, isWater ? kBankEnd : kCoveringEnd);
        if (isWater && distance <= 0.0F) {
            part = ProofFade(DepthInWater(corner), 0.0F, kSandOverWater);
        }
        if (part > most.part) {
            most = {.texture = covering.texture, .part = part};
        }
    }
    return most;
}

// What goes over the base of a cell: what covers the most of one of its corners.
[[nodiscard]] std::uint8_t UpperTextureOf(GridCell cell) noexcept {
    CoverAtCorner most;
    for (const GridCell step : {GridCell{.x = 0, .y = 0}, GridCell{.x = 1, .y = 0}, GridCell{.x = 1, .y = 1},
                                GridCell{.x = 0, .y = 1}}) {
        const CoverAtCorner cover = CoverAt({.x = cell.x + step.x, .y = cell.y + step.y});
        if (cover.part > most.part) {
            most = cover;
        }
    }
    return most.texture;
}

// The ground of the map, by the same regions: the same place has the same thing in the two tabs of the tool.
[[nodiscard]] ProofTerrain ProofGroundOfMap(std::span<const std::uint8_t> attributes) {
    ProofTerrain terrain(kSize);
    terrain.ForEach([&terrain, attributes](GridCell cell, std::size_t place) {
        if (attributes[place] == world::kWater) {
            terrain.lower[place] = kProofWater;
        }
        terrain.upper[place] = UpperTextureOf(cell);
        terrain.blend[place] = static_cast<std::uint8_t>(
            std::lround(CoverAt(cell).part * static_cast<float>(ground::kWholeBlend)));
        const float fromWater = DistanceTo(kRegions.at(kWaterRegion), cell);
        const float fromHill =
            std::hypot(static_cast<float>(cell.x) - kHillX, static_cast<float>(cell.y) - kHillY);
        terrain.heights[place] += (kHillHeight * ProofFade(fromHill, 0.0F, kHillRadius)) -
                                  (kWaterDepth * ProofFade(fromWater, 0.0F, kBankEnd));
    });
    return terrain;
}

[[nodiscard]] core::Result<std::vector<ProofFile>> FilesOfScene() {
    const std::vector<std::uint8_t> attributes = ProofAttributes();
    auto files = FilesOfProofMap(kMaps.front(), ProofGroundOfMap(attributes), attributes);
    if (!files) {
        return files;
    }
    auto index = IndexOfProofMaps(kMaps);
    if (!index) {
        return tl::unexpected(index.error());
    }
    files->push_back(*std::move(index));
    return files;
}

[[nodiscard]] characters::CharactersData ProofMonsters() {
    characters::CharactersData data;
    for (const auto& [number, name] :
         {std::pair{kStandingType, "Monstro parado"}, std::pair{kWalkingType, "Monstro andando"}}) {
        characters::Monster monster;
        monster.number = number;
        monster.name = name;
        data.monsters.push_back(std::move(monster));
    }
    return data;
}

[[nodiscard]] world::ObjectEntered PlayerAt(ObjectId id, std::string_view name, Cell cell,
                                            std::uint8_t rotation) {
    world::ObjectEntered player;
    player.id = id;
    player.kind = world::ObjectKind::Player;
    player.position = cell;
    player.target = cell;
    player.rotation = rotation;
    player.name = world::ObjectName::FromBytes(std::as_bytes(std::span(name)));
    return player;
}

[[nodiscard]] world::ObjectEntered MonsterAt(ObjectId id, std::uint16_t type, Cell cell,
                                             std::uint8_t rotation) {
    world::ObjectEntered monster;
    monster.id = id;
    monster.kind = world::ObjectKind::NpcOrMonster;
    monster.position = cell;
    monster.target = cell;
    monster.rotation = rotation;
    monster.typeNumber = type;
    return monster;
}

// Everybody before the walks. The monster that walks later is turned to a side where it never goes.
[[nodiscard]] std::vector<world::WorldEvent> EntryOfScene(const Cast& cast) {
    return {world::HeroLoaded{
                .id = kHero, .map = kMapOnServer, .position = cast.heroStart, .stats = {}, .maxima = {}},
            PlayerAt(kHero, "Herói", cast.heroStart, kTurnedUp),
            PlayerAt(kOtherPlayer, "Vizinho", cast.otherPlayer, kTurnedLeft),
            MonsterAt(kStandingMonster, kStandingType, cast.standingMonster, kTurnedDown),
            MonsterAt(kWalkingMonster, kWalkingType, cast.monsterStart, kTurnedRight)};
}

[[nodiscard]] std::vector<world::WorldEvent> WalksOfScene(const Cast& cast) {
    return {world::ObjectStartedWalking{.id = kWalkingMonster,
                                        .source = cast.monsterStart,
                                        .target = cast.monsterTarget,
                                        .rotation = kTurnedRight,
                                        .stepCount = kMonsterSteps}};
}

} // namespace

core::Result<MapProofScene> MakeMapProofScene(MapProofCenter center) {
    auto files = FilesOfScene();
    if (!files) {
        return tl::unexpected(files.error());
    }
    auto cache = MountProofFiles(std::move(*files));
    if (!cache) {
        return tl::unexpected(cache.error());
    }
    const Cast& cast = center == MapProofCenter::OnlyMap ? kCastSeenFromAbove : kCastOnGround;
    return MapProofScene{.cache = std::move(*cache),
                         .map = kMaps.front(),
                         .characters = ProofMonsters(),
                         .entry = EntryOfScene(cast),
                         .walks = WalksOfScene(cast),
                         .target = cast.heroTarget,
                         .walkTicks = kWalkTicks,
                         .heroCell = world::GridCellOf(cast.heroCell),
                         .pointedCell = cast.pointed};
}

} // namespace mu::maptool
