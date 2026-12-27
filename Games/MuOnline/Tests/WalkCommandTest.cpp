// The neutral command to walk (Mu/World/WalkCommand.hpp; CA-11 and CA-13 of slice 9): the cells of a path, or
// the start and the directions that a recording keeps, become the cell where it starts and the direction of
// each step, and what a request cannot carry is refused before it becomes bytes, each time with the reason.
// The bytes are in OnlineClientTest.cpp, as they reach the transport, and in RecordingTest.cpp, in a
// recording.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace {

using mu::world::Cell;
using mu::world::WalkCommand;
using nexum::gridrpg::GridCell;
using Cells = std::vector<GridCell>;
using Directions = std::vector<std::uint8_t>;

// Why the path is refused, or an empty text for one that is not.
[[nodiscard]] std::string RefusalOf(const Cells& cells) {
    const auto command = WalkCommand::Through(cells);
    return command ? "" : command.error().message;
}

[[nodiscard]] WalkCommand SureCommand(const Cells& cells) {
    const auto command = WalkCommand::Through(cells);
    REQUIRE_MESSAGE(command.has_value(), (command ? "" : command.error().message));
    return *command;
}

// The same for the start and the directions of a walk.
[[nodiscard]] std::string RefusalOf(Cell source, const Directions& directions) {
    const auto command = WalkCommand::Along(source, directions);
    return command ? "" : command.error().message;
}

[[nodiscard]] Directions DirectionsOf(const WalkCommand& command) {
    return {command.Directions().begin(), command.Directions().end()};
}

// The cells of a straight path of `steps` steps down the rows, from (10, 20).
[[nodiscard]] Cells Straight(std::int32_t steps) {
    Cells cells;
    for (std::int32_t step = 0; step <= steps; ++step) {
        cells.push_back({.x = 10, .y = 20 + step});
    }
    return cells;
}

} // namespace

TEST_CASE("[0009-CA-11] the command of a path has the cell where it starts and the direction of each step") {
    // The V2 of the knowledge center, a request of a real session.
    const WalkCommand real =
        SureCommand({{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}});
    CHECK(real.Source() == Cell{.x = 145, .y = 123});
    CHECK(DirectionsOf(real) == Directions{6, 5, 5});

    const WalkCommand shortest = SureCommand({{.x = 7, .y = 8}, {.x = 8, .y = 7}});
    CHECK(shortest.Source() == Cell{.x = 7, .y = 8});
    CHECK(DirectionsOf(shortest) == Directions{2});

    const WalkCommand longest = SureCommand(Straight(15));
    CHECK(longest.Source() == Cell{.x = 10, .y = 20});
    CHECK(DirectionsOf(longest) == Directions(15, 5));

    // Two commands are the same only with the same start and the same steps.
    CHECK(real ==
          SureCommand(
              {{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}}));
    CHECK_FALSE(SureCommand(Straight(3)) == SureCommand(Straight(4)));
    CHECK_FALSE(shortest == SureCommand({{.x = 8, .y = 8}, {.x = 9, .y = 7}}));
    CHECK_FALSE(shortest == SureCommand({{.x = 7, .y = 8}, {.x = 8, .y = 8}}));
}

TEST_CASE("[0009-CA-11] a path without a step or with more than 15 is no command") {
    CHECK(RefusalOf({}) == "the walk has no step");
    CHECK(RefusalOf({{.x = 10, .y = 20}}) == "the walk has no step");
    CHECK(RefusalOf(Straight(1)).empty());
    CHECK(RefusalOf(Straight(15)).empty());
    CHECK(RefusalOf(Straight(16)) == "the walk has 16 steps, and the most is 15");
    // A count that 4 bits, or a byte, would cut to a small one.
    CHECK(RefusalOf(Straight(17)) == "the walk has 17 steps, and the most is 15");
    CHECK(RefusalOf(Straight(257)) == "the walk has 257 steps, and the most is 15");
}

TEST_CASE("[0009-CA-11] a step to a cell that is not a neighbor is no command, and says which step") {
    CHECK(RefusalOf({{.x = 100, .y = 100}, {.x = 100, .y = 102}}) ==
          "the step 1 of the walk goes from (100, 100) to (100, 102), which is not a neighbor of it");
    CHECK(RefusalOf({{.x = 100, .y = 100}, {.x = 101, .y = 101}, {.x = 99, .y = 101}}) ==
          "the step 2 of the walk goes from (101, 101) to (99, 101), which is not a neighbor of it");
    // The same cell twice.
    CHECK(RefusalOf({{.x = 100, .y = 100}, {.x = 101, .y = 100}, {.x = 101, .y = 100}}) ==
          "the step 2 of the walk goes from (101, 100) to (101, 100), which is not a neighbor of it");
    // From one edge of the map to the other: the neighbor of 255 is not 0.
    CHECK(RefusalOf({{.x = 255, .y = 10}, {.x = 0, .y = 10}}) ==
          "the step 1 of the walk goes from (255, 10) to (0, 10), which is not a neighbor of it");
    // The last of the most steps.
    Cells broken = Straight(15);
    broken.back().x += 2;
    CHECK(RefusalOf(broken) ==
          "the step 15 of the walk goes from (10, 34) to (12, 35), which is not a neighbor of it");
}

