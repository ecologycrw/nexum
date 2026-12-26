#pragma once

// The character that goes around by itself (CA-16 of slice 9), only in the development build and with nothing
// of ImGui: the cells of --walk, one after the other and again from the first one, until the program ends, so
// a session can walk for a long time with nobody in front of it. It only gives the orders that a player would
// give with clicks (OnlineClient::OrderWalk): the character walks in the ticks, and the server says where it
// is (INV-01).

#include <cstddef>
#include <span>
#include <vector>

#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::maptool {

class WalkRound {
public:
    // `client` is the one of the session. It and `log` must outlive the round. There is at least one point.
    // The memory is asked for here, once (INV-13).
    WalkRound(online::OnlineClient& client, std::span<const nexum::gridrpg::GridCell> points,
              nexum::debug::Logger& log);

    // Orders the character to go to the next point when the order before is over and it stands. The program
    // calls it right before each tick, so it sees every order that the player gives. While the session takes
    // no order, as before the map of the character is open and after the end of the session, it does nothing.
    //
    // An order may end with the character on another cell: there is no way to the point, or the server put it
    // elsewhere or did not answer. The log says so, once until the character is on that point again, and the
    // round goes on to the next one.
    //
    // An order of the player takes the place of the one of the round, as any newer order does. It is only a
    // detour: when it is over, the round goes on to the point that it was going to.
    void Follow() noexcept;

private:
    struct Point {
        nexum::gridrpg::GridCell cell;
        // Whether the character did not reach it the last time.
        bool wasMissed = false;
    };

    // The order to go to this point is over, with the character standing on `cell`.
    void EndOrder(Point& point, nexum::gridrpg::GridCell cell) noexcept;

    online::OnlineClient* m_client;
    nexum::debug::Logger* m_log;
    std::vector<Point> m_points;
    // The point that the character goes to.
    std::size_t m_next = 0;
    // Whether the last order of the character is the one of the round to that point.
    bool m_isOrdered = false;
};

} // namespace mu::maptool
