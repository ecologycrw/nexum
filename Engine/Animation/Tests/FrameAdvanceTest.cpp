// The advance of the frame at each tick (CA-10 of slice 4). The engine applies the rules that the game gives
// (ClipRules): these tests use numbers of their own, and the table of the knowledge center, which needs the
// numbers of the game, is tested in the module of the game. The expected values were calculated from the
// description of each rule.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <sstream>
#include <string>

#include <doctest/doctest.h>

#include "Nexum/Animation/ClipRules.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"

namespace {

using nexum::animation::AdvanceFrame;
using nexum::animation::ClipEnd;
using nexum::animation::ClipRules;
using nexum::animation::ClipTiming;
using nexum::animation::FrameAdvance;
using nexum::animation::RepeatPeriod;

constexpr double kTolerance = 0.00001;

// Rules of the tests, with every rule on: a clip that stops at the end stays at N − 0.25, and a frame at 0
// jumps to N − 1.
constexpr ClipRules kTestRules{
    .stopBeforeEnd = 0.25F, .frameAtZeroJumpsToEnd = true, .sameRotation = 0.0F, .shortestBlend = 0.0F};

struct AdvanceCase {
    float frame;
    float speed;
    ClipTiming timing;
    double expectedFrame;
    bool expectedFinished;
};

[[nodiscard]] std::string TextOf(const AdvanceCase& row, const FrameAdvance& advanced) {
    std::ostringstream text;
    text.precision(9);
    text << "frame " << row.frame << ", speed " << row.speed << ", N = " << row.timing.keyCount
         << (row.timing.end == ClipEnd::Repeat ? ", repeats" : ", stops at the end")
         << (row.timing.lockRootXY ? ", root locked" : "") << ": got " << advanced.frame
         << (advanced.finished ? ", finished" : ", goes on");
    return text.str();
}

void CheckAdvance(const AdvanceCase& row) {
    const FrameAdvance advanced = AdvanceFrame(row.frame, row.speed, row.timing);
    INFO(TextOf(row, advanced));
    CHECK(std::abs(static_cast<double>(advanced.frame) - row.expectedFrame) < kTolerance);
    CHECK(advanced.finished == row.expectedFinished);
}

[[nodiscard]] ClipTiming Timing(std::uint16_t keyCount, ClipEnd end, bool lockRootXY,
                                const ClipRules& rules = ClipRules{}) {
    return ClipTiming{keyCount, lockRootXY, end, 0.0F, rules};
}

} // namespace

TEST_CASE("[0004-CA-10] the frame moves by the speed, and a clip that repeats goes back by its period") {
    const AdvanceCase rows[] = {
        {9.75F, 0.5F, Timing(10, ClipEnd::Repeat, false), 0.25, true},
        {8.75F, 0.5F, Timing(10, ClipEnd::Repeat, true), 0.25, true},
        {2.0F, 0.0F, Timing(10, ClipEnd::Repeat, false), 2.0, false},
        // The fraction and the keys beyond the period stay.
        {9.5F, 2.75F, Timing(10, ClipEnd::Repeat, false), 2.25, true},
        {0.0F, 10.0F, Timing(10, ClipEnd::Repeat, false), 0.0, true},
    };
    for (const AdvanceCase& row : rows) {
        CheckAdvance(row);
    }
}

TEST_CASE("a clip that stops at the end stays as far before N as the rules say, or just below N") {
    SUBCASE("with the rules of the game, at N − 0.25, finishing again at each tick that would pass N") {
        CheckAdvance({9.75F, 0.5F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), 9.75, true});
        CheckAdvance({9.75F, 0.0F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), 9.75, false});
        CheckAdvance({9.75F, 1.5F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), 9.75, true});
        CheckAdvance({9.5F, 0.25F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), 9.75, false});
    }
    SUBCASE("with the neutral rules, at the float just below N") {
        const FrameAdvance advanced = AdvanceFrame(9.75F, 0.5F, Timing(10, ClipEnd::StopAtEnd, false));
        CHECK(advanced.frame == std::nextafter(10.0F, 0.0F));
        CHECK(advanced.finished);
    }
}

TEST_CASE("a frame that ends the tick at 0 gets N − 1 more only when the rules ask for it") {
    SUBCASE("with the neutral rules, it stays at 0") {
        CheckAdvance({0.0F, 0.0F, Timing(10, ClipEnd::Repeat, false), 0.0, false});
        CheckAdvance({0.0F, 0.0F, Timing(10, ClipEnd::StopAtEnd, false), 0.0, false});
    }
    SUBCASE("with the rule, it jumps to N − 1, in both ends") {
        CheckAdvance({0.0F, 0.0F, Timing(10, ClipEnd::Repeat, false, kTestRules), 9.0, false});
        CheckAdvance({0.0F, 0.0F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), 9.0, false});
    }
    SUBCASE("with the rule and the lock, N − 1 is the period, and the clip goes back") {
        CheckAdvance({0.0F, 0.0F, Timing(10, ClipEnd::Repeat, true, kTestRules), 0.0, true});
        CheckAdvance({0.0F, 0.0F, Timing(2, ClipEnd::Repeat, true, kTestRules), 0.0, true});
    }
}

