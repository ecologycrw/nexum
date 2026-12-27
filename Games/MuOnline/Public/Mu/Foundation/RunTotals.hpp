#pragma once

#include <cstdint>

#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"

namespace mu::foundation {

// What the tick loop did in the whole run of a window, from its first frame to its last: the sum of its
// reports. Adding a report asks for no memory (INV-13).
struct RunTotals {
    // The frames of the run, and the sum of their times.
    std::uint64_t frames = 0;
    nexum::time::Seconds wallTime{0.0};
    // The lowest and the highest of the worst 1% that the reports gave: the worst 1% of the whole run would
    // need the times of all its frames.
    nexum::time::Seconds lowestWorstOnePercent{0.0};
    nexum::time::Seconds highestWorstOnePercent{0.0};
    nexum::time::Seconds longestFrame{0.0};
    // The frame time that the tick clock dropped, measured in ticks.
    double droppedTicks = 0.0;

    // Adds a report. One without frames has no times, and changes nothing.
    void Add(const nexum::time::TickReport& report) noexcept;

    // The mean of all the frames, and not the mean of the means of the reports, whose frames are not as many
    // in each. Zero without frames.
    [[nodiscard]] nexum::time::Seconds MeanFrame() const noexcept;
};

} // namespace mu::foundation
