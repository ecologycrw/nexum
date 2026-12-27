#include "Mu/Rules/WalksInView.hpp"

#include <algorithm>
#include <span>

#include "Mu/Rules/WalkNumbers.hpp"

namespace mu::rules {

using nexum::gridrpg::FollowOutcome;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridWalk;
using nexum::gridrpg::OccupancyGrid;
using nexum::gridrpg::ServerWalk;
using world::ObjectId;

WalksInView::WalksInView(std::size_t room) : m_walkers(room, NewWalker()) {}

void WalksInView::Obey(ObjectId id, const ServerWalk& told, WalkGround* ground) {
    Walker& walker = Take(id, told.from);
    walker.walk.SkipTo(told.from);
    if (ground == nullptr || !FollowWay(walker, told, *ground)) {
        walker.walk.Place(told.to);
    }
}

void WalksInView::Place(ObjectId id, GridCell cell) {
    Take(id, cell).walk.Place(cell);
}

void WalksInView::Leave(ObjectId id) noexcept {
    if (Walker* const walker = Find(id)) {
        --m_count;
        // The last one takes the place. A copy fits in the room that is already there, for the way too, so it
        // asks for no memory; a swap would, for the vector of the way, in the checked containers of MSVC.
        *walker = m_walkers[m_count];
    }
}

void WalksInView::Advance() noexcept {
    for (Walker& walker : std::span(m_walkers).first(m_count)) {
        walker.walk.Advance(kWalkedPerTick);
    }
}

void WalksInView::MarkOn(OccupancyGrid& people) noexcept {
    for (Walker& walker : std::span(m_walkers).first(m_count)) {
        walker.marked = walker.walk.Cell();
        people.Mark(*walker.marked);
    }
}

const GridWalk* WalksInView::WalkOf(ObjectId id) const noexcept {
    const std::span<const Walker> inView = std::span(m_walkers).first(m_count);
    const auto found = std::ranges::find(inView, id, &Walker::id);
    return found == inView.end() ? nullptr : &found->walk;
}

WalksInView::Walker WalksInView::NewWalker() {
    return {.id = {}, .walk = GridWalk({}, kStepLengths, kMostPathCellsOfOthers), .marked = std::nullopt};
}

WalksInView::Walker* WalksInView::Find(ObjectId id) noexcept {
    const std::span<Walker> inView = std::span(m_walkers).first(m_count);
    const auto found = std::ranges::find(inView, id, &Walker::id);
    return found == inView.end() ? nullptr : &*found;
}

WalksInView::Walker& WalksInView::Take(ObjectId id, GridCell cell) {
    if (Walker* const known = Find(id)) {
        return *known;
    }
    if (m_count == m_walkers.size()) {
        m_walkers.push_back(NewWalker());
    }
    Walker& walker = m_walkers[m_count];
    ++m_count;
    walker.id = id;
    walker.walk.Place(cell);
    walker.marked.reset();
    return walker;
}

bool WalksInView::FollowWay(Walker& walker, const ServerWalk& told, WalkGround& ground) noexcept {
    if (walker.marked) {
        ground.people.Unmark(*walker.marked);
    }
    const bool follows =
        walker.walk.Follow(FindWholePath(ground, told.from, told.to).cells) == FollowOutcome::Following ||
        walker.walk.Follow(FindWholePathThroughPeople(ground, told.from, told.to).cells) ==
            FollowOutcome::Following;
    if (walker.marked) {
        ground.people.Mark(*walker.marked);
    }
    return follows;
}

} // namespace mu::rules
