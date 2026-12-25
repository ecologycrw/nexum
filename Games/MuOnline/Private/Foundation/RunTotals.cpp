#include "Mu/Foundation/RunTotals.hpp"

#include <algorithm>

namespace mu::foundation {

using nexum::time::Seconds;

void RunTotals::Add(const nexum::time::TickReport& report) noexcept {
    if (report.frames == 0) {
        return;
    }
    const bool first = frames == 0;
    const Seconds worst = report.worstOnePercentFrame;
    lowestWorstOnePercent = first ? worst : std::min(lowestWorstOnePercent, worst);
    highestWorstOnePercent = std::max(highestWorstOnePercent, worst);
    frames += report.frames;
    wallTime += report.wallTime;
    longestFrame = std::max(longestFrame, report.longestFrame);
    droppedTicks += report.droppedTicks;
}

Seconds RunTotals::MeanFrame() const noexcept {
    return frames > 0 ? wallTime / static_cast<double>(frames) : Seconds{0.0};
}

} // namespace mu::foundation
