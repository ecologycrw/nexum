#include "TickWait.hpp"

#include "Nexum/Platform/Wait.hpp"

namespace mu::app {

std::chrono::nanoseconds WaitForNextTick(const nexum::time::TickClock& ticks,
                                         const nexum::time::MonotonicClock& clock,
                                         nexum::time::Seconds frameStart) {
    const std::chrono::nanoseconds wait = ticks.UntilNextTick(clock.Elapsed() - frameStart);
    nexum::platform::WaitFor(wait);
    return wait;
}

} // namespace mu::app
