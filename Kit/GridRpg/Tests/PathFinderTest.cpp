// The search for a path on the grid of a map (CA-08 of slice 9). The costs, the estimate, the order of the
// neighbors and the limits come from the test, as they come from a game: the kit has none of its own
// (INV-03).
//
// The numbers are of these tests alone (PathBoard.hpp), and the expected paths were worked out by a script
// apart from this code, written only from the description of the search in the plan of the slice. The
// examples of the plan have the numbers of a game, and are in the tests of that game. A path is written as
// the plan does, by the number of each step.
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "PathBoard.hpp"

namespace {

using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GridStep;
using nexum::gridrpg::Path;
using nexum::gridrpg::PathFinder;
using nexum::gridrpg::PathOutcome;
using nexum::gridrpg::PathQuery;
using nexum::gridrpg::PathRules;
using path_test::Board;
using path_test::kRules;
using path_test::kWalk;
using path_test::MakeBoard;

// The step of each number, from 0 to 7, as the examples of the plan write them.
constexpr std::array<GridStep, 8> kStepOfNumber{{{.x = -1, .y = -1},
                                                 {.x = 0, .y = -1},
                                                 {.x = 1, .y = -1},
                                                 {.x = 1, .y = 0},
                                                 {.x = 1, .y = 1},
                                                 {.x = 0, .y = 1},
                                                 {.x = -1, .y = 1},
                                                 {.x = -1, .y = 0}}};

// The same numbers, with paths that may start anywhere, for the small maps.
constexpr PathRules RulesFromAnywhere() {
    PathRules rules = kRules;
    rules.firstOrigin = {};
    return rules;
}

constexpr GridSize kLarge{.columns = 256, .rows = 256};

// The two kinds of search of the examples: only to the target, or to the nearest cell when it is not reached.
constexpr PathQuery ToTarget(GridCell origin, GridCell target) {
    return {.origin = origin, .target = target, .walk = kWalk, .mostExamined = 300};
}
constexpr PathQuery ToNearest(GridCell origin, GridCell target) {
    return {.origin = origin, .target = target, .walk = kWalk, .mostExamined = 40, .acceptsNearest = true};
}

// The number of each step of a path, one digit each: "655". A cell that is not a neighbor of the one before
// is a "?".
[[nodiscard]] std::string StepsOf(const Path& path) {
    std::string steps;
    for (std::size_t index = 1; index < path.cells.size(); ++index) {
        char number = '?';
        for (std::size_t step = 0; step < kStepOfNumber.size(); ++step) {
            if (path.cells[index - 1] + kStepOfNumber.at(step) == path.cells[index]) {
                number = static_cast<char>('0' + step);
            }
        }
        steps += number;
    }
    return steps;
}

// Checks the whole result of a search: how it ended, where the path starts and every step of it.
void CheckPath(const Board& board, const PathRules& rules, const PathQuery& query, PathOutcome outcome,
               std::string_view steps) {
    CAPTURE(query.origin.x);
    CAPTURE(query.origin.y);
    CAPTURE(query.target.x);
    CAPTURE(query.target.y);
    PathFinder finder(board.grid.Size(), rules);
    const Path path = finder.Find(board.grid, board.occupancy, query);
    CHECK(path.outcome == outcome);
    CHECK(StepsOf(path) == steps);
    REQUIRE(path.cells.size() == (steps.empty() ? 0 : steps.size() + 1));
    if (!steps.empty()) {
        CHECK(path.cells.front() == query.origin);
    }
    if (outcome == PathOutcome::Found) {
        CHECK(path.cells.back() == query.target);
    }
}

// Checks that a search has no path, for the reason of the outcome.
void CheckNoPath(const Board& board, const PathRules& rules, const PathQuery& query, PathOutcome outcome) {
    CheckPath(board, rules, query, outcome, "");
}

// A small map, drawn: "#" is a wall, "S" the origin, "T" the target and "X" a target inside a wall, which
// asks for the path to the nearest cell.
struct DrawnMap {
    // The rule of the search that decides the path on this map.
    std::string_view rule;
    std::array<std::string_view, 5> rows;
    std::string_view steps;
};

void CheckDrawnMap(const DrawnMap& map) {
    CAPTURE(map.rule);
    constexpr GridSize kSize{.columns = 7, .rows = 5};
    std::vector<std::uint8_t> values;
    PathQuery query{.walk = kWalk, .mostExamined = 40};
    for (std::size_t y = 0; y < map.rows.size(); ++y) {
        const std::string_view row = map.rows.at(y);
        REQUIRE(row.size() == kSize.columns);
        for (std::size_t x = 0; x < row.size(); ++x) {
            const GridCell cell{.x = static_cast<std::int32_t>(x), .y = static_cast<std::int32_t>(y)};
            const char drawn = row[x];
            values.push_back(drawn == '#' || drawn == 'X' ? path_test::kWall : std::uint8_t{0});
            if (drawn == 'S') {
                query.origin = cell;
            }
            if (drawn == 'T' || drawn == 'X') {
                query.target = cell;
                query.acceptsNearest = drawn == 'X';
            }
        }
    }
    CheckPath(path_test::BoardOf(kSize, std::move(values)), RulesFromAnywhere(), query,
              query.acceptsNearest ? PathOutcome::Nearest : PathOutcome::Found, map.steps);
}

} // namespace

