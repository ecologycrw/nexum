// The table of the directions of the MU (Mu/World/Directions.hpp; CA-14 of slice 8), against the table of the
// knowledge center (docs/specs/protocolo/protocolo-106-3-m2.md, section 8.1), written here apart, and against
// the walks of the same section, whose cells came from a test of OpenMU and from real captures. Then the way
// back, the number of the direction of a step (CA-11 of slice 9).
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <vector>

#include "Mu/World/Directions.hpp"

namespace {

using mu::world::CellStep;
using mu::world::DirectionOf;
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

TEST_CASE("[0009-CA-11] each step to a neighbor has the number of the table of the knowledge center, and any "
          "other step has none") {
    CHECK(DirectionOf({.x = -1, .y = -1}) == 0);
    CHECK(DirectionOf({.x = 0, .y = -1}) == 1);
    CHECK(DirectionOf({.x = 1, .y = -1}) == 2);
    CHECK(DirectionOf({.x = 1, .y = 0}) == 3);
    CHECK(DirectionOf({.x = 1, .y = 1}) == 4);
    CHECK(DirectionOf({.x = 0, .y = 1}) == 5);
    CHECK(DirectionOf({.x = -1, .y = 1}) == 6);
    CHECK(DirectionOf({.x = -1, .y = 0}) == 7);
    int numbered = 0;
    for (std::int32_t y = -300; y <= 300; ++y) {
        for (std::int32_t x = -300; x <= 300; ++x) {
            numbered += DirectionOf({.x = x, .y = y}).has_value() ? 1 : 0;
        }
    }
    // The 8 above, so neither the step that goes nowhere nor a longer one, whose lowest byte is a small
    // number.
    CHECK(numbered == 8);
    constexpr std::int32_t kFar = std::numeric_limits<std::int32_t>::max();
    CHECK_FALSE(DirectionOf({.x = kFar, .y = 0}).has_value());
    CHECK_FALSE(DirectionOf({.x = 0, .y = -kFar}).has_value());
}
