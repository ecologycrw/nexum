#include "Nexum/Render/FrameStats.hpp"

#include "Nexum/Debug/LogLine.hpp"

namespace nexum::render {

namespace {

constexpr debug::LogCategory kRender{"render"};

} // namespace

FrameStats& FrameStats::operator+=(const FrameStats& other) noexcept {
    samplers += other.samplers;
    draws += other.draws;
    triangles += other.triangles;
    pipelineChanges += other.pipelineChanges;
    return *this;
}

void WarnAboutSamplers(const FrameStats& frame, debug::Logger& log) noexcept {
    if (frame.samplers <= kMostSamplersPerFrame) {
        return;
    }
    debug::LogLine line;
    line.Append("the frame used ")
        .AppendNumber(frame.samplers)
        .Append(" samplers, more than the ")
        .AppendNumber(kMostSamplersPerFrame)
        .Append(" that Direct3D 12 may take in one frame (TD-0005)");
    log.Warning(kRender, line.View());
}

} // namespace nexum::render