TEST_CASE("[0009-CA-08] the search gives the paths of its rules on an open field") {
    const Board field = MakeBoard(kLarge);
    const GridCell origin{.x = 60, .y = 40};
    CheckPath(field, kRules, ToTarget(origin, {.x = 63, .y = 41}), PathOutcome::Found, "433");
    CheckPath(field, kRules, ToTarget(origin, {.x = 59, .y = 36}), PathOutcome::Found, "1110");
    CheckPath(field, kRules, ToTarget(origin, {.x = 55, .y = 38}), PathOutcome::Found, "00777");
}

TEST_CASE("[0009-CA-08] the search goes around a wall") {
    const Board field = MakeBoard(kLarge);
    const GridCell origin{.x = 60, .y = 40};
    const PathQuery across = ToTarget(origin, {.x = 64, .y = 40});
    CheckPath(MakeBoard(kLarge, {{.left = 62, .right = 62, .top = 38, .bottom = 42}}), kRules, across,
              PathOutcome::Found, "544221");
    CheckPath(field, kRules, across, PathOutcome::Found, "3333");
    // Along the side of a wall, and around its corner.
    const PathQuery along = ToTarget(origin, {.x = 64, .y = 42});
    CheckPath(MakeBoard(kLarge, {{.left = 59, .right = 63, .top = 41, .bottom = 43}}), kRules, along,
              PathOutcome::Found, "33345");
    CheckPath(field, kRules, along, PathOutcome::Found, "4433");
}

TEST_CASE("[0009-CA-08] a path passes between two blocked cells that touch by a corner") {
    const Board corner = MakeBoard(kLarge, {{.left = 61, .right = 61, .top = 40, .bottom = 40},
                                            {.left = 60, .right = 60, .top = 41, .bottom = 41}});
    CheckPath(corner, kRules, ToTarget({.x = 60, .y = 40}, {.x = 61, .y = 41}), PathOutcome::Found, "4");
}

TEST_CASE("[0009-CA-08] a target with someone on it is refused, or reached as near as possible") {
    Board board = MakeBoard(kLarge);
    const GridCell origin{.x = 60, .y = 40};
    const GridCell target{.x = 65, .y = 40};
    board.occupancy.Mark(target);
    CheckNoPath(board, kRules, ToTarget(origin, target), PathOutcome::TargetBlocked);
    // Up to (64, 40).
    CheckPath(board, kRules, ToNearest(origin, target), PathOutcome::Nearest, "3333");
}

TEST_CASE("[0009-CA-08] a target inside a wall is refused, or reached as near as possible") {
    const Board board = MakeBoard(kLarge, {{.left = 64, .right = 66, .top = 39, .bottom = 41}});
    const GridCell target{.x = 65, .y = 40};
    CheckNoPath(board, kRules, ToTarget({.x = 60, .y = 40}, target), PathOutcome::TargetBlocked);
    CheckPath(board, kRules, ToNearest({.x = 60, .y = 40}, target), PathOutcome::Nearest, "333");
    // From where that path ends, no other cell is nearer.
    CheckNoPath(board, kRules, ToNearest({.x = 63, .y = 40}, target), PathOutcome::NothingNearer);
}

TEST_CASE("[0009-CA-08] a target beyond the limit is not reached, and the nearest cell is on the way") {
    const Board field = MakeBoard(kLarge);
    const GridCell target{.x = 88, .y = 54};
    CheckNoPath(field, kRules, ToTarget({.x = 60, .y = 40}, target), PathOutcome::LimitReached);
    // Up to (66, 43), and from there up to (72, 46).
    CheckPath(field, kRules, ToNearest({.x = 60, .y = 40}, target), PathOutcome::Nearest, "444333");
    CheckNoPath(field, kRules, ToTarget({.x = 66, .y = 43}, target), PathOutcome::LimitReached);
    CheckPath(field, kRules, ToNearest({.x = 66, .y = 43}, target), PathOutcome::Nearest, "444333");
    CheckPath(field, kRules, ToTarget({.x = 72, .y = 46}, target), PathOutcome::Found, "4444444433333333");
}

