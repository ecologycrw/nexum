#include "Mu/MapTool/ObjectMarks.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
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

void ObjectMarks::Follow(const ObjectPlaces& places, const MapView& view) noexcept {
    Clear();
    const world::Hero& hero = places.World().HeroState();
    if (hero.loaded && places.World().Find(hero.id) == nullptr) {
        if (const std::optional<ObjectPlace> place = places.PlaceOf(hero.id)) {
            Take(hero.id, MarkKind::Hero, *place, view);
        }
    }
    for (const MarkKind kind : {MarkKind::Hero, MarkKind::OtherPlayer, MarkKind::NpcOrMonster}) {
        TakeKind(kind, places, view);
    }
}

void ObjectMarks::Clear() noexcept {
    m_marks.clear();
    m_outside = 0;
    m_pastTheMost = 0;
}

void ObjectMarks::TakeKind(MarkKind kind, const ObjectPlaces& places, const MapView& view) noexcept {
    const world::WorldView& world = places.World();
    for (const WorldObject& object : world.Objects()) {
        if (MarkKindOf(object, world.HeroState()) == kind) {
            Take(object.id, kind, places.PlaceOf(object), view);
        }
    }
}

void ObjectMarks::Take(world::ObjectId id, MarkKind kind, const ObjectPlace& place,
                       const MapView& view) noexcept {
    if (!view.HasCell(place.cell)) {
        ++m_outside;
        return;
    }
    if (m_marks.size() == kMost) {
        ++m_pastTheMost;
        return;
    }
    const bool hasLine = place.cameFrom && view.HasCell(*place.cameFrom);
    m_marks.push_back(ObjectMark{.id = id,
                                 .kind = kind,
                                 .cell = place.cell,
                                 .middle = place.middle,
                                 .from = hasLine ? place.cameFrom : std::nullopt,
                                 .facing = place.direction ? world::StepOf(*place.direction) : std::nullopt});
}

std::optional<world::ObjectId> ObjectMarks::At(Vec2 place, const MapView& view) const noexcept {
    std::optional<world::ObjectId> nearest;
    float nearestSquare = 0.0F;
    for (const ObjectMark& mark : m_marks) {
        const Vec2 away = place - view.PlaceOf(mark.middle);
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
