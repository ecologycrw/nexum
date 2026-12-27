#pragma once

// The search for a path between two cells of a grid (A*). The kit does not know what anything costs nor what
// blocks: the game gives the numbers of the search once (PathRules), and the walk rule and the limit of each
// path (PathQuery), all as data (INV-03).

#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/OccupancyGrid.hpp"

namespace nexum::gridrpg {

// How the search guesses the cost from a cell to the target: the one of going there with nothing in the way,
// plus `added`, times `numerator` / `denominator`, rounded down.
struct PathEstimate {
    std::uint16_t added = 0;
    std::uint16_t numerator = 1;
    std::uint16_t denominator = 1;
    // Whether a cell that touches the target by a corner is guessed as if it touched it by a side.
    bool cornerCountsAsSide = false;
};

// The numbers of the search, which are the same for every path of a game.
struct PathRules {
    // What a step to a neighbor costs: by a side, and by a corner.
    std::uint16_t straightCost = 0;
    std::uint16_t diagonalCost = 0;
    PathEstimate estimate{};
    // The order in which the eight neighbors of a cell are looked at. It decides between equals, so another
    // order may give another path.
    std::array<GridStep, 8> neighbors{};
    // The least column and the least row that a path may start from. With 0 and 0, it may start anywhere.
    GridCell firstOrigin{};

    // Whether a search can use the numbers: no cost and no denominator of 0, and each neighbor exactly once.
    // Rules that nobody filled in are not complete.
    [[nodiscard]] constexpr bool AreComplete() const noexcept {
        // One bit for each cell of the 3 x 3 around a cell, row by row. The cell itself is the bit 4.
        constexpr std::uint32_t kEveryNeighbor = 0b1'1110'1111;
        std::uint32_t seen = 0;
        for (const GridStep step : neighbors) {
            if (step.x < -1 || step.x > 1 || step.y < -1 || step.y > 1) {
                return false;
            }
            seen |= std::uint32_t{1} << static_cast<std::uint32_t>(((step.y + 1) * 3) + step.x + 1);
        }
        return seen == kEveryNeighbor && straightCost > 0 && diagonalCost > 0 && estimate.denominator > 0;
    }
};

// One path to look for.
struct PathQuery {
    GridCell origin{};
    GridCell target{};
    // Which cells of the map can be walked on. The origin is not asked: whoever walks is already there.
    WalkRule walk{};
    // Whether a cell with someone on it blocks, like one that the walk rule refuses.
    bool occupiedBlocks = true;
    // How many cells the search may examine, counting the origin and the target.
    std::uint32_t mostExamined = 0;
    // What to do about a target that cannot be reached. Without it, there is no path, and a blocked target is
    // refused before the search. With it, the path goes to the examined cell that is nearest to the target,
    // by the estimate of the rules.
    bool acceptsNearest = false;
};

// How a search ended. Only the first two have a path.
enum class PathOutcome : std::uint8_t {
    // The path goes to the target.
    Found,
    // The target was not reached, and the path goes to the nearest cell.
    Nearest,
    // The target is the origin.
    AlreadyThere,
    // The target was not reached, and no examined cell is nearer to it than the origin.
    NothingNearer,
    // The target is blocked, by the walk rule or by someone.
    TargetBlocked,
    // Every cell that can be reached from the origin was examined, and the target is not one of them.
    Unreachable,
    // The search examined as many cells as it may, and the target was not one of them.
    LimitReached,
    // The rules do not let a path start from the origin.
    OriginRefused,
    // The origin or the target is outside the grid.
    OutsideGrid,
    // The grid or the occupancy has another size than the finder.
    OtherSize,
};

// The result of a search. The cells go from the origin to the end of the path, both included, each one a
// neighbor of the one before. There are at least two of them, or none when there is no path. They belong to
// the finder and last until its next search.
struct Path {
    PathOutcome outcome = PathOutcome::Unreachable;
    std::span<const GridCell> cells{};
};

// Looks for paths on the grids of one size. The memory is asked for once, when it is created, for the largest
// search that the size allows, and no search asks for more (INV-13).
//
// The path is not always the cheapest one. Two rules make it depend on the order of the search:
// - the next cell to examine is the one with the least sum of its own estimate and the cost of the cell that
//   opened it, without the step between the two. Between equal sums, the one that was opened first;
// - a cell is opened only once. Its cost and the cell before it are decided when it is examined, by the
//   cheapest of the neighbors examined until then, and never change again.
//
// A diagonal step only asks for the cell where it ends, so a path may pass between two blocked cells that
// touch by a corner.
class PathFinder {
public:
    // A finder for the grids of this size. The rules have to be complete: they are constants of the game.
    PathFinder(GridSize size, const PathRules& rules);

    // A copy would not keep the reserved memory, and its searches would ask for more.
    PathFinder(const PathFinder&) = delete;
    PathFinder& operator=(const PathFinder&) = delete;
    PathFinder(PathFinder&&) noexcept = default;
    PathFinder& operator=(PathFinder&&) noexcept = default;
    ~PathFinder() = default;

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }

    // The path of the query on the grid, around the blocked cells. A grid of another size and a cell outside
    // it are refused before anything is read (INV-12).
    [[nodiscard]] Path Find(const AttributeGrid& grid, const OccupancyGrid& occupancy,
                            const PathQuery& query) noexcept;

private:
    // The place of an opened cell in m_opened, which also says when it was opened.
    using OpenedIndex = std::uint32_t;
    // No grid has this many cells: the largest one has 65,535 x 65,535.
    static constexpr OpenedIndex kNone = std::numeric_limits<OpenedIndex>::max();

    // A cell that the search opened. The cost and the cell before it only count once it was examined.
    struct OpenedCell {
        GridCell cell{};
        std::uint64_t cost = 0;
        OpenedIndex before = kNone;
        bool examined = false;
    };

    // An opened cell that was not examined yet.
    struct WaitingCell {
        std::uint64_t priority = 0;
        OpenedIndex opened = kNone;
    };

    // Why the query has no path, when that can be told before the search.
    [[nodiscard]] std::optional<PathOutcome> Refuse(const AttributeGrid& grid, const OccupancyGrid& occupancy,
                                                    const PathQuery& query) const noexcept;

    // The opened cell that holds the cell of the grid, or kNone.
    [[nodiscard]] OpenedIndex OpenedAt(GridCell cell) const noexcept;

    // Whether `left` is examined after `right`.
    [[nodiscard]] static bool GoesAfter(const WaitingCell& left, const WaitingCell& right) noexcept;

    // Forgets the last search.
    void StartOver() noexcept;
    void Open(GridCell cell, std::uint64_t priority) noexcept;
    [[nodiscard]] OpenedIndex TakeNext() noexcept;
    // Decides the cost of the cell and the one before it.
    void Examine(OpenedIndex index) noexcept;
    void OpenNeighbors(OpenedIndex index, const AttributeGrid& grid, const OccupancyGrid& occupancy,
                       const PathQuery& query) noexcept;
    // The path from the origin to an examined cell.
    [[nodiscard]] Path PathTo(OpenedIndex last, PathOutcome outcome) noexcept;

    GridSize m_size;
    PathRules m_rules;
    // For each cell of the grid, its place in m_opened, or kNone.
    std::vector<OpenedIndex> m_openedOfCell;
    // The opened cells, in the order in which they were opened. The first one is the origin.
    std::vector<OpenedCell> m_opened;
    // A heap with the next cell to examine on top.
    std::vector<WaitingCell> m_waiting;
    std::vector<GridCell> m_path;
};

} // namespace nexum::gridrpg