TEST_CASE("[0009-CA-08] the search examines as many cells as the query lets it, and no more") {
    const Board field = MakeBoard(kLarge);
    // This path needs 10 cells examined, counting the origin and the target.
    PathQuery query = ToTarget({.x = 60, .y = 40}, {.x = 63, .y = 41});
    query.mostExamined = 10;
    CheckPath(field, kRules, query, PathOutcome::Found, "433");
    query.mostExamined = 9;
    CheckNoPath(field, kRules, query, PathOutcome::LimitReached);
    query.mostExamined = 0;
    CheckNoPath(field, kRules, query, PathOutcome::LimitReached);
    query.acceptsNearest = true;
    CheckNoPath(field, kRules, query, PathOutcome::NothingNearer);
}

TEST_CASE("[0009-CA-08] there is no path to the cell of the origin") {
    const Board field = MakeBoard(kLarge);
    const GridCell cell{.x = 60, .y = 40};
    CheckNoPath(field, kRules, ToTarget(cell, cell), PathOutcome::AlreadyThere);
    CheckNoPath(field, kRules, ToNearest(cell, cell), PathOutcome::AlreadyThere);
}

TEST_CASE("[0009-CA-08] there is no path out of a cell whose neighbors are all blocked") {
    const GridCell origin{.x = 60, .y = 40};
    const GridCell target{.x = 70, .y = 40};
    // Four walls around the origin, which is not blocked itself.
    const Board closed = MakeBoard(kLarge, {{.left = 59, .right = 61, .top = 39, .bottom = 39},
                                            {.left = 59, .right = 61, .top = 41, .bottom = 41},
                                            {.left = 59, .right = 59, .top = 40, .bottom = 40},
                                            {.left = 61, .right = 61, .top = 40, .bottom = 40}});
    CheckNoPath(closed, kRules, ToTarget(origin, target), PathOutcome::Unreachable);
    CheckNoPath(closed, kRules, ToNearest(origin, target), PathOutcome::NothingNearer);
}

TEST_CASE("[0009-CA-08] a path starts only from the columns and the rows that the rules let it") {
    const Board field = MakeBoard(kLarge);
    // By the column, by the row and by both: the first ones are the column 2 and the row 3.
    for (const GridCell origin :
         {GridCell{.x = 1, .y = 60}, GridCell{.x = 60, .y = 2}, GridCell{.x = 1, .y = 2}}) {
        const GridCell target{.x = origin.x + 2, .y = origin.y + 2};
        CheckNoPath(field, kRules, ToTarget(origin, target), PathOutcome::OriginRefused);
        CheckNoPath(field, kRules, ToNearest(origin, target), PathOutcome::OriginRefused);
        CheckPath(field, RulesFromAnywhere(), ToTarget(origin, target), PathOutcome::Found, "44");
    }
    // The first cell that these rules let, with a target that they would refuse as an origin.
    CheckPath(field, kRules, ToTarget({.x = 2, .y = 3}, {.x = 1, .y = 2}), PathOutcome::Found, "0");
}

