#pragma once

#include <chrono>

#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace mu::app {

// Waits until the next tick of `ticks` is due, never longer than one tick, after a frame that the window did
// not show. A shown frame waits for the screen. This one waits for nothing, and the loop would spin, as it
// did before slice 1: with the wait, the ticks, the ping and the network keep their pace
// (specs/0001-rede-ate-o-mundo/plan.md, item 14). `frameStart` is the time of `clock` at the start of the
// frame, which advanced `ticks`. Returns how long it asked the system to wait, nothing when the tick is late:
// the system may wake the program later, so a test cannot tell it from the clock.
std::chrono::nanoseconds WaitForNextTick(const nexum::time::TickClock& ticks,
                                         const nexum::time::MonotonicClock& clock,
                                         nexum::time::Seconds frameStart);

} // namespace mu::app