TEST_CASE("[0009-CA-11] a cell outside 0 to 255 is no command, wherever it is in the path") {
    // The four edges are cells of a map, and the steps along them and to them are walks.
    CHECK(RefusalOf({{.x = 0, .y = 1}, {.x = 0, .y = 0}, {.x = 1, .y = 0}}).empty());
    const Cells corner{{.x = 254, .y = 255}, {.x = 255, .y = 255}, {.x = 255, .y = 254}};
    CHECK(SureCommand(corner).Source() == Cell{.x = 254, .y = 255});
    CHECK(DirectionsOf(SureCommand(corner)) == Directions{3, 1});

    const auto outside = [](const std::string& cell) {
        return "the walk goes through the cell " + cell + ", outside the cells from 0 to 255 of a map";
    };
    CHECK(RefusalOf({{.x = 0, .y = 10}, {.x = -1, .y = 10}}) == outside("(-1, 10)"));
    CHECK(RefusalOf({{.x = 10, .y = 0}, {.x = 10, .y = -1}}) == outside("(10, -1)"));
    CHECK(RefusalOf({{.x = 255, .y = 10}, {.x = 256, .y = 10}}) == outside("(256, 10)"));
    CHECK(RefusalOf({{.x = 10, .y = 255}, {.x = 11, .y = 256}}) == outside("(11, 256)"));
    // Where it starts, too: a byte would take 256 as 0, and 356 as 100.
    CHECK(RefusalOf({{.x = 256, .y = 10}, {.x = 255, .y = 10}}) == outside("(256, 10)"));
    CHECK(RefusalOf({{.x = 10, .y = -1}, {.x = 10, .y = 0}}) == outside("(10, -1)"));
    CHECK(RefusalOf({{.x = 356, .y = 100}, {.x = 357, .y = 100}}) == outside("(356, 100)"));
    // In the middle of a path that comes back.
    CHECK(RefusalOf({{.x = 255, .y = 10}, {.x = 256, .y = 10}, {.x = 255, .y = 10}}) == outside("(256, 10)"));
}

TEST_CASE("[0009-CA-13] a command made of its start and its directions is the one of the same cells") {
    const Cells real{{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}};
    const auto along = WalkCommand::Along({.x = 145, .y = 123}, Directions{6, 5, 5});
    REQUIRE_MESSAGE(along.has_value(), (along ? "" : along.error().message));
    CHECK(*along == SureCommand(real));
    CHECK(along->Source() == Cell{.x = 145, .y = 123});
    CHECK(DirectionsOf(*along) == Directions{6, 5, 5});

    // The longest, and each direction, there and back to the start.
    const auto longest = WalkCommand::Along({.x = 10, .y = 20}, Directions(15, 5));
    REQUIRE(longest.has_value());
    CHECK(*longest == SureCommand(Straight(15)));
    for (std::uint8_t direction = 0; direction < 8; ++direction) {
        CAPTURE(direction);
        const auto opposite = static_cast<std::uint8_t>((direction + 4) % 8);
        const auto walk = WalkCommand::Along({.x = 1, .y = 254}, Directions{direction, opposite});
        REQUIRE_MESSAGE(walk.has_value(), (walk ? "" : walk.error().message));
        CHECK(DirectionsOf(*walk) == Directions{direction, opposite});
    }
}

TEST_CASE("[0009-CA-12] a command gives back the cells of its walk") {
    const std::vector<Cells> walks{
        {{.x = 145, .y = 123}, {.x = 144, .y = 124}, {.x = 144, .y = 125}, {.x = 144, .y = 126}},
        // The eight directions, and the corners of the cells.
        {{.x = 1, .y = 1},
         {.x = 0, .y = 0},
         {.x = 1, .y = 0},
         {.x = 2, .y = 1},
         {.x = 2, .y = 2},
         {.x = 1, .y = 3},
         {.x = 0, .y = 3},
         {.x = 0, .y = 2},
         {.x = 1, .y = 1}},
        {{.x = 254, .y = 254}, {.x = 255, .y = 255}},
        Straight(15),
    };
    for (const Cells& walk : walks) {
        CAPTURE(walk.size());
        // The room keeps what an earlier walk left in it.
        std::array<GridCell, WalkCommand::kMostCells> room{};
        room.fill({.x = -7, .y = -7});
        const auto cells = SureCommand(walk).CellsIn(room);
        CHECK(Cells(cells.begin(), cells.end()) == walk);
        CHECK(cells.data() == room.data());
    }
}

TEST_CASE("[0009-CA-13] a start and directions that no walk has are refused as the cells are") {
    const Cell start{.x = 100, .y = 100};
    CHECK(RefusalOf(start, {}) == "the walk has no step");
    CHECK(RefusalOf(start, Directions(15, 1)).empty());
    CHECK(RefusalOf(start, Directions(16, 1)) == "the walk has 16 steps, and the most is 15");
    CHECK(RefusalOf(start, Directions(257, 1)) == "the walk has 257 steps, and the most is 15");

    CHECK(RefusalOf(start, {7}).empty());
    CHECK(RefusalOf(start, {8}) == "the step 1 of the walk has the direction 8, and the last one is 7");
    CHECK(RefusalOf(start, {0, 7, 255}) ==
          "the step 3 of the walk has the direction 255, and the last one is 7");

    const auto outside = [](const std::string& cell) {
        return "the walk goes through the cell " + cell + ", outside the cells from 0 to 255 of a map";
    };
    CHECK(RefusalOf({.x = 0, .y = 10}, {7}) == outside("(-1, 10)"));
    CHECK(RefusalOf({.x = 10, .y = 0}, {1}) == outside("(10, -1)"));
    CHECK(RefusalOf({.x = 255, .y = 10}, {3}) == outside("(256, 10)"));
    CHECK(RefusalOf({.x = 10, .y = 255}, {5}) == outside("(10, 256)"));
    CHECK(RefusalOf({.x = 254, .y = 10}, {3, 3, 7, 7}) == outside("(256, 10)"));
}
