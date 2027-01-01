#include "Mu/MapTool/HeroOrders.hpp"

#include <cstddef>

#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Mu/Rules/WalkNumbers.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"

namespace mu::maptool {

using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GridWalk;
using online::OrderOutcome;

namespace {

// The mark, the cell of the step, what is left of any walk, and the rest of the path of the order.
constexpr std::size_t kMostPoints = 2 + (2 * rules::kPredictionLimits.mostPathCells);

} // namespace

HeroOrders::HeroOrders(online::OnlineClient* client, const SessionMap& session)
    : m_client(client), m_session(&session) {
    m_way.reserve(kMostPoints);
}

void HeroOrders::WalkTo(GridCell target) noexcept {
    m_refusal = WhyNot();
    if (!m_refusal) {
        static_cast<void>(m_client->OrderWalk(target));
    }
}

void HeroOrders::Follow(GridSize map) noexcept {
    if (m_refusal != WhyNot()) {
        m_refusal.reset();
    }
    m_way.clear();
    const rules::HeroWalk* const hero = m_client != nullptr ? m_client->WalkOfHero() : nullptr;
    if (hero == nullptr) {
        return;
    }
    const GridWalk& walk = hero->Walk();
    const std::optional<ObjectPlace> place = m_session->Places().PlaceOf(m_session->World().HeroState().id);
    if (!place || (!walk.IsWalking() && hero->CellsToAsk().empty())) {
        return;
    }
    m_way.push_back(place->middle);
    const GridCell now = walk.Cell();
    const bool isWhole = AddToWay(std::span(&now, 1), map) && AddToWay(walk.CellsAhead(), map) &&
                         AddToWay(hero->CellsToAsk(), map);
    if (!isWhole) {
        m_way.clear();
    }
}

std::optional<GridCell> HeroOrders::Target() const noexcept {
    const rules::HeroWalk* const hero = m_client != nullptr ? m_client->WalkOfHero() : nullptr;
    return hero != nullptr ? OrderedCellOf(*hero) : std::nullopt;
}

// The reasons of the session first: without one that takes orders, the map does not matter.
std::optional<WalkRefusal> HeroOrders::WhyNot() const noexcept {
    if (m_client == nullptr) {
        return WalkRefusal::NoSession;
    }
    const OrderOutcome answer = m_client->CheckOrder();
    if (answer == OrderOutcome::NotInWorld) {
        const bool wasInWorld = m_session->World().HeroState().loaded;
        return wasInWorld ? WalkRefusal::SessionOver : WalkRefusal::NotInWorldYet;
    }
    if (answer == OrderOutcome::ServerTakesNone) {
        return WalkRefusal::Replay;
    }
    if (!m_session->ShowsObjects()) {
        return WalkRefusal::OtherMap;
    }
    if (answer == OrderOutcome::NoMap) {
        return WalkRefusal::NoGrid;
    }
    if (!m_session->ShowsMapOfHero()) {
        return WalkRefusal::OtherState;
    }
    // The client keeps the grid that it got before, and the map that is open lost it: nobody sees the cells
    // where the click goes.
    return m_session->GridOfHero() == nullptr ? std::optional(WalkRefusal::NoGrid) : std::nullopt;
}

bool HeroOrders::AddToWay(std::span<const GridCell> cells, GridSize map) noexcept {
    for (const GridCell cell : cells) {
        if (!map.Contains(cell)) {
            return false;
        }
        // Whoever stands is already in the middle of its cell, and a line has no use for a point twice.
        if (const nexum::core::Vec2 middle = MiddlePointOf(cell); m_way.back() != middle) {
            m_way.push_back(middle);
        }
    }
    return true;
}

} // namespace mu::maptool