// With the rule of the map wrong, the search gives another path on it. The ones of the numbers are wrong with
// the numbers of a game in their place: 5 and 7 for the costs, 1 for what is added, 3/4 for the fraction, and
// the neighbors row by row.
TEST_CASE("[0009-CA-08] every rule and every number of the search shows in the path") {
    CheckDrawnMap({.rule = "a step costs what the rules say, by a side and by a corner",
                   .rows = {".......", "S......", "...#...", "#..#T..", "......."},
                   .steps = "4442"});
    CheckDrawnMap({.rule = "the estimate has the number that is added to it",
                   .rows = {".......", "....#.T", ".......", "S.....#", "......."},
                   .steps = "333322"});
    CheckDrawnMap({.rule = "the estimate is the fraction of the cost that the rules say",
                   .rows = {".......", ".......", ".......", "T......", ".#...S."},
                   .steps = "07777"});
    CheckDrawnMap({.rule = "the neighbors are looked at in the order of the rules",
                   .rows = {"....T..", "..S....", ".......", ".......", "......."},
                   .steps = "32"});
    CheckDrawnMap({.rule = "a cell that touches the target by a corner is guessed as one by a side",
                   .rows = {"..S....", ".......", "....X..", ".......", "......."},
                   .steps = "4"});
    CheckDrawnMap({.rule = "between equal sums, the cell that was opened first goes first",
                   .rows = {".......", "....#..", "....#T#", "..#....", "S..#..#"},
                   .steps = "33232"});
    CheckDrawnMap({.rule = "between equal costs, the first neighbor in the order is the one before",
                   .rows = {".......", ".......", "......T", ".......", "S......"},
                   .steps = "333322"});
    CheckDrawnMap({.rule = "the cell before is decided when the cell is examined, not when it is opened",
                   .rows = {".......", ".......", "...T...", ".......", "...S..."},
                   .steps = "11"});
    CheckDrawnMap({.rule = "a diagonal step passes between two blocked cells",
                   .rows = {"S#.....", "#......", "T......", ".......", "......."},
                   .steps = "46"});
    CheckDrawnMap({.rule = "the sum does not have the step between the two cells",
                   .rows = {".......", ".......", "...X...", ".......", "....S.."},
                   .steps = "0"});
    CheckDrawnMap({.rule = "a cell is opened only once",
                   .rows = {".......", "......S", "#...#..", ".......", "T#...#."},
                   .steps = "777666"});
    CheckDrawnMap({.rule = "between two cells as near, the first one examined is the nearest",
                   .rows = {".......", ".......", "......X", ".....#.", ".....S."},
                   .steps = "2"});
}

TEST_CASE("[0009-CA-08] the order of the neighbors decides between equal paths") {
    PathRules reversed = kRules;
    std::ranges::reverse(reversed.neighbors);
    const Board field = MakeBoard(kLarge);
    const PathQuery query = ToTarget({.x = 60, .y = 40}, {.x = 64, .y = 41});
    CheckPath(field, kRules, query, PathOutcome::Found, "4333");
    CheckPath(field, reversed, query, PathOutcome::Found, "3334");
}

TEST_CASE("[0009-CA-08] someone on the way blocks only when the query says so") {
    // The only way through the wall is the cell (3, 1), and there is someone there.
    Board board = MakeBoard({.columns = 7, .rows = 3}, {{.left = 3, .right = 3, .top = 0, .bottom = 0},
                                                        {.left = 3, .right = 3, .top = 2, .bottom = 2}});
    board.occupancy.Mark({.x = 3, .y = 1});
    constexpr PathRules kAnywhere = RulesFromAnywhere();
    PathQuery query = ToTarget({.x = 1, .y = 1}, {.x = 5, .y = 1});
    CheckNoPath(board, kAnywhere, query, PathOutcome::Unreachable);
    query.occupiedBlocks = false;
    CheckPath(board, kAnywhere, query, PathOutcome::Found, "3333");
    // It goes for a target with someone on it too.
    query.target = {.x = 3, .y = 1};
    CheckPath(board, kAnywhere, query, PathOutcome::Found, "33");
}

TEST_CASE("[0009-CA-08] whoever walks may leave a blocked cell") {
    Board board = MakeBoard(kLarge, {{.left = 60, .right = 60, .top = 40, .bottom = 40}});
    board.occupancy.Mark({.x = 60, .y = 40});
    CheckPath(board, kRules, ToTarget({.x = 60, .y = 40}, {.x = 62, .y = 40}), PathOutcome::Found, "33");
}

TEST_CASE("[0009-CA-08] an origin or a target outside the grid has no path") {
    const Board field = MakeBoard({.columns = 7, .rows = 5});
    constexpr PathRules kAnywhere = RulesFromAnywhere();
    constexpr std::int32_t kLeast = std::numeric_limits<std::int32_t>::min();
    constexpr std::int32_t kGreatest = std::numeric_limits<std::int32_t>::max();
    const GridCell inside{.x = 3, .y = 2};
    // The first two would be a cell of another row, if nobody looked at the columns.
    for (const GridCell outside :
         {GridCell{.x = 7, .y = 1}, GridCell{.x = -1, .y = 1}, GridCell{.x = 3, .y = 5},
          GridCell{.x = 3, .y = -1}, GridCell{.x = kLeast, .y = kLeast},
          GridCell{.x = kGreatest, .y = kGreatest}}) {
        CheckNoPath(field, kAnywhere, ToTarget(inside, outside), PathOutcome::OutsideGrid);
        CheckNoPath(field, kAnywhere, ToNearest(inside, outside), PathOutcome::OutsideGrid);
        CheckNoPath(field, kAnywhere, ToTarget(outside, inside), PathOutcome::OutsideGrid);
        CheckNoPath(field, kAnywhere, ToNearest(outside, inside), PathOutcome::OutsideGrid);
    }
}

