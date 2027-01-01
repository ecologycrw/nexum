// How long the processor works on each frame, without the wait for the screen: the line that the three
// windows of MuClient write at their end (TD-0024, and the times of CA-24 of slice 10), with times that the
// test chooses, and with a clock that runs. That each window writes it, whatever its end, is in
// WindowRunSummaryTest.cpp and MapSessionTest.cpp, and what the window of the tools counts, in
// ToolWindowTest.cpp.
#include <doctest/doctest.h>

#include <chrono>
#include <limits>
#include <string>
#include <thread>
#include <vector>

#include "Mu/Foundation/ProcessorTimes.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ProcessorLine.hpp"

using mu::foundation::ProcessorTimes;
using nexum::time::Seconds;
using Lines = std::vector<std::string>;

namespace {

struct TimesOfTest {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    ProcessorTimes times;

    // The lines of the log, all of them of the time, and information.
    [[nodiscard]] Lines Written() const {
        Lines lines;
        for (const auto& entry : sink.Entries()) {
            CHECK(entry.category == "time");
            CHECK(entry.level == nexum::debug::LogLevel::Info);
            lines.push_back(entry.message);
        }
        return lines;
    }
};

} // namespace

TEST_CASE("[0010-CA-24] the line of the processor has the mean, the worst 1% and the longest of all the "
          "frames of the run") {
    TimesOfTest run;
    // 1,000 frames: 990 of 2 ms, 9 of 6 ms and one of 30 ms. 99% of them are within 2 ms.
    for (int frame = 0; frame < 990; ++frame) {
        run.times.Record(Seconds{0.002});
    }
    for (int frame = 0; frame < 9; ++frame) {
        run.times.Record(Seconds{0.006});
    }
    run.times.Record(Seconds{0.030});
    SUBCASE("99% of them") {
        run.times.WriteRunSummary(run.log);
        // 2,064 ms in 1,000 frames.
        CHECK(run.Written() ==
              Lines{"the processor worked on 1000 frames after the first, mean 2.1 ms, worst "
                    "1% 2.0 ms, longest 30.0 ms, without the wait for the screen"});
    }
    SUBCASE("one frame more is above them") {
        run.times.Record(Seconds{0.006});
        run.times.Record(Seconds{0.006});
        run.times.WriteRunSummary(run.log);
        CHECK(run.Written() ==
              Lines{"the processor worked on 1002 frames after the first, mean 2.1 ms, worst "
                    "1% 6.0 ms, longest 30.0 ms, without the wait for the screen"});
    }
}

TEST_CASE("[0010-CA-24] the line of the processor is written once, also for one frame and for none") {
    TimesOfTest run;
    Lines expected{"the processor worked on no frame after the first"};
    SUBCASE("none") {}
    SUBCASE("one") {
        run.times.Record(Seconds{0.0012});
        expected = {"the processor worked on 1 frame after the first, mean 1.2 ms, worst 1% 1.2 ms, longest "
                    "1.2 ms, without the wait for the screen"};
    }
    SUBCASE("one that waited longer than it took, and one that is not a number, count as no work") {
        run.times.Record(Seconds{-0.001});
        run.times.Record(Seconds{std::numeric_limits<double>::quiet_NaN()});
        expected = {"the processor worked on 2 frames after the first, mean 0.0 ms, worst 1% 0.1 ms, longest "
                    "0.0 ms, without the wait for the screen"};
    }
    run.times.WriteRunSummary(run.log);
    CHECK(run.Written() == expected);
    run.times.Record(Seconds{0.003});
    run.times.WriteRunSummary(run.log);
    CHECK(run.Written() == expected);
}

TEST_CASE(
    "[0010-CA-24] the work on a frame goes from its start to its end, without the time that it waited") {
    TimesOfTest run;
    constexpr Seconds kWaited{0.015};
    // What comes before the start of the frame is not of it.
    std::this_thread::sleep_for(std::chrono::milliseconds{30});
    const nexum::time::MonotonicClock around;
    run.times.StartFrame();
    const nexum::time::MonotonicClock within;
    std::this_thread::sleep_for(std::chrono::milliseconds{20});
    const Seconds least = within.Elapsed() - kWaited;
    run.times.EndFrame(kWaited);
    const Seconds most = around.Elapsed() - kWaited;
    run.times.WriteRunSummary(run.log);
    REQUIRE(run.Written().size() == 1);
    processor_line::CheckMeanIsBetween(run.Written().front(), least, most);
}
