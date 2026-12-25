#pragma once

#include <cstdint>

#include "Mu/Foundation/TickReportText.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Debug/Profiler.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"
#include "Nexum/Time/WallTimer.hpp"

namespace mu::foundation {

// The reports of the tick loop in the log, every kPeriod, with the times of the frames: what the foundation
// screen, the model viewer and the map tool share. A report never asks for memory (INV-13).
class TickReports {
public:
    // The wall time between two reports.
    static constexpr nexum::time::Seconds kPeriod{5.0};

    // `start` is the monotonic time of the first frame. `log` must outlive the reports.
    TickReports(nexum::debug::Logger& log, nexum::time::Seconds start) noexcept;

    // Writes the report of what came since the last one, when its time comes; `now` is the monotonic time of
    // the frame. It goes with the other wall timers of the frame (docs/ARCHITECTURE.md, "O quadro").
    void WriteWhenDue(nexum::time::Seconds now) noexcept;

    // Runs the ticks that the clock gave to the frame, one call of `tick` for each, and records their times
    // and the one of the frame, `frameTime`.
    template <typename Tick>
    void RunTicks(nexum::time::Seconds frameTime, const nexum::time::FrameTicks& frame, const Tick& tick) {
        for (std::uint32_t done = 0; done < frame.count; ++done) {
            NEXUM_PROFILE_SCOPE("tick");
            const nexum::time::Seconds started = m_stopwatch.Elapsed();
            tick();
            m_diagnostics.RecordTickTime(m_stopwatch.Elapsed() - started);
        }
        m_diagnostics.RecordFrame(frameTime, frame);
    }

private:
    nexum::debug::Logger* m_log;
    nexum::time::WallTimer m_timer;
    nexum::time::TickDiagnostics m_diagnostics;
    // Measures how long each tick takes, for the histogram of the reports.
    nexum::time::MonotonicClock m_stopwatch;
    TickReportText m_text;
};

} // namespace mu::foundation
