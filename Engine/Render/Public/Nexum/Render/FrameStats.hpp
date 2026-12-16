#pragma once

#include <cstdint>

#include "Nexum/Debug/Logger.hpp"

// What the GPU was asked to do in a frame, counted only in the development build (IV.9.6 of the reference
// spec, ADR 0029). NEXUM_FRAME_STATS_ENABLED comes from Engine/Render/CMakeLists.txt.

#ifndef NEXUM_FRAME_STATS_ENABLED
#error "NEXUM_FRAME_STATS_ENABLED is missing: link the target to Nexum::Render"
#endif

namespace nexum::render {

// Whether this build counts the frames: the development build does, the player build does not.
inline constexpr bool kFrameStatsEnabled = NEXUM_FRAME_STATS_ENABLED != 0;

// More samplers than this in one frame may go past the end of the sampler heap of the Direct3D 12 backend of
// SDL 3.4.20, and break the frame or the GPU (TD-0005).
inline constexpr std::uint32_t kMostSamplersPerFrame = 2048;

// The work of one frame on its target. In the player build (kFrameStatsEnabled false), every number stays 0.
// Only the scenes of 3D and the overlays over them are counted: the clears and the copies of textures are
// drawn by SDL itself, with pipelines and samplers of its own.
struct FrameStats {
    // Each texture bound with its sampler to a draw. The Direct3D 12 of SDL may take a descriptor of its
    // sampler heap for each one, so this is the most the frame takes from that heap.
    std::uint32_t samplers = 0;
    // The meshes drawn, and the commands of the overlay.
    std::uint32_t draws = 0;
    // The triangles of the meshes and of the commands drawn.
    std::uint64_t triangles = 0;
    // Each time a pipeline is bound, the first one of each scene and of each overlay included.
    std::uint32_t pipelineChanges = 0;

    // Adds the work of another pass of the same frame.
    FrameStats& operator+=(const FrameStats& other) noexcept;

    friend bool operator==(const FrameStats&, const FrameStats&) = default;
};

// Writes a warning to `log`, in the category "render", when the frame used more than kMostSamplersPerFrame
// samplers. The frame that draws calls it once, after its last pass. It never asks for memory (INV-13).
void WarnAboutSamplers(const FrameStats& frame, debug::Logger& log) noexcept;

} // namespace nexum::render
