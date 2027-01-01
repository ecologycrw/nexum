#pragma once

// The line of the log about the work of the processor on the frames (Mu/Foundation/ProcessorTimes.hpp), for
// the tests of the windows that write it.

#include <doctest/doctest.h>

#include <charconv>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace processor_line {

// Half of the last digit that the line gives.
inline constexpr nexum::time::Seconds kRounding{0.000'05};

// The lines about the processor in a log.
[[nodiscard]] inline std::vector<std::string> LinesIn(const nexum::test_support::MemoryLogSink& sink) {
    std::vector<std::string> lines;
    for (const auto& entry : sink.Entries()) {
        if (entry.category == "time" && entry.message.starts_with("the processor worked on ")) {
            lines.push_back(entry.message);
        }
    }
    return lines;
}

// How the line of a program that showed this many frames starts: the one that shows the window does not
// count.
[[nodiscard]] inline std::string StartOf(int shown) {
    if (shown <= 1) {
        return "the processor worked on no frame after the first";
    }
    return "the processor worked on " + std::to_string(shown - 1) +
           (shown == 2 ? " frame after the first, mean " : " frames after the first, mean ");
}

// The mean that the line gives.
[[nodiscard]] inline nexum::time::Seconds MeanIn(std::string_view line) {
    constexpr std::string_view kBefore = "mean ";
    const std::size_t start = line.find(kBefore);
    REQUIRE(start != std::string_view::npos);
    const std::string_view number = line.substr(start + kBefore.size());
    double milliseconds = 0.0;
    const auto read = std::from_chars(number.data(), number.data() + number.size(), milliseconds);
    REQUIRE(read.ec == std::errc{});
    return nexum::time::Seconds{milliseconds / 1000.0};
}

// The mean that the line gives is between two times that the test measured around the same work. The three
// are of the real clock, so a computer that is busy makes all of them longer.
inline void CheckMeanIsBetween(std::string_view line, nexum::time::Seconds least, nexum::time::Seconds most) {
    const nexum::time::Seconds mean = MeanIn(line);
    CHECK_MESSAGE(mean >= least - kRounding, line);
    CHECK_MESSAGE(mean <= most + kRounding, line);
}

// The work that the line of a program gives to all its frames together is a part of the time that they took,
// which the test measured around each one. So each frame counts from its own start, and not from before it.
inline void CheckWorkIsWithin(std::string_view line, int shown, nexum::time::Seconds framesTook) {
    REQUIRE(shown > 1);
    const double frames = shown - 1;
    CHECK_MESSAGE(MeanIn(line) * frames <= framesTook + (kRounding * frames), line, ", in ",
                  framesTook.count() * 1000.0, " ms");
}

} // namespace processor_line