TEST_CASE("[0009-CA-08] a grid or an occupancy of another size has no path") {
    constexpr GridSize kSize{.columns = 7, .rows = 5};
    const Board field = MakeBoard(kSize);
    PathFinder finder(kSize, RulesFromAnywhere());
    CHECK(finder.Size() == kSize);
    const PathQuery query = ToTarget({.x = 0, .y = 0}, {.x = 2, .y = 0});
    // The first one has as many cells as the finder, with the sides swapped.
    for (const GridSize other : {GridSize{.columns = 5, .rows = 7}, GridSize{.columns = 8, .rows = 5}}) {
        const Board otherBoard = MakeBoard(other);
        const Path onOtherGrid = finder.Find(otherBoard.grid, field.occupancy, query);
        CHECK(onOtherGrid.outcome == PathOutcome::OtherSize);
        CHECK(onOtherGrid.cells.empty());
        const Path withOtherOccupancy = finder.Find(field.grid, otherBoard.occupancy, query);
        CHECK(withOtherOccupancy.outcome == PathOutcome::OtherSize);
        CHECK(withOtherOccupancy.cells.empty());
    }
    CHECK(StepsOf(finder.Find(field.grid, field.occupancy, query)) == "33");
}

TEST_CASE("[0009-CA-08] a path never passes from the end of a row to the start of the next one") {
    // Only the last cell of the first row and the first cells of the other two are free.
    const Board board =
        MakeBoard({.columns = 4, .rows = 3}, {{.left = 0, .right = 2, .top = 0, .bottom = 0},
                                              {.left = 1, .right = 3, .top = 1, .bottom = 2}});
    CheckNoPath(board, RulesFromAnywhere(), ToTarget({.x = 3, .y = 0}, {.x = 0, .y = 1}),
                PathOutcome::Unreachable);
    CheckPath(board, RulesFromAnywhere(), ToTarget({.x = 0, .y = 1}, {.x = 0, .y = 2}), PathOutcome::Found,
              "5");
}

TEST_CASE("[0009-CA-08] a finder forgets its last search") {
    const Board field = MakeBoard(kLarge);
    const Board walled = MakeBoard(kLarge, {{.left = 62, .right = 62, .top = 38, .bottom = 42}});
    PathFinder finder(kLarge, kRules);
    const auto steps = [&finder](const Board& board, const PathQuery& query) {
        return StepsOf(finder.Find(board.grid, board.occupancy, query));
    };
    const PathQuery across = ToTarget({.x = 60, .y = 40}, {.x = 64, .y = 40});
    // The first search opens the cells that the others need.
    CHECK(steps(field, ToTarget({.x = 60, .y = 40}, {.x = 100, .y = 60})).empty());
    CHECK(steps(walled, across) == "544221");
    CHECK(steps(field, across) == "3333");
    CHECK(steps(walled, across) == "544221");
    // A refused query leaves nothing behind either.
    CHECK(steps(field, ToTarget({.x = 0, .y = 60}, {.x = 5, .y = 60})).empty());
    CHECK(steps(field, across) == "3333");
}

TEST_CASE("[0009-CA-08] rules are complete with every neighbor once and no cost or denominator of zero") {
    CHECK(kRules.AreComplete());
    CHECK_FALSE(PathRules{}.AreComplete());

    PathRules rules = kRules;
    rules.straightCost = 0;
    CHECK_FALSE(rules.AreComplete());
    rules = kRules;
    rules.diagonalCost = 0;
    CHECK_FALSE(rules.AreComplete());
    rules = kRules;
    rules.estimate.denominator = 0;
    CHECK_FALSE(rules.AreComplete());
    // A neighbor that is there twice, the cell itself, and cells that are not neighbors.
    for (const GridStep wrong :
         {GridStep{.x = 1, .y = 1}, GridStep{}, GridStep{.x = 2, .y = 0}, GridStep{.x = -2, .y = 1},
          GridStep{.x = 0, .y = -2}, GridStep{.x = 1, .y = 2}}) {
        rules = kRules;
        rules.neighbors.front() = wrong;
        CHECK_FALSE(rules.AreComplete());
    }
}
