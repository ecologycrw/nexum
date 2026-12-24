#pragma once

// What the tests of the memory of the frames share (INV-13): how many frames they measure and the times of
// those frames, a log output that asks for no memory, and the pieces of a session that is recorded before the
// frames, for the tests that replay it (FrameAllocationTest.cpp, ViewerFrameAllocationTest.cpp and
// MapAppFrameAllocationTest.cpp).

#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "Mu/Recording/Recorder.hpp"
#include "Mu/Recording/Recording.hpp"
#include "Mu/Session/Session.hpp"
#include "Nexum/Debug/Logger.hpp"

namespace measured_frames {

inline constexpr int kMeasuredFrames = 1000;

// Frame times in seconds, repeated in this order: frames with no tick, with one tick and with several, and
// one of 250 ms whose time above 5 ticks is dropped. 1000 frames are about 60 seconds, with a report of the
// tick loop in the log every 5 seconds, in the screens that write one.
inline constexpr std::array<double, 8> kFrameTimes{0.016, 0.017, 0.033, 0.008, 0.041, 0.1, 0.25, 0.0167};

// A log output that keeps nothing but the number of messages, so that writing to the log asks for no memory.
class CountingLogSink final : public nexum::debug::LogSink {
public:
    void Write(const nexum::debug::LogRecord& /*record*/) noexcept override { ++m_messages; }

    [[nodiscard]] std::uint64_t Messages() const noexcept { return m_messages; }

private:
    std::uint64_t m_messages = 0;
};

[[nodiscard]] inline mu::session::SessionOptions TestOptions() {
    mu::session::SessionOptions options;
    options.account = "test0";
    options.password = "test0";
    return options;
}

// The recorder of the MuClient, with its room of 16 MiB, reserved here, before the frames.
[[nodiscard]] inline mu::recording::Recorder MakeRecorder(nexum::debug::Logger& log) {
    auto made = mu::recording::Recorder::Create(
        {.nexumVersion = "0.3.0", .dialectVersion = "20404", .server = "OpenMU 0.10.1"},
        mu::recording::kRecorderRoom, log);
    REQUIRE_MESSAGE(made.has_value(), (made ? "" : made.error().message));
    return std::move(*made);
}

[[nodiscard]] inline mu::recording::Recording ReadBack(std::span<const std::byte> bytes) {
    auto read = mu::recording::ParseRecording(std::vector<std::byte>(bytes.begin(), bytes.end()));
    REQUIRE_MESSAGE(read.has_value(), (read ? "" : read.error().message));
    return std::move(*read);
}

} // namespace measured_frames
