#include <doctest/doctest.h>

#include <cstdint>

#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

using nexum::debug::Logger;
using nexum::debug::LogLevel;
using nexum::render::FrameStats;
using nexum::render::kFrameStatsEnabled;
using nexum::render::kMostSamplersPerFrame;
using nexum::render::PassStats;
using nexum::render::WarnAboutSamplers;
using nexum::test_support::MemoryLogSink;

TEST_CASE("[0004-CA-14] only the development build counts the frames") {
    // NEXUM_RENDER_TESTS_AUTHORING comes from the preset, through Tests/CMakeLists.txt, apart from the
    // definition of the module.
    CHECK(kFrameStatsEnabled == (NEXUM_RENDER_TESTS_AUTHORING != 0));
}

TEST_CASE("[0004-CA-14] a frame above 2.048 samplers writes a warning, and a frame at 2.048 does not") {
    CHECK(kMostSamplersPerFrame == 2048);
    MemoryLogSink sink;
    Logger log{sink, LogLevel::Trace};

    WarnAboutSamplers(FrameStats{}, log);
    WarnAboutSamplers(
        FrameStats{.scene =
                       PassStats{.samplers = 2048, .draws = 2048, .triangles = 4096, .pipelineChanges = 3},
                   .overlay = PassStats{}},
        log);
    CHECK(sink.Entries().empty());

    WarnAboutSamplers(
        FrameStats{.scene =
                       PassStats{.samplers = 2049, .draws = 2049, .triangles = 4098, .pipelineChanges = 3},
                   .overlay = PassStats{}},
        log);
    REQUIRE(sink.Entries().size() == 1);
    CHECK(sink.Entries()[0].level == LogLevel::Warning);
    CHECK(sink.Entries()[0].category == "render");
    CHECK(
        sink.Entries()[0].message ==
        "the frame used 2049 samplers, more than the 2048 that Direct3D 12 may take in one frame (TD-0005)");

    // Each frame above the limit writes its own warning.
    WarnAboutSamplers(
        FrameStats{.scene = PassStats{.samplers = 70000, .draws = 1, .triangles = 1, .pipelineChanges = 1},
                   .overlay = PassStats{}},
        log);
    REQUIRE(sink.Entries().size() == 2);
    CHECK(
        sink.Entries()[1].message ==
        "the frame used 70000 samplers, more than the 2048 that Direct3D 12 may take in one frame (TD-0005)");
}

TEST_CASE("[0004-CA-14] the passes of a frame add up") {
    const FrameStats frame{
        .scene = PassStats{.samplers = 3, .draws = 2, .triangles = 10, .pipelineChanges = 1},
        .overlay = PassStats{.samplers = 2046, .draws = 7, .triangles = 5'000'000'000, .pipelineChanges = 4}};
    const PassStats total = frame.Total();
    CHECK(total.samplers == 2049);
    CHECK(total.draws == 9);
    CHECK(total.triangles == std::uint64_t{5'000'000'010});
    CHECK(total.pipelineChanges == 5);
    CHECK(total == PassStats{.samplers = 2049, .draws = 9, .triangles = 5'000'000'010, .pipelineChanges = 5});

    // Two passes that stay below the limit each, and pass it together.
    MemoryLogSink sink;
    Logger log{sink, LogLevel::Trace};
    WarnAboutSamplers(frame, log);
    CHECK(sink.Entries().size() == 1);
}

TEST_CASE("[0006-CA-11] a frame keeps the work of its scene apart from that of its overlay") {
    const PassStats scene{.samplers = 5, .draws = 5, .triangles = 12, .pipelineChanges = 4};
    const PassStats overlay{.samplers = 2, .draws = 3, .triangles = 6, .pipelineChanges = 1};
    const FrameStats frame{.scene = scene, .overlay = overlay};
    CHECK(frame.scene == scene);
    CHECK(frame.overlay == overlay);
    CHECK(frame.Total() == PassStats{.samplers = 7, .draws = 8, .triangles = 18, .pipelineChanges = 5});

    // A frame without an overlay, and one with only an overlay.
    CHECK(FrameStats{.scene = scene, .overlay = {}}.Total() == scene);
    CHECK(FrameStats{.scene = {}, .overlay = overlay}.Total() == overlay);
    CHECK(FrameStats{.scene = scene, .overlay = {}} != FrameStats{.scene = {}, .overlay = scene});
    CHECK(FrameStats{}.Total() == PassStats{});
}

TEST_CASE("[0010-CA-16] a frame keeps the work of its ground apart, and its total has it") {
    const PassStats ground{.samplers = 1, .draws = 20, .triangles = 5'000'000'000, .pipelineChanges = 1};
    const PassStats scene{.samplers = 5, .draws = 5, .triangles = 12, .pipelineChanges = 4};
    const PassStats overlay{.samplers = 2, .draws = 3, .triangles = 6, .pipelineChanges = 1};
    const FrameStats frame{.ground = ground, .scene = scene, .overlay = overlay};
    CHECK(frame.ground == ground);
    CHECK(frame.Total() ==
          PassStats{.samplers = 8, .draws = 28, .triangles = 5'000'000'018, .pipelineChanges = 6});
    CHECK(FrameStats{.ground = ground, .scene = {}, .overlay = {}} !=
          FrameStats{.ground = {}, .scene = ground, .overlay = {}});
}
