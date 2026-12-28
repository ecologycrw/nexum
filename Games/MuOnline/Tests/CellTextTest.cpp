// The text of a cell, which the log, the reasons and the panels of the authoring tools share
// (Mu/CellText.hpp).
#include <doctest/doctest.h>

#include <cstdint>
#include <limits>
#include <string>

#include "Mu/CellText.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

TEST_CASE("[0010-CA-06] a cell has one text, by itself and in the middle of a line") {
    struct Example {
        nexum::gridrpg::GridCell cell;
        std::string text;
    };
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    for (const Example& example :
         {Example{.cell = {.x = 100, .y = 113}, .text = "(100, 113)"},
          Example{.cell = {.x = 0, .y = 0}, .text = "(0, 0)"},
          // The neighbors of the cells on the edge, which a walk may name to say that they are outside.
          Example{.cell = {.x = -1, .y = 5}, .text = "(-1, 5)"},
          Example{.cell = {.x = 5, .y = -1}, .text = "(5, -1)"},
          Example{.cell = {.x = kLeast, .y = kGreatest}, .text = "(-2147483648, 2147483647)"}}) {
        CAPTURE(example.text);
        CHECK(mu::CellText(example.cell) == example.text);
        nexum::debug::LogLine line;
        mu::AppendCell(line.Append("from "), example.cell).Append(" on");
        CHECK(line.View() == "from " + example.text + " on");
    }
}
