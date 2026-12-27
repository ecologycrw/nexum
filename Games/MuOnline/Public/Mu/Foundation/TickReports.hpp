#pragma once

#include <cstdint>

#include "Mu/Foundation/RunTotals.hpp"
#include "Mu/Foundation/TickReportText.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Debug/Profiler.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"
#include "Nexum/Time/WallTimer.hpp"

namespace mu::foundation {

// The reports of the tick loop in the log, every kPeriod, with the times of the frames, and the summary of
// the whole run at its end: what the foundation screen, the model viewer and the map tool share. Neither a
// report nor the summary asks for memory (INV-13).
class TickReports {
public:
    // The wall time between two reports.
    static constexpr nexum::time::Seconds kPeriod{5.0};

    // `start` is the monotonic time of the first frame. `log` must outlive the reports.
    TickReports(nexum::debug::Logger& log, nexum::time::Seconds start) noexcept;

    // Writes the report of what came since the last one, when its time comes; `now` is the monotonic time of
    // the frame. It goes with the other wall timers of the frame (docs/ARCHITECTURE.md, "O quadro").
    void WriteWhenDue(nexum::time::Seconds now) noexcept;

    // Writes the summary of the whole run, once, after its last frame: every report, and what came since the
    // last one, which is shorter than kPeriod, has no line of its own and counts as one more report. A run
    // shorter than kPeriod is only that piece, and one without frames says so. After the first call, it does
    // nothing.
    void WriteRunSummary() noexcept;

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
    // What came since the last report, which also goes to the totals of the run.
    [[nodiscard]] nexum::time::TickReport TakeReport() noexcept;

    nexum::debug::Logger* m_log;
    nexum::time::WallTimer m_timer;
    nexum::time::TickDiagnostics m_diagnostics;
    // Measures how long each tick takes, for the histogram of the reports.
    nexum::time::MonotonicClock m_stopwatch;
    RunTotals m_run;
    bool m_summaryWritten = false;
    TickReportText m_text;
};

} // namespace mu::foundation
