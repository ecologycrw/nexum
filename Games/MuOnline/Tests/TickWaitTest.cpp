// The wait of a window of MuClient that is not on the screen (App/Private/TickWait.hpp), which its three
// windows share. No test can take a window off the screen, so this one gives the wait the clocks of a frame.
#include <doctest/doctest.h>

#include <chrono>

#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "TickWait.hpp"

namespace {

using namespace std::chrono_literals;
using nexum::time::MonotonicClock;
using nexum::time::Seconds;
using nexum::time::TickClock;

// Longer than a tick.
constexpr std::chrono::milliseconds kLongerThanATick{60};

} // namespace

TEST_CASE("[0010-CA-06] a frame that nobody sees waits until its next tick is due") {
    const MonotonicClock clock;
    // The program was already running, for longer than a tick.
    nexum::platform::WaitFor(kLongerThanATick);
    TickClock ticks;
    // The frame begins 15 ms after a tick, so the next one is due in 25 ms.
    CHECK(ticks.AdvanceFrame(Seconds{0.055}).count == 1);
    const Seconds frameStart = clock.Elapsed();
    mu::app::WaitForNextTick(ticks, clock, frameStart);
    const Seconds waited = clock.Elapsed() - frameStart;
    CHECK(waited >= Seconds{0.025});
    CHECK(ticks.AdvanceFrame(waited).count >= 1);
}

TEST_CASE("[0010-CA-06] a frame that took longer than a tick does not wait") {
    const MonotonicClock clock;
    TickClock ticks;
    CHECK(ticks.AdvanceFrame(Seconds{0.0}).count == 0);
    const Seconds frameStart = clock.Elapsed();
    nexum::platform::WaitFor(kLongerThanATick);
    CHECK(mu::app::WaitForNextTick(ticks, clock, frameStart) == 0ns);
}
