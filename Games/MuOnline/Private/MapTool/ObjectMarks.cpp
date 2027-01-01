#include "Mu/MapTool/ObjectMarks.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::GridSize;
using world::WorldObject;

namespace {

constexpr float kHeroRadius = 10.0F;
constexpr float kOtherPlayerRadius = 8.0F;
constexpr float kNpcOrMonsterRadius = 9.0F;

} // namespace

MarkKind MarkKindOf(const WorldObject& object, const world::Hero& hero) noexcept {
    if (IsHero(hero, object.id)) {
        return MarkKind::Hero;
    }
    return object.kind == world::ObjectKind::Player ? MarkKind::OtherPlayer : MarkKind::NpcOrMonster;
}

float RadiusOf(MarkKind kind) noexcept {
    switch (kind) {
    case MarkKind::Hero:
        return kHeroRadius;
    case MarkKind::OtherPlayer:
        return kOtherPlayerRadius;
    case MarkKind::NpcOrMonster:
        break;
    }
    return kNpcOrMonsterRadius;
}

ObjectMarks::ObjectMarks() {
    m_marks.reserve(kMost);
}

void ObjectMarks::Follow(const ObjectPlaces& places, GridSize map) noexcept {
    Clear();
    const world::Hero& hero = places.World().HeroState();
    if (hero.loaded && places.World().Find(hero.id) == nullptr) {
        if (const std::optional<ObjectPlace> place = places.PlaceOf(hero.id)) {
            Take(hero.id, MarkKind::Hero, *place, map);
        }
    }
    for (const MarkKind kind : {MarkKind::Hero, MarkKind::OtherPlayer, MarkKind::NpcOrMonster}) {
        TakeKind(kind, places, map);
    }
}

void ObjectMarks::Clear() noexcept {
    m_marks.clear();
    m_outside = 0;
    m_pastTheMost = 0;
}

void ObjectMarks::TakeKind(MarkKind kind, const ObjectPlaces& places, GridSize map) noexcept {
    const world::WorldView& world = places.World();
    for (const WorldObject& object : world.Objects()) {
        if (MarkKindOf(object, world.HeroState()) == kind) {
            Take(object.id, kind, places.PlaceOf(object), map);
        }
    }
}

void ObjectMarks::Take(world::ObjectId id, MarkKind kind, const ObjectPlace& place, GridSize map) noexcept {
    if (!map.Contains(place.cell)) {
        ++m_outside;
        return;
    }
    if (m_marks.size() == kMost) {
        ++m_pastTheMost;
        return;
    }
    m_marks.push_back(ObjectMark{.id = id,
                                 .kind = kind,
                                 .cell = place.cell,
                                 .middle = place.middle,
                                 .facing = place.direction ? world::StepOf(*place.direction) : std::nullopt});
}

std::optional<world::ObjectId> ObjectMarks::At(Vec2 place, const MapPicture& picture) const noexcept {
    std::optional<world::ObjectId> nearest;
    float nearestSquare = 0.0F;
    for (const ObjectMark& mark : m_marks) {
        const std::optional<Vec2> middle = picture.SeenAt(mark.middle);
        if (!middle) {
            continue;
        }
        const Vec2 away = place - *middle;
        const float square = (away.x * away.x) + (away.y * away.y);
        const float radius = RadiusOf(mark.kind);
        if (square <= radius * radius && (!nearest || square < nearestSquare)) {
            nearest = mark.id;
            nearestSquare = square;
        }
    }
    return nearest;
}

} // namespace mu::maptool
