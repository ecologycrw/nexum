#pragma once

#include "Mu/Foundation/TickReportText.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"

namespace mu::foundation {

// How long the processor works on each frame of a window, from the start of the frame until it is on its way
// to the GPU, without the wait for the screen: what the three windows of MuClient write to the log at their
// end, with the summary of the times of the frames (TickReports). The whole time of a frame says how often
// the screen changes, and not how much of it was work. It asks for no memory (INV-13).
class ProcessorTimes {
public:
    // A frame starts now, by a monotonic clock of its own.
    void StartFrame() noexcept { m_started = m_clock.Elapsed(); }

    // The frame that started last is on its way to the GPU. `waited` is the part of its time that it waited
    // for the screen (nexum::render::WindowTarget::LastScreenWait).
    void EndFrame(nexum::time::Seconds waited) noexcept { Record(m_clock.Elapsed() - m_started - waited); }

    // Adds a frame on which the processor worked for this long.
    void Record(nexum::time::Seconds work) noexcept;

    // Writes one line about all the frames, once, after the last one. Its worst 1% is the one of the whole
    // run. After the first call, it does nothing.
    void WriteRunSummary(nexum::debug::Logger& log) noexcept;

private:
    nexum::time::MonotonicClock m_clock;
    nexum::time::Seconds m_started{0.0};
    // Only of the frames, without any tick: its report comes once, at the end.
    nexum::time::TickDiagnostics m_frames;
    bool m_summaryWritten = false;
    TickReportText m_text;
};

} // namespace mu::foundation
