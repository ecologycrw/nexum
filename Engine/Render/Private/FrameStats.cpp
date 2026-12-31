#include "Nexum/Render/FrameStats.hpp"

#include <cstdint>

#include "Nexum/Debug/LogLine.hpp"

namespace nexum::render {

namespace {

constexpr debug::LogCategory kRender{"render"};

} // namespace

PassStats FrameStats::Total() const noexcept {
    return PassStats{.samplers = ground.samplers + scene.samplers + overlay.samplers,
                     .draws = ground.draws + scene.draws + overlay.draws,
                     .triangles = ground.triangles + scene.triangles + overlay.triangles,
                     .pipelineChanges =
                         ground.pipelineChanges + scene.pipelineChanges + overlay.pipelineChanges};
}

void WarnAboutSamplers(const FrameStats& frame, debug::Logger& log) noexcept {
    const std::uint32_t samplers = frame.Total().samplers;
    if (samplers <= kMostSamplersPerFrame) {
        return;
    }
    debug::LogLine line;
    line.Append("the frame used ")
        .AppendNumber(samplers)
        .Append(" samplers, more than the ")
        .AppendNumber(kMostSamplersPerFrame)
        .Append(" that Direct3D 12 may take in one frame (TD-0005)");
    log.Warning(kRender, line.View());
}

} // namespace nexum::render
