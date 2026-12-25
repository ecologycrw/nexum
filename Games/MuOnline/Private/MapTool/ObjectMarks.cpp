#include "Mu/MapTool/ObjectMarks.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::GridCell;
using world::WorldObject;

namespace {

constexpr float kHeroRadius = 10.0F;
constexpr float kOtherPlayerRadius = 8.0F;
constexpr float kNpcOrMonsterRadius = 9.0F;

// The mark of the character before its object is in view: the data of the character say only its cell.
[[nodiscard]] ObjectMark MarkOfHero(const world::Hero& hero) noexcept {
    return ObjectMark{.id = hero.id,
                      .kind = MarkKind::Hero,
                      .cell = GridCellOf(hero.position),
                      .from = std::nullopt,
                      .facing = std::nullopt};
}

// While an object walks, the direction that the server said is the one before the walk
// (ObjectStartedWalking), and nobody knows the one at the end of it.
[[nodiscard]] ObjectMark MarkOf(const WorldObject& object, MarkKind kind) noexcept {
    return ObjectMark{.id = object.id,
                      .kind = kind,
                      .cell = CellOfObject(object),
                      .from = object.Walking() ? std::optional(GridCellOf(object.position)) : std::nullopt,
                      .facing = object.Walking() ? std::nullopt : world::StepOf(object.rotation)};
}

} // namespace

bool IsHero(const world::Hero& hero, world::ObjectId id) noexcept {
    return hero.loaded && id == hero.id;
}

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

GridCell GridCellOf(world::Cell cell) noexcept {
    return GridCell{.x = cell.x, .y = cell.y};
}

GridCell CellOfObject(const WorldObject& object) noexcept {
    return GridCellOf(object.target);
}

std::optional<GridCell> CellOf(const world::WorldView& world, world::ObjectId id) noexcept {
    if (const WorldObject* const object = world.Find(id)) {
        return CellOfObject(*object);
    }
    const world::Hero& hero = world.HeroState();
    return IsHero(hero, id) ? std::optional(GridCellOf(hero.position)) : std::nullopt;
}

ObjectMarks::ObjectMarks() {
    m_marks.reserve(kMost);
}

void ObjectMarks::Follow(const world::WorldView& world, const MapView& view) noexcept {
    Clear();
    const world::Hero& hero = world.HeroState();
    if (hero.loaded && world.Find(hero.id) == nullptr) {
        Take(MarkOfHero(hero), view);
    }
    for (const MarkKind kind : {MarkKind::Hero, MarkKind::OtherPlayer, MarkKind::NpcOrMonster}) {
        TakeKind(kind, world, view);
    }
}

void ObjectMarks::Clear() noexcept {
    m_marks.clear();
    m_outside = 0;
    m_pastTheMost = 0;
}

void ObjectMarks::TakeKind(MarkKind kind, const world::WorldView& world, const MapView& view) noexcept {
    for (const WorldObject& object : world.Objects()) {
        if (MarkKindOf(object, world.HeroState()) == kind) {
            Take(MarkOf(object, kind), view);
        }
    }
}

void ObjectMarks::Take(const ObjectMark& mark, const MapView& view) noexcept {
    if (!view.HasCell(mark.cell)) {
        ++m_outside;
        return;
    }
    if (m_marks.size() == kMost) {
        ++m_pastTheMost;
        return;
    }
    ObjectMark& taken = m_marks.emplace_back(mark);
    if (taken.from && !view.HasCell(*taken.from)) {
        taken.from.reset();
    }
}

std::optional<world::ObjectId> ObjectMarks::At(Vec2 place, const MapView& view) const noexcept {
    std::optional<world::ObjectId> nearest;
    float nearestSquare = 0.0F;
    for (const ObjectMark& mark : m_marks) {
        const Vec2 away = place - view.MiddleOf(mark.cell);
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
