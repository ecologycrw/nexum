// The reports of the tick loop in the log and the summary of the whole run (CA-05 of slice 9), with times
// that the test chooses: what comes since the last report has no line of its own, and counts in the summary.
#include <doctest/doctest.h>

#include <string>
#include <vector>

#include "Mu/Foundation/TickReports.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

using mu::foundation::TickReports;
using nexum::time::FrameTicks;
using nexum::time::Seconds;
using Lines = std::vector<std::string>;

namespace {

struct ReportsOfTest {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    TickReports reports{log, Seconds{0.0}};

    // Frames of this time, without ticks, whose clock dropped this time in each.
    void Frames(int count, Seconds time, Seconds dropped = Seconds{0.0}) {
        for (int frame = 0; frame < count; ++frame) {
            reports.RunTicks(time, FrameTicks{.count = 0, .droppedTime = dropped}, [] {});
        }
    }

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

TEST_CASE("[0009-CA-05] the summary of the run has every frame, with the piece shorter than a report, and "
          "the mean of the frames, not of the reports") {
    ReportsOfTest run;
    // 400 frames in 4 seconds.
    run.Frames(400, Seconds{0.010});
    run.reports.WriteWhenDue(Seconds{5.0});
    // 310 frames in 6.4 seconds, whose worst 1% is the one of the slower ones, and 1.25 ticks dropped.
    run.Frames(300, Seconds{0.020});
    run.Frames(9, Seconds{0.040});
    run.Frames(1, Seconds{0.040}, Seconds{0.050});
    run.reports.WriteWhenDue(Seconds{10.0});
    // 101 frames in 3.09 seconds, without a report, with the longest of all and half a tick dropped.
    run.Frames(100, Seconds{0.030});
    run.Frames(1, Seconds{0.090}, Seconds{0.020});
    run.reports.WriteWhenDue(Seconds{13.1});

    Lines written = run.Written();
    REQUIRE(written.size() == 2);
    CHECK(written[0].find(" 400 frames, mean frame 10.0 ms, worst 1% 10.0 ms, ") != std::string::npos);
    CHECK(written[1].find(" 310 frames, mean frame 20.6 ms, worst 1% 40.0 ms, ") != std::string::npos);

    run.reports.WriteRunSummary();
    written = run.Written();
    REQUIRE(written.size() == 3);
    // 811 frames in 13.49 seconds. The mean of the three means would be 20.4 ms.
    CHECK(written[2] == "the whole run: 811 frames, mean frame 16.6 ms, worst 1% of the reports from 10.0 to "
                        "40.0 ms, longest frame 90.0 ms, 1.75 ticks dropped");
}

TEST_CASE("[0009-CA-05] the worst 1% of the piece shorter than a report counts among those of the reports") {
    ReportsOfTest run;
    run.Frames(100, Seconds{0.020});
    run.reports.WriteWhenDue(Seconds{5.0});
    SUBCASE("as the lowest") {
        run.Frames(100, Seconds{0.010});
        run.reports.WriteRunSummary();
        CHECK(run.Written().back() ==
              "the whole run: 200 frames, mean frame 15.0 ms, worst 1% of the reports from 10.0 to 20.0 ms, "
              "longest frame 20.0 ms, 0.00 ticks dropped");
    }
    SUBCASE("as the highest") {
        run.Frames(100, Seconds{0.030});
        run.reports.WriteRunSummary();
        CHECK(run.Written().back() ==
              "the whole run: 200 frames, mean frame 25.0 ms, worst 1% of the reports from 20.0 to 30.0 ms, "
              "longest frame 30.0 ms, 0.00 ticks dropped");
    }
}

TEST_CASE("[0009-CA-05] a run shorter than a report has the summary of its frames, and one without frames "
          "says so") {
    ReportsOfTest run;
    SUBCASE("three frames") {
        run.Frames(1, Seconds{0.010});
        run.Frames(1, Seconds{0.020});
        run.Frames(1, Seconds{0.030});
        run.reports.WriteRunSummary();
        CHECK(run.Written() == Lines{"the whole run: 3 frames, mean frame 20.0 ms, worst 1% of the reports "
                                     "from 30.0 to 30.0 ms, longest frame 30.0 ms, 0.00 ticks dropped"});
    }
    SUBCASE("no frames") {
        run.reports.WriteRunSummary();
        CHECK(run.Written() == Lines{"the whole run: no frames"});
    }
}

// The first frame of a window that took more than 5 seconds to start, whose report comes before its frame.
TEST_CASE("[0009-CA-05] a report without frames changes nothing in the summary") {
    ReportsOfTest run;
    run.reports.WriteWhenDue(Seconds{5.5});
    REQUIRE(run.Written().size() == 1);
    REQUIRE(run.Written().front().find(" 0 frames, ") != std::string::npos);
    run.Frames(10, Seconds{0.020});
    run.reports.WriteRunSummary();
    CHECK(run.Written().back() ==
          "the whole run: 10 frames, mean frame 20.0 ms, worst 1% of the reports from 20.0 to 20.0 ms, "
          "longest frame 20.0 ms, 0.00 ticks dropped");
}

TEST_CASE("[0009-CA-05] the summary of the run is written once") {
    ReportsOfTest run;
    run.Frames(10, Seconds{0.020});
    run.reports.WriteRunSummary();
    const Lines first = run.Written();
    REQUIRE(first.size() == 1);
    run.Frames(10, Seconds{0.030});
    run.reports.WriteRunSummary();
    CHECK(run.Written() == first);
}
