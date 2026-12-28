// The texts of a count with its name, one or many, which the log, the reasons and the panels of the authoring
// tools share (Mu/CountText.hpp, a part of the P-0053).
#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <string>
#include <string_view>

#include "Mu/CountText.hpp"
#include "Nexum/Debug/LogLine.hpp"

TEST_CASE("a count comes with the name of one for 1, and with that of many for any other, 0 included") {
    CHECK(mu::Counted(0, "class", "classes") == "0 classes");
    CHECK(mu::Counted(1, "class", "classes") == "1 class");
    CHECK(mu::Counted(2, "class", "classes") == "2 classes");
    CHECK(mu::Counted(21, "class", "classes") == "21 classes");

    CHECK(std::string_view(mu::NameOfCount(0, "animação", "animações")) == "animações");
    CHECK(std::string_view(mu::NameOfCount(1, "animação", "animações")) == "animação");
    CHECK(std::string_view(mu::NameOfCount(2, "animação", "animações")) == "animações");
}

TEST_CASE("[0010-CA-06] a count in the middle of a line is the same text as the one by itself") {
    for (const std::uint64_t count :
         {std::uint64_t{0}, std::uint64_t{1}, std::uint64_t{2}, std::numeric_limits<std::uint64_t>::max()}) {
        nexum::debug::LogLine line;
        mu::AppendCounted(line.Append("took "), count, "event", "events").Append(" in the tick");
        CHECK(line.View() == "took " + mu::Counted(count, "event", "events") + " in the tick");
    }
    nexum::debug::LogLine one;
    CHECK(mu::AppendCounted(one, 1, "event", "events").View() == "1 event");
    nexum::debug::LogLine many;
    CHECK(mu::AppendCounted(many, 21, "event", "events").View() == "21 events");
}
