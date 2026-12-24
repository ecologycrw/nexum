// The table of the directions of the MU (Mu/World/Directions.hpp; CA-14 of slice 8), against the table of the
// knowledge center (docs/specs/protocolo/protocolo-106-3-m2.md, section 8.1), written here apart, and against
// the walks of the same section, whose cells came from a test of OpenMU and from real captures.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "Mu/World/Directions.hpp"

namespace {

using mu::world::CellStep;
using mu::world::StepOf;

struct Place {
    int x;
    int y;

    friend bool operator==(const Place&, const Place&) = default;
};

// A walk of section 8.1: the values of its steps and its cells, the first one where it starts.
struct Walk {
    std::vector<std::uint8_t> steps;
    std::vector<Place> cells;
};

} // namespace

TEST_CASE("[0008-CA-14] each of the 8 directions goes to the cell of the table of the knowledge center, and "
          "another number is no direction") {
    CHECK(StepOf(0) == CellStep{.x = -1, .y = -1});
    CHECK(StepOf(1) == CellStep{.x = 0, .y = -1});
    CHECK(StepOf(2) == CellStep{.x = 1, .y = -1});
    CHECK(StepOf(3) == CellStep{.x = 1, .y = 0});
    CHECK(StepOf(4) == CellStep{.x = 1, .y = 1});
    CHECK(StepOf(5) == CellStep{.x = 0, .y = 1});
    CHECK(StepOf(6) == CellStep{.x = -1, .y = 1});
    CHECK(StepOf(7) == CellStep{.x = -1, .y = 0});
    for (int number = 8; number < 256; ++number) {
        CAPTURE(number);
        CHECK_FALSE(StepOf(static_cast<std::uint8_t>(number)).has_value());
    }
}

TEST_CASE("[0008-CA-14] the directions lead the walks V1 to V4 of the knowledge center from cell to cell") {
    const std::vector<Walk> walks{
        {.steps = {3, 3, 4, 4}, .cells = {{147, 120}, {148, 120}, {149, 120}, {150, 121}, {151, 122}}},
        {.steps = {6, 5, 5}, .cells = {{145, 123}, {144, 124}, {144, 125}, {144, 126}}},
        {.steps = {7, 0, 7}, .cells = {{138, 116}, {137, 116}, {136, 115}, {135, 115}}},
        {.steps = {1, 1, 2}, .cells = {{133, 104}, {133, 103}, {133, 102}, {134, 101}}},
    };
    for (const Walk& walk : walks) {
        Place at = walk.cells.front();
        for (std::size_t step = 0; step < walk.steps.size(); ++step) {
            CAPTURE(step);
            const std::optional<CellStep> way = StepOf(walk.steps[step]);
            REQUIRE(way.has_value());
            at = Place{.x = at.x + way->x, .y = at.y + way->y};
            CHECK(at == walk.cells[step + 1]);
        }
    }
}