TEST_CASE("[0004-CA-10] the lock of the root shortens the period of a clip that repeats, and only of it") {
    SUBCASE("a clip that repeats goes back at N − 1") {
        CheckAdvance({8.75F, 0.25F, Timing(10, ClipEnd::Repeat, true), 0.0, true});
        CheckAdvance({8.5F, 0.25F, Timing(10, ClipEnd::Repeat, true), 8.75, false});
        CheckAdvance({8.75F, 0.5F, Timing(10, ClipEnd::Repeat, false), 9.25, false});
    }
    SUBCASE("a clip that stops at the end passes N − 1 and stops at N") {
        CheckAdvance({8.75F, 0.5F, Timing(10, ClipEnd::StopAtEnd, true, kTestRules), 9.25, false});
        CheckAdvance({9.75F, 0.5F, Timing(10, ClipEnd::StopAtEnd, true, kTestRules), 9.75, true});
    }
    SUBCASE("with N = 2 and the lock, the period is 1") {
        CheckAdvance({0.5F, 0.75F, Timing(2, ClipEnd::Repeat, true), 0.25, true});
    }
}

TEST_CASE("[0004-CA-10] a clip of one key or none does not move") {
    for (const std::uint16_t keyCount : {std::uint16_t{0}, std::uint16_t{1}}) {
        for (const ClipEnd end : {ClipEnd::Repeat, ClipEnd::StopAtEnd}) {
            for (const bool lockRootXY : {false, true}) {
                for (const ClipRules& rules : {ClipRules{}, kTestRules}) {
                    for (const float speed : {0.0F, 0.5F}) {
                        const FrameAdvance advanced =
                            AdvanceFrame(0.0F, speed, Timing(keyCount, end, lockRootXY, rules));
                        CAPTURE(keyCount);
                        CAPTURE(lockRootXY);
                        CAPTURE(speed);
                        CHECK(advanced.frame == 0.0F);
                        CHECK_FALSE(advanced.finished);
                        CHECK_FALSE(advanced.keyChanged);
                    }
                }
            }
        }
    }
}

TEST_CASE("[0004-CA-10] the period of a clip that repeats is N, or N − 1 with the lock, and at least 1") {
    CHECK(RepeatPeriod(10, false) == 10);
    CHECK(RepeatPeriod(10, true) == 9);
    CHECK(RepeatPeriod(2, true) == 1);
    CHECK(RepeatPeriod(2, false) == 2);
    CHECK(RepeatPeriod(1, true) == 1);
    CHECK(RepeatPeriod(1, false) == 1);
    CHECK(RepeatPeriod(0, false) == 1);
}

TEST_CASE("the advance says when the frame left its key, before it goes back") {
    // The whole part is compared before the period and the N − 1 more.
    struct KeyCase {
        float frame;
        float speed;
        ClipTiming timing;
        bool expectedKeyChanged;
    };
    const KeyCase rows[] = {
        {1.5F, 0.5F, Timing(10, ClipEnd::Repeat, false), true},
        {1.25F, 0.5F, Timing(10, ClipEnd::Repeat, false), false},
        {9.75F, 0.5F, Timing(10, ClipEnd::Repeat, false), true},
        // The period is 1: the frame goes back to the same whole part, but it left key 0 for key 1 first.
        {0.25F, 1.0F, Timing(2, ClipEnd::Repeat, true), true},
        // At 0 with a speed of 0, the frame jumps to N − 1 without leaving key 0 by the speed.
        {0.0F, 0.0F, Timing(10, ClipEnd::Repeat, false, kTestRules), false},
        {9.75F, 0.5F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), true},
        {9.75F, 0.0F, Timing(10, ClipEnd::StopAtEnd, false, kTestRules), false},
    };
    for (std::size_t row = 0; row < std::size(rows); ++row) {
        CAPTURE(row);
        CHECK(AdvanceFrame(rows[row].frame, rows[row].speed, rows[row].timing).keyChanged ==
              rows[row].expectedKeyChanged);
    }
}

TEST_CASE("a clip that repeats says that it finished when it comes within the notice of the end") {
    // The notice says it early, without going back earlier.
    ClipTiming timing = Timing(10, ClipEnd::Repeat, false);
    timing.endNotice = 2.0F;
    CheckAdvance({7.5F, 0.25F, timing, 7.75, false});
    CheckAdvance({7.75F, 0.25F, timing, 8.0, true});
    CheckAdvance({9.75F, 0.5F, timing, 0.25, true});
    SUBCASE("the notice does not change a clip that stops at the end") {
        timing.end = ClipEnd::StopAtEnd;
        CheckAdvance({7.75F, 0.25F, timing, 8.0, false});
    }
}
