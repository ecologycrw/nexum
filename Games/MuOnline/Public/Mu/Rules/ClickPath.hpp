#pragma once

// The path of a click: the two searches that the original client makes for it, one after the other, on the
// search of the kit (Nexum/GridRpg/Movement/PathFinder.hpp).
//
// The searches come from the knowledge center, base c405ae907: its spec of the protocol of the M2 (section
// 8.2, "caminho_do_clique"). The cells are the exception: they follow the rule of the server, the stricter of
// the two (decision 4 of the spec of slice 9), so no path goes through a cell that the server would refuse.

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"

namespace mu::rules {

// The map where everybody walks. Its three parts have the same size. The memory is asked for when it is
// created, and no path asks for more (INV-13).
struct WalkGround {
    // The ground of a map with these cells, with nobody on it.
    explicit WalkGround(nexum::gridrpg::AttributeGrid cells);

    nexum::gridrpg::AttributeGrid map;
    // Who is on the map. The game marks it again at each tick, without the hero.
    nexum::gridrpg::OccupancyGrid people;
    nexum::gridrpg::PathFinder finder;
};

// The path of a click on `target`: to it, around the walls and the people, or, when that search has no path,
// to the cell that a shorter one finds nearest to it. The second search walks through people when the origin
// or the target is in the safe zone, unless someone is on the target. The cells last until the next search on
// the ground.
[[nodiscard]] nexum::gridrpg::Path FindClickPath(WalkGround& ground, nexum::gridrpg::GridCell origin,
                                                 nexum::gridrpg::GridCell target) noexcept;

// Only the first of the two searches: the path to the target, or none. It is the one for a walk that the
// server tells about, which has to end where the server said.
[[nodiscard]] nexum::gridrpg::Path FindWholePath(WalkGround& ground, nexum::gridrpg::GridCell origin,
                                                 nexum::gridrpg::GridCell target) noexcept;

// The same search, where people are not in the way. The server does not ask who is on the cells of a walk
// (section 8.2 of the same spec), so somebody else may have gone through them (WalksInView.hpp).
[[nodiscard]] nexum::gridrpg::Path FindWholePathThroughPeople(WalkGround& ground,
                                                              nexum::gridrpg::GridCell origin,
                                                              nexum::gridrpg::GridCell target) noexcept;

} // namespace mu::rules
