#include "Mu/MapTool/SessionMap.hpp"

#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/World/MapFolders.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

using nexum::gridrpg::GridCell;

SessionMap::SessionMap(const world::WorldView& world, MapOpening& opening, MapView& view) noexcept
    : m_world(&world), m_opening(&opening), m_view(&view) {}

void SessionMap::FollowWorld() {
    const world::Hero& hero = m_world->HeroState();
    if (!hero.loaded) {
        return;
    }
    if (m_map != hero.map) {
        // Whatever was dragged before the session says nothing of it.
        m_followsHero = m_followsHero || !m_map;
        m_map = hero.map;
        m_toShow = hero.id;
        OpenMapOfHero();
        return;
    }
    m_followsHero = m_followsHero && ShowsObjects();
}

bool SessionMap::ShowsObjects() const noexcept {
    const world::Hero& hero = m_world->HeroState();
    const AskedMap& asked = m_opening->Asked();
    return hero.loaded && asked.state != AskedMapState::None &&
           asked.numbers.folder == world::MapFolderOf(hero.map);
}

const nexum::gridrpg::AttributeGrid* SessionMap::GridOfHero() const noexcept {
    const AskedMap& asked = m_opening->Asked();
    const bool isOpen = m_world->HeroState().loaded && asked.numbers == MapOfHero() && asked.grid;
    return isOpen ? &*asked.grid : nullptr;
}

void SessionMap::SetFollowsHero(bool follows) {
    m_followsHero = follows;
    if (follows && !ShowsObjects()) {
        OpenMapOfHero();
    }
}

void SessionMap::ShowObject(world::ObjectId id) {
    m_followsHero = m_followsHero && IsHero(m_world->HeroState(), id);
    m_toShow = id;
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
    if (!m_toShow && m_followsHero) {
        m_toShow = m_world->HeroState().id;
    }
    const std::optional<GridCell> cell = m_toShow ? CellOf(*m_world, *m_toShow) : std::nullopt;
    m_toShow.reset();
    if (!cell) {
        return;
    }
    if (isNew) {
        m_view->SetPixelsPerCell(kPixelsPerCell);
    }
    m_view->CenterOn(*cell);
}

assets::AttributeGridNumbers SessionMap::MapOfHero() const noexcept {
    const std::uint32_t folder = world::MapFolderOf(m_world->HeroState().map);
    return {.folder = folder, .grid = folder};
}

void SessionMap::OpenMapOfHero() {
    if (m_world->HeroState().loaded) {
        m_opening->Open(MapOfHero());
    }
}

} // namespace mu::maptool
