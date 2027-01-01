#include "Mu/MapTool/SessionMap.hpp"

#include "Mu/World/MapFolders.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

SessionMap::SessionMap(const ObjectPlaces& places, MapOpening& opening, MapView& view) noexcept
    : m_places(&places), m_opening(&opening), m_view(&view) {}

void SessionMap::FollowWorld() {
    const world::Hero& hero = World().HeroState();
    if (!hero.loaded) {
        return;
    }
    if (m_map != hero.map) {
        // Whatever was dragged before the session says nothing of it.
        m_followsHero = m_followsHero || !m_map;
        m_map = hero.map;
        AskToShow(hero.id);
        OpenMapOfHero();
        return;
    }
    m_followsHero = m_followsHero && ShowsObjects();
}

bool SessionMap::ShowsObjects() const noexcept {
    const world::Hero& hero = World().HeroState();
    const AskedMap& asked = m_opening->Asked();
    return hero.loaded && asked.state != AskedMapState::None &&
           asked.numbers.folder == world::MapFolderOf(hero.map);
}

bool SessionMap::ShowsMapOfHero() const noexcept {
    return ShowsObjects() && m_opening->Asked().numbers == MapOfHero();
}

const nexum::gridrpg::AttributeGrid* SessionMap::GridOfHero() const noexcept {
    const AskedMap& asked = m_opening->Asked();
    return ShowsMapOfHero() && asked.grid ? &*asked.grid : nullptr;
}

void SessionMap::SetFollowsHero(bool follows) {
    m_followsHero = follows;
    if (follows && !ShowsObjects()) {
        OpenMapOfHero();
    }
}

void SessionMap::ShowObject(world::ObjectId id) {
    m_followsHero = m_followsHero && IsHero(World().HeroState(), id);
    AskToShow(id);
    if (!ShowsObjects()) {
        OpenMapOfHero();
    }
}

void SessionMap::PlaceView() noexcept {
    if (!ShowsObjects() || !m_view->HasMap()) {
        return;
    }
    const std::uint64_t opening = m_opening->Asked().opening;
    const bool isNew = opening != m_placedOpening;
    m_placedOpening = opening;
    const std::optional<ObjectPlace> place = TakePlace(m_toShow);
    if (!place) {
        return;
    }
    if (isNew) {
        m_view->SetPixelsPerCell(kPixelsPerCell);
    }
    m_view->CenterOn(place->middle);
}

void SessionMap::PlaceCamera(GroundView& view) noexcept {
    if (!ShowsObjects()) {
        return;
    }
    if (const std::optional<ObjectPlace> place = TakePlace(m_toShowOnGround)) {
        view.LookAt(place->middle);
    }
}

void SessionMap::AskToShow(world::ObjectId id) noexcept {
    m_toShow = id;
    m_toShowOnGround = id;
}

std::optional<ObjectPlace> SessionMap::TakePlace(std::optional<world::ObjectId>& toShow) const noexcept {
    if (!toShow && m_followsHero) {
        toShow = World().HeroState().id;
    }
    const std::optional<ObjectPlace> place = toShow ? m_places->PlaceOf(*toShow) : std::nullopt;
    toShow.reset();
    return place;
}

assets::AttributeGridNumbers SessionMap::MapOfHero() const noexcept {
    const std::uint32_t folder = world::MapFolderOf(World().HeroState().map);
    return {.folder = folder, .grid = folder};
}

void SessionMap::OpenMapOfHero() {
    if (World().HeroState().loaded) {
        m_opening->Open(MapOfHero());
    }
}

} // namespace mu::maptool
