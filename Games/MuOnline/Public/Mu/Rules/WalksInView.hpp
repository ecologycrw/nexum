#pragma once

// The walks of the other players and of the monsters in view, tick by tick. The server only tells where a
// walk starts and where it ends (section 8 of the protocol spec of the knowledge center, base b53c704c6), so
// the client looks for the way between the two, with the same search as the hero (Mu/Rules/ClickPath.hpp).
// The way may not be the one that they took on the server, but it always ends where the server said (INV-01).
//
// It knows no event and no view of the world: the game tells it who left and what the server said about each
// one, in cells. The hero is not here (Mu/Rules/HeroWalk.hpp).

#include <cstddef>
#include <optional>
#include <vector>

#include "Mu/Rules/ClickPath.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"

namespace mu::rules {

// In each tick, the game tells first what the server said (Obey, Place, Leave), then walks (Advance) and, at
// the end, marks where everybody is (MarkOn).
class WalksInView {
public:
    // Room for this many people. The memory is asked for here, once (INV-13). With more of them it grows, as
    // the view of the world does.
    explicit WalksInView(std::size_t room);

    // The server told that somebody walks. Whoever was not here comes in. They are on the first cell at
    // once, without a jump when they were on it or on their way to it, and walk from there to the last one,
    // around the walls and the people. When the people leave no way, they walk through them.
    //
    // They are on the last cell at once when nobody can tell the way: without the ground, which is null while
    // the game does not have the map; with a cell outside it; when the walls leave no way; or when every way
    // is longer than kMostPathCellsOfOthers.
    void Obey(world::ObjectId id, const nexum::gridrpg::ServerWalk& told, WalkGround* ground);

    // The server told where somebody is: they stand there at once. Whoever was not here comes in.
    void Place(world::ObjectId id, nexum::gridrpg::GridCell cell);

    // Somebody left the view.
    void Leave(world::ObjectId id) noexcept;

    // One tick of every walk.
    void Advance() noexcept;

    // Marks the cell where each one is now on the people of the ground, which has nobody of them marked. It
    // comes after every Clear, because nobody is in their own way: Obey takes the mark of whoever walks out
    // of the search.
    void MarkOn(nexum::gridrpg::OccupancyGrid& people) noexcept;

    // Where somebody is, with the way that they still have, or null when they are not here. It lasts until
    // someone comes or leaves.
    [[nodiscard]] const nexum::gridrpg::GridWalk* WalkOf(world::ObjectId id) const noexcept;

private:
    struct Walker {
        world::ObjectId id;
        nexum::gridrpg::GridWalk walk;
        // The cell of the last MarkOn, or nothing for whoever came after it.
        std::optional<nexum::gridrpg::GridCell> marked;
    };

    [[nodiscard]] static Walker NewWalker();
    // The one with this id, or null.
    [[nodiscard]] Walker* Find(world::ObjectId id) noexcept;
    // The one with this id, who comes in on `cell` if they were not here.
    [[nodiscard]] Walker& Take(world::ObjectId id, nexum::gridrpg::GridCell cell);
    // Whether there was a way between the two cells, which they now follow.
    [[nodiscard]] static bool FollowWay(Walker& walker, const nexum::gridrpg::ServerWalk& told,
                                        WalkGround& ground) noexcept;

    // The room, all of it ready from the start: the first m_count ones are in view, in any order, and the
    // others wait for whoever comes.
    std::vector<Walker> m_walkers;
    std::size_t m_count = 0;
};

} // namespace mu::rules
