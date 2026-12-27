#pragma once

// The walk of the hero: the order of the player to go to a cell, in requests of up to 13 steps, on the
// prediction of the kit (Nexum/GridRpg/Movement/PredictedWalk.hpp). It knows no packet: a request is the
// cells of its path, and what the server told comes as cells too.
//
// The hero goes on alone until the cell of the order, or as near as the searches take them. The original
// stops at the end of the first path; going on is a choice of the Nexum (decision 3 of the spec of slice 9).

#include <cstddef>
#include <optional>
#include <span>
#include <vector>

#include "Mu/Rules/ClickPath.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/GridRpg/Movement/PredictedWalk.hpp"

namespace mu::rules {

// In each tick, the game tells first what the server said (Obey, Place, Stop), then takes the request
// (NextRequest) and, at the end, walks (Advance).
//
// The ground is the map of the hero, or null while the game does not have it: then nobody looks for a path.
// It is the same map during a whole order.
class HeroWalk {
public:
    // The hero stands on `cell`, where the server has them. The memory is asked for here, once (INV-13).
    explicit HeroWalk(nexum::gridrpg::GridCell cell);

    // The player orders the hero to go to `target`. The order takes the place of the one before, and its
    // first request may go before the hero ends the path of that one.
    void GoTo(nexum::gridrpg::GridCell target) noexcept;

    // The cell that the hero is ordered to go to, until they arrive or the order ends in another way.
    [[nodiscard]] const std::optional<nexum::gridrpg::GridCell>& Target() const noexcept { return m_target; }

    // The request to send now, which the hero already walks: from the cell where they are to its last one.
    // Empty when there is nothing to ask. The cells last until the next call that changes the walk.
    //
    // On the way of an older order, the first request of a new one only waits for the second half of the step
    // that the hero is on, and for room among the ones without an answer. Any other request, also the first
    // one of a hero who stands, waits until the hero stands at the end of the last one, the server answered
    // it and, after an answer that came late, had the time to get there too (PredictedWalk::IsSettled): it
    // corrects whoever starts far from where it has them. At the end of a path, the hero looks for another
    // one, and the order is over when there is none.
    [[nodiscard]] std::span<const nexum::gridrpg::GridCell> NextRequest(WalkGround* ground) noexcept;

    // The hero repeats a request that left in a recorded session: the cells of its command, from 2 to
    // WalkCommand::kMostCells of them. It goes in place of NextRequest, in the tick in which it left, and
    // waits for its answer as any other. Nobody looks for a path, and no order is left. The hero is on its
    // first cell at once, also when the ticks of the replay had them a little before or past it.
    void Repeat(std::span<const nexum::gridrpg::GridCell> request) noexcept;

    // The server told that the hero walks: the answer to a request, or a walk that nobody asked for, which
    // the hero walks too. An order that asked for something ends, unless the server walks all that it asked
    // for. One that did not ask yet stays, here and in Place and in Advance: it is newer than what the server
    // answers.
    void Obey(const nexum::gridrpg::ServerWalk& walk, WalkGround* ground) noexcept;

    // The server told where the hero is: they stand there at once.
    void Place(nexum::gridrpg::GridCell cell) noexcept;

    // The session is over: the hero stands when the step that already began ends, without any order.
    void Stop() noexcept;

    // One tick of the walk. When it gave up, the server did not answer in time, and the hero is back on the
    // last cell that it confirmed.
    [[nodiscard]] nexum::gridrpg::TickOutcome Advance() noexcept;

    // Where the hero is, with the rest of the path of the last request.
    [[nodiscard]] const nexum::gridrpg::GridWalk& Walk() const noexcept { return m_prediction.Walk(); }

    // The cells of the path of the order after the ones of the last request.
    [[nodiscard]] std::span<const nexum::gridrpg::GridCell> CellsToAsk() const noexcept;

    // How many requests went, and how each one ended.
    [[nodiscard]] const nexum::gridrpg::RequestCounts& Counts() const noexcept {
        return m_prediction.Counts();
    }

private:
    // Looks for the path of the order from the cell of the hero, and says whether there is one.
    [[nodiscard]] bool FindPath(WalkGround* ground) noexcept;
    void EndOrder() noexcept;
    // Ends the order if it already asked for something.
    void EndAskedOrder() noexcept;

    nexum::gridrpg::PredictedWalk m_prediction;
    std::optional<nexum::gridrpg::GridCell> m_target;
    // Whether the order already asked for something.
    bool m_hasAsked = false;
    // The path of the order, whole, in a room reserved for the longest one, or empty before a search.
    std::vector<nexum::gridrpg::GridCell> m_path;
    // Where the next request starts in it: at the last cell of the one before.
    std::size_t m_nextStart = 0;
};

} // namespace mu::rules
