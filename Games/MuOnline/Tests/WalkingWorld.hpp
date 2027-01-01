#pragma once

// A world of the tests of the map tool where people walk (CA-15 of slice 9): the online client with a server
// of test (OnlineRun.hpp), to which each tick gives the events that the test wrote; and where whoever walks
// has to be at each moment, calculated here from the numbers of the plan of the slice ("A conta do ritmo é em
// números inteiros"), without the code of the client.

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/GridWalk.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

#include "OnlineRun.hpp"
#include "WalkTestMap.hpp"

namespace walking_world {

using nexum::gridrpg::GridCell;

struct WalkingWorld {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    online_run::ScriptedServer server;
    mu::online::OnlineClient client{server, log, std::nullopt};

    WalkingWorld() { server.state = mu::online::ServerState::InWorld; }

    // A frame with one tick, which takes these events.
    void Tick(std::vector<mu::world::WorldEvent> events = {}) {
        // The server gives a batch to each frame, also an empty one.
        server.batches.push_back(std::move(events));
        m_now += 0.04;
        const nexum::time::Seconds now{m_now};
        client.TakeEvents(now);
        client.AdvanceClock(now);
        client.Tick(now);
    }

    void Ticks(int count) {
        for (int tick = 0; tick < count; ++tick) {
            Tick();
        }
    }

    // Gives the client the map of the hero, who is in the world: an open field, unless the test has another.
    void GiveTheMap(nexum::gridrpg::AttributeGrid map = walk_test_map::MakeGrid()) {
        client.SetMapOfHero(std::move(map));
    }

private:
    double m_now = 0.0;
};

// The way of somebody: its cells, from the first one, and the number of the direction of each step, written
// by hand from the examples of the plan.
struct Way {
    std::vector<GridCell> cells;
    std::vector<std::uint8_t> directions;
};

// Where somebody is after a tick of a way.
struct Moment {
    // Of the step, or the last ones after the way.
    GridCell cell;
    std::uint8_t direction = 0;
    bool walks = false;
    // The point between the two cells of the step, with the cell (x, y) at the point (x, y).
    double x = 0.0;
    double y = 0.0;
};

// `ticks` ticks after whoever stood began the way: a straight step has 100,000 units, one by the corner has
// 141,421, and each tick walks 12,000. The cell changes when a step begins.
[[nodiscard]] inline Moment After(const Way& way, int ticks) {
    double walked = 12'000.0 * ticks;
    for (std::size_t step = 1; step < way.cells.size(); ++step) {
        const GridCell from = way.cells[step - 1];
        const GridCell to = way.cells[step];
        const double length = from.x == to.x || from.y == to.y ? 100'000.0 : 141'421.0;
        if (walked < length) {
            const double part = walked / length;
            return {.cell = to,
                    .direction = way.directions[step - 1],
                    .walks = true,
                    .x = from.x + ((to.x - from.x) * part),
                    .y = from.y + ((to.y - from.y) * part)};
        }
        walked -= length;
    }
    const GridCell last = way.cells.back();
    return {.cell = last,
            .direction = way.directions.back(),
            .walks = false,
            .x = static_cast<double>(last.x),
            .y = static_cast<double>(last.y)};
}

// The point of the map where the middle of a mark is at a part of the way from the tick before this one to
// this one: the middle of the cell (x, y) is half a cell after its corner, the point (x, y) of the map.
[[nodiscard]] inline nexum::core::Vec2 MiddleAt(const Way& way, int tick, float alpha) {
    const Moment before = After(way, tick - 1);
    const Moment now = After(way, tick);
    const double part = alpha;
    return {static_cast<float>(before.x + ((now.x - before.x) * part) + 0.5),
            static_cast<float>(before.y + ((now.y - before.y) * part) + 0.5)};
}

// The point of the map where the middle of somebody in this position of a walk is: a part of the way between
// the middles of two cells.
[[nodiscard]] inline nexum::core::Vec2 MiddleOf(const nexum::gridrpg::WalkPosition& position) {
    const double part = static_cast<double>(position.walked) / position.length;
    return {static_cast<float>(position.from.x + ((position.to.x - position.from.x) * part) + 0.5),
            static_cast<float>(position.from.y + ((position.to.y - position.from.y) * part) + 0.5)};
}

// Whether two points of the map are the same, but for the rounding: less than a hundredth of a pixel at the
// nearest zoom.
[[nodiscard]] inline bool SamePoint(nexum::core::Vec2 one, nexum::core::Vec2 other) {
    return std::abs(one.x - other.x) < 0.0003F && std::abs(one.y - other.y) < 0.0003F;
}

} // namespace walking_world
