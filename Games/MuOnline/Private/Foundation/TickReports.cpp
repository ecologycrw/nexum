#include "Mu/Foundation/TickReports.hpp"

namespace mu::foundation {

namespace {

constexpr nexum::debug::LogCategory kTimeCategory{"time"};

} // namespace

TickReports::TickReports(nexum::debug::Logger& log, nexum::time::Seconds start) noexcept
    : m_log(&log), m_timer(start, kPeriod) {}

void TickReports::WriteWhenDue(nexum::time::Seconds now) noexcept {
    if (m_timer.Fire(now)) {
        m_log->Info(kTimeCategory, m_text.Format(TakeReport()));
    }
}

void TickReports::WriteRunSummary() noexcept {
    if (m_summaryWritten) {
        return;
    }
    m_summaryWritten = true;
    static_cast<void>(TakeReport());
    m_log->Info(kTimeCategory, m_text.Format(m_run));
}

nexum::time::TickReport TickReports::TakeReport() noexcept {
    const nexum::time::TickReport report = m_diagnostics.TakeReport();
    m_run.Add(report);
    return report;
}

} // namespace mu::foundation
