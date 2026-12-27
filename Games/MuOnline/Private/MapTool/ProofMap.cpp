// The proof scene of the map tool (MapCapture.hpp): a map, a session and names of the Nexum's own, made in
// the code. The map is kept in memory in the files of a cache, so the tools list it and open it through the
// VFS and the workers, as they do with a cache that muimport made.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/MapTool/MapCapture.hpp"
#include "Mu/ProofFiles.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/CellField.hpp"

namespace mu::maptool {

namespace core = nexum::core;
using assets::AttributeGridNumbers;
using world::Cell;
using world::ObjectId;

namespace {

// The size of the map, with the cell of the character in the middle. At the 16 pixels for each cell with
// which the map of a session opens (SessionMap::kPixelsPerCell), it is a little wider than the panel, which
// is what keeps that whole zoom: a map that fits is shown as large as the panel. Its lower and upper edges
// are in the image.
constexpr std::uint16_t kColumns = 45;
constexpr std::uint16_t kRows = 41;
constexpr Cell kHeroCell{.x = 22, .y = 20};

// The walks. The character and the monster begin in the same tick, and in the middle of the tick 38, the
// moment of the capture, both are in the middle of a step: the character half way from (21, 20) to its cell,
// exactly, which keeps the edges of the cells on whole pixels, and the monster near half of its last step,
// from (27, 28). The way of the character leaves the safe zone, goes around the water, and ends between it
// and the cells without ground.
constexpr int kWalkTicks = 38;
constexpr Cell kHeroStart{.x = 17, .y = 20};
constexpr nexum::gridrpg::GridCell kHeroTarget{.x = 37, .y = 25};
constexpr Cell kMonsterStart{.x = 30, .y = 26};
constexpr Cell kMonsterTarget{.x = 26, .y = 29};
constexpr std::uint8_t kMonsterSteps = 4;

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

[[nodiscard]] nexum::assets::CellField ProofGrid() {
    nexum::assets::CellField field;
    field.conversionVersion = 1;
    field.columns = kColumns;
    field.rows = kRows;
    field.cells.assign(std::size_t{kColumns} * kRows, std::uint8_t{0});
    for (const Region& region : kRegions) {
        for (std::size_t y = region.bottom; y < region.bottom + region.rows; ++y) {
            for (std::size_t x = region.left; x < region.left + region.columns; ++x) {
                field.cells[(y * kColumns) + x] = region.value;
            }
        }
    }
    return field;
}

// The index with the maps of the list, whose sources are in their order.
[[nodiscard]] nexum::assets::CacheIndex ProofIndex() {
    nexum::assets::CacheIndex index;
    index.conversionVersion = 1;
    for (const AttributeGridNumbers& map : kMaps) {
        nexum::assets::CacheEntry entry;
        entry.source = "proof/map" + std::to_string(index.entries.size());
        entry.outcome = nexum::assets::CacheOutcome::Converted;
        entry.resultKind = nexum::assets::CacheResultKind::CellField;
        entry.result = assets::AttributeGridCacheName(map.folder, map.grid);
        index.entries.push_back(std::move(entry));
    }
    return index;
}

[[nodiscard]] core::Result<std::vector<ProofFile>> FilesOfScene() {
    auto grid = nexum::assets::WriteCellField(ProofGrid());
    if (!grid) {
        return core::MakeError("could not write the map of the proof scene: " + grid.error().message);
    }
    auto index = nexum::assets::WriteCacheIndex(ProofIndex());
    if (!index) {
        return core::MakeError("could not write the index of the proof scene: " + index.error().message);
    }
    const AttributeGridNumbers map = kMaps.front();
    std::vector<ProofFile> files;
    files.push_back(
        ProofFile{.name = assets::AttributeGridCacheName(map.folder, map.grid), .bytes = std::move(*grid)});
    files.push_back(
        ProofFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = std::move(*index)});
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

// The character on the safe zone, the other player on the water, the standing monster on the F, whose color
// is the nearest to the one of its mark, and the one that walks later, turned to a side where it never goes.
[[nodiscard]] std::vector<world::WorldEvent> EntryOfScene() {
    return {world::HeroLoaded{
                .id = kHero, .map = kMapOnServer, .position = kHeroStart, .stats = {}, .maxima = {}},
            PlayerAt(kHero, "Herói", kHeroStart, kTurnedUp),
            PlayerAt(kOtherPlayer, "Vizinho", {.x = 35, .y = 16}, kTurnedLeft),
            MonsterAt(kStandingMonster, kStandingType, {.x = 10, .y = 25}, kTurnedDown),
            MonsterAt(kWalkingMonster, kWalkingType, kMonsterStart, kTurnedRight)};
}

[[nodiscard]] std::vector<world::WorldEvent> WalksOfScene() {
    return {world::ObjectStartedWalking{.id = kWalkingMonster,
                                        .source = kMonsterStart,
                                        .target = kMonsterTarget,
                                        .rotation = kTurnedRight,
                                        .stepCount = kMonsterSteps}};
}

} // namespace

core::Result<MapProofScene> MakeMapProofScene() {
    auto files = FilesOfScene();
    if (!files) {
        return tl::unexpected(files.error());
    }
    auto cache = MountProofFiles(std::move(*files));
    if (!cache) {
        return tl::unexpected(cache.error());
    }
    return MapProofScene{.cache = std::move(*cache),
                         .map = kMaps.front(),
                         .characters = ProofMonsters(),
                         .entry = EntryOfScene(),
                         .walks = WalksOfScene(),
                         .target = kHeroTarget,
                         .walkTicks = kWalkTicks,
                         .heroCell = world::GridCellOf(kHeroCell)};
}

} // namespace mu::maptool
