#include "Mu/Foundation/ProcessorTimes.hpp"

#include "Nexum/Time/TickClock.hpp"

namespace mu::foundation {

namespace {

constexpr nexum::debug::LogCategory kTimeCategory{"time"};

} // namespace

void ProcessorTimes::Record(nexum::time::Seconds work) noexcept {
    m_frames.RecordFrame(work, nexum::time::FrameTicks{});
}

void ProcessorTimes::WriteRunSummary(nexum::debug::Logger& log) noexcept {
    if (m_summaryWritten) {
        return;
    }
    m_summaryWritten = true;
    log.Info(kTimeCategory, m_text.FormatWork(m_frames.TakeReport()));
}

} // namespace mu::foundation
