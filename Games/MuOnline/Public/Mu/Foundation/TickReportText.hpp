#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Mu/Foundation/RunTotals.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickDiagnostics.hpp"

namespace mu::foundation {

// The reports of the tick loop as lines of the log, each built in place, so writing it never asks for memory
// (INV-13).
class TickReportText {
public:
    // The line of `report`, such as "25.0 ticks per second, 0.00 ticks dropped, 300 frames, mean frame 16.7
    // ms, worst 1% 16.8 ms, longest frame 16.9 ms, ticks up to 1/2/4/8 ms and above 8 ms: 125/0/0/0/0". It
    // stays valid until the next line.
    [[nodiscard]] std::string_view Format(const nexum::time::TickReport& report) noexcept;

    // The line of the whole run, such as "the whole run: 107432 frames, mean frame 16.7 ms, worst 1% of the
    // reports from 16.8 to 18.6 ms, longest frame 120.3 ms, 1.25 ticks dropped", or "the whole run: no
    // frames". It stays valid until the next line.
    [[nodiscard]] std::string_view Format(const RunTotals& totals) noexcept;

    // The line of the work of the processor (ProcessorTimes.hpp), whose frames a report has, such as "the
    // processor worked on 299 frames after the first, mean 0.6 ms, worst 1% 1.2 ms, longest 3.4 ms, without
    // the wait for the screen", or "the processor worked on no frame after the first". It stays valid until
    // the next line.
    [[nodiscard]] std::string_view FormatWork(const nexum::time::TickReport& frames) noexcept;

private:
    void Append(std::string_view text) noexcept;
    void AppendCount(std::uint64_t value) noexcept;
    // `time` in milliseconds, with one digit after the point and without the unit.
    void AppendMilliseconds(nexum::time::Seconds time) noexcept;
    // `value` rounded to `wantedDecimals` digits after the point, at most 6. Negative and not-a-number values
    // count as zero.
    void AppendDecimal(double value, std::uint32_t wantedDecimals) noexcept;

    // Enough for the longest line; anything longer would be cut.
    std::array<char, 384> m_text{};
    std::size_t m_size = 0;
};

} // namespace mu::foundation
