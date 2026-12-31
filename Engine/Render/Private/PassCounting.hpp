#pragma once

#include <cstdint>

#include "Nexum/Render/FrameStats.hpp"

// How the passes count what they ask of the GPU: only in the development build (kFrameStatsEnabled). In the
// player build, every function here does nothing.

namespace nexum::render {

// A texture bound with its sampler.
inline void CountSampler(PassStats& stats) noexcept {
    if constexpr (kFrameStatsEnabled) {
        ++stats.samplers;
    }
}

// A list of triangles drawn, with three indices for each one.
inline void CountDraw(PassStats& stats, std::uint32_t indexCount) noexcept {
    if constexpr (kFrameStatsEnabled) {
        constexpr std::uint32_t kCornersPerTriangle = 3;
        ++stats.draws;
        stats.triangles += indexCount / kCornersPerTriangle;
    }
}

// A pipeline bound.
inline void CountPipelineChange(PassStats& stats) noexcept {
    if constexpr (kFrameStatsEnabled) {
        ++stats.pipelineChanges;
    }
}

} // namespace nexum::render
