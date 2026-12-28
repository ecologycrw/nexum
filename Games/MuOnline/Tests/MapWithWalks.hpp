#pragma once

// The map tool with a session in which people walk, for the tests of the marks (MapMarksTest.cpp and
// MapWalkTest.cpp) and of the orders of the player (MapOrdersTest.cpp), only in the development build: the
// maps, as large as the ones of the game and with nothing of them, the character in the middle of the panel
// and a monster beside it, and where a point of the map is on the screen, worked out from the place of the
// panel.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "WalkTestMap.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace map_with_walks {

using nexum::core::Vec2;

inline constexpr mu::assets::AttributeGridNumbers kLorencia{.folder = 1, .grid = 1};
// A map of the session opens with this many pixels for each cell.
inline constexpr float kPixels = 16.0F;

// The character stands in (128, 128), in the middle of the panel, and the monster, 6 cells to its right.
inline constexpr mu::world::Cell kHeroCell{128, 128};
inline constexpr mu::world::Cell kMonsterStart{134, 128};

// The file of a map with these cells.
[[nodiscard]] inline map_test_cache::CacheFile FileOf(mu::assets::AttributeGridNumbers map,
                                                      const nexum::gridrpg::AttributeGrid& grid) {
    std::vector<std::uint8_t> cells;
    cells.reserve(grid.Size().CellCount());
    for (std::int32_t y = 0; y < grid.Rows(); ++y) {
        for (std::int32_t x = 0; x < grid.Columns(); ++x) {
            cells.push_back(grid.At({.x = x, .y = y}).value());
        }
    }
    return map_test_cache::GridFile(map, grid.Columns(), grid.Rows(), std::move(cells));
}

// The same with an open field with these areas on it.
[[nodiscard]] inline map_test_cache::CacheFile
MapWith(mu::assets::AttributeGridNumbers map, std::initializer_list<walk_test_map::Area> areas = {}) {
    return FileOf(map, walk_test_map::MakeGrid(areas));
}

// A cache whose only map is the one of the character, an open field.
[[nodiscard]] inline std::vector<map_test_cache::CacheFile> OpenField() {
    std::vector<map_test_cache::CacheFile> files;
    files.push_back(map_test_cache::IndexFile(
        {{nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf(kLorencia)}}));
    files.push_back(MapWith(kLorencia));
    return files;
}

// Puts the character and the monster in the world.
inline void Enter(walking_world::WalkingWorld& walks, mu::world::Cell monster = kMonsterStart) {
    mu::world::HeroLoaded hero = world_events::Hero();
    hero.position = kHeroCell;
    walks.Tick({hero, world_events::Player(world_events::kHero, "test0Dk", kHeroCell),
                world_events::Monster(world_events::kMonster, 14, monster)});
}

// The tool that shows the walks, with only the panel Map and the Inspector.
struct ToolWithTheMap {
    walking_world::WalkingWorld walks;
    map_shell::MapShell tool;

    explicit ToolWithTheMap(std::vector<map_test_cache::CacheFile> files = OpenField(),
                            mu::world::Cell monster = kMonsterStart)
        : tool(std::move(files), {}, map_shell::kStoreRoom, map_shell::kTarget, &walks.client) {
        Enter(walks, monster);
        tool.WaitForTheSession();
    }

    // The place of a point of the map on the screen, with a point of it in the middle of the panel, where a
    // pixel is not cut.
    [[nodiscard]] Vec2 PlaceOf(Vec2 point, Vec2 middle) const {
        const Vec2 place = map_shell::MiddleOf(tool.view.Area());
        return {std::floor(place.x + 0.5F) + ((point.x - middle.x) * kPixels),
                std::floor(place.y + 0.5F) - ((point.y - middle.y) * kPixels)};
    }
    // The same with the character standing in the middle.
    [[nodiscard]] Vec2 PlaceOf(Vec2 point) const { return PlaceOf(point, Vec2{128.5F, 128.5F}); }

    // What the GPU draws at a part of the tick.
    [[nodiscard]] nexum::core::Image PictureAt(float alpha) {
        tool.alpha = alpha;
        tool.Frame();
        return tool.Picture();
    }
};

} // namespace map_with_walks
