#include "Mu/MapTool/ObjectPlaces.hpp"

#include "Mu/MapTool/MapView.hpp"
#include "Mu/World/Directions.hpp"

namespace mu::maptool {

using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridWalk;
using world::GridCellOf;
using world::WorldObject;

namespace {

[[nodiscard]] ObjectPlace StandingOn(GridCell cell) noexcept {
    return ObjectPlace{.cell = cell,
                       .middle = MiddlePointOf(cell),
                       .goal = std::nullopt,
                       .cameFrom = std::nullopt,
                       .direction = std::nullopt};
}

// The place of whoever walks, or stands after a walk, `alpha` after the tick before the last one.
[[nodiscard]] ObjectPlace PlaceOn(const GridWalk& walk, float alpha) noexcept {
    ObjectPlace place = StandingOn(walk.Cell());
    // The kit counts from the cell (x, y) at the point (x, y), and the map from the corner of the cell.
    place.middle =
        PointBetweenTicks(walk.PositionBefore(), walk.Position(), alpha) + MiddlePointOf(GridCell{});
    if (walk.IsWalking()) {
        const auto ahead = walk.CellsAhead();
        place.goal = ahead.empty() ? walk.Cell() : ahead.back();
    }
    if (const auto step = walk.Direction()) {
        place.direction = world::DirectionOf(*step);
    }
    return place;
}

} // namespace

bool IsHero(const world::Hero& hero, world::ObjectId id) noexcept {
    return hero.loaded && id == hero.id;
}

ObjectPlaces::ObjectPlaces(const world::WorldView& world, const online::OnlineClient* client) noexcept
    : m_world(&world), m_client(client) {}

ObjectPlace ObjectPlaces::PlaceOf(const WorldObject& object) const noexcept {
    if (const GridWalk* const walk = WalkOf(object.id)) {
        ObjectPlace place = PlaceOn(*walk, m_alpha);
        if (!place.direction) {
            place.direction = object.rotation;
        }
        return place;
    }
    ObjectPlace place = StandingOn(GridCellOf(object.target));
    if (object.Walking()) {
        place.cameFrom = GridCellOf(object.position);
    } else {
        place.direction = object.rotation;
    }
    return place;
}

std::optional<ObjectPlace> ObjectPlaces::PlaceOf(world::ObjectId id) const noexcept {
    if (const WorldObject* const object = m_world->Find(id)) {
        return PlaceOf(*object);
    }
    const world::Hero& hero = m_world->HeroState();
    if (!IsHero(hero, id)) {
        return std::nullopt;
    }
    const GridWalk* const walk = WalkOf(id);
    return walk != nullptr ? PlaceOn(*walk, m_alpha) : StandingOn(GridCellOf(hero.position));
}

const GridWalk* ObjectPlaces::WalkOf(world::ObjectId id) const noexcept {
    return m_client != nullptr ? m_client->WalkOf(id) : nullptr;
}

} // namespace mu::maptool
