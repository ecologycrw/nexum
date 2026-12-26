#pragma once

// Someone who walks from cell to cell of a grid, tick by tick. The kit does not know how long a step is nor
// how fast anyone is: the game gives the length of the steps once (StepLengths) and what each tick walks, in
// the same unit (INV-03).
//
// Everything that decides where someone is has only whole numbers, so the same path in the same ticks always
// gives the same places. The only fractions are those of PointBetweenTicks, for the drawing, and nothing here
// takes them back (INV-04, INV-05).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace nexum::gridrpg {

// How long a step is, by a side and by a corner of the cell.
struct StepLengths {
    std::uint32_t straight = 0;
    std::uint32_t diagonal = 0;

    // Whether someone can walk with the lengths: a step of length 0 would take no time.
    [[nodiscard]] constexpr bool AreComplete() const noexcept { return straight > 0 && diagonal > 0; }

    // The length of this step, between two neighbors.
    [[nodiscard]] constexpr std::uint32_t Of(GridStep step) const noexcept {
        return step.IsDiagonal() ? diagonal : straight;
    }
};

// A place on the way between two neighbors: `walked` of the `length` of the step from `from` to `to`. The
// step is never over: at its end, it is the start of the next one. Whoever stands has the same cell on both
// sides, with nothing walked.
struct WalkPosition {
    GridCell from{};
    GridCell to{};
    std::uint32_t walked = 0;
    // Never 0.
    std::uint32_t length = 1;

    friend constexpr bool operator==(const WalkPosition&, const WalkPosition&) noexcept = default;
};

// The point to draw between two ticks, counted in cells: the cell (x, y) is at the point (x, y), and halfway
// to its neighbor on the right is (x + 0.5, y). With `alpha` 0 it is the position of the tick before, and
// with 1, the one of the last tick. Along an axis on which they did not move, it is exactly the same with
// every `alpha`, so a drawing that rounds it does not shake.
[[nodiscard]] core::Vec2 PointBetweenTicks(const WalkPosition& before, const WalkPosition& now,
                                           float alpha) noexcept;

// What became of a path given to someone. Only the first one changes where they go.
enum class FollowOutcome : std::uint8_t {
    // They walk the path from the next tick on.
    Following,
    // The path has no step: it is empty or has only one cell.
    NoStep,
    // The path has more cells than the room reserved for it.
    TooLong,
    // The path does not start from the cell of whoever walks.
    OtherOrigin,
    // Two cells of the path, one after the other, are not neighbors.
    BrokenPath,
};

// The walk of one person. The cell changes at the start of a step, and the position slides to it until the
// end of the step. Only Advance, Place and SkipTo change them: a path and a stop only say what comes next.
//
// What a tick walks beyond the end of a step goes to the next one, also when the next one belongs to another
// path, as long as the path arrives before the next Advance. A whole tick standing uses it up. So a path
// given in pieces, each one when the one before ends, takes the same ticks as in one piece, and whoever stood
// always starts with nothing walked.
class GridWalk {
public:
    // Someone who stands on `cell`, with the room for a path of `mostCells` cells, counting the one it starts
    // from. The memory is asked for here, once (INV-13). The lengths have to be complete: they are constants
    // of the game.
    GridWalk(GridCell cell, const StepLengths& lengths, std::size_t mostCells);

    // Puts them on `cell` at once, standing, without their path, their direction or anything already walked.
    // The position of the tick before is there too, so the drawing does not slide.
    void Place(GridCell cell) noexcept;

    // Has them on `cell` at once, because the next path is known to start there. When the path they walk
    // passes by the cell, they are at the start of the step that goes to it, so whoever was only a little
    // late does not jump over the step. Otherwise it is Place. Whoever is already on the cell stays as they
    // are.
    void SkipTo(GridCell cell) noexcept;

    // Changes the path they walk. It starts from Cell(), each cell is a neighbor of the one before, and it is
    // copied. A step that already began goes to its end in its own time, and the new path comes after it. A
    // refused path changes nothing.
    [[nodiscard]] FollowOutcome Follow(std::span<const GridCell> cells) noexcept;

    // Takes the rest of the path away: they stand when the step that already began ends.
    void Stop() noexcept;

    // One tick, which walks `distance`. It may end more than one step. The game calls it at every tick, also
    // for whoever stands.
    void Advance(std::uint32_t distance) noexcept;

    // Where they are for the rules of the game: during a step, the cell where it ends.
    [[nodiscard]] GridCell Cell() const noexcept { return m_now.to; }

    // Whether there is something left to walk: the rest of a step or of a path.
    [[nodiscard]] bool IsWalking() const noexcept { return IsBetweenCells() || m_next < m_end; }

    // The cells of the path whose step did not begin, from the next one to the last. They belong to the walk
    // and last until it changes.
    [[nodiscard]] std::span<const GridCell> CellsAhead() const noexcept {
        return std::span(m_cells).subspan(m_next, m_end - m_next);
    }

    // The step they are on, or the last one of whoever stands. Nothing before the first step since they were
    // created or placed: the kit does not know where they look.
    [[nodiscard]] std::optional<GridStep> Direction() const noexcept { return m_direction; }

    // How many steps they began since they were created, which is how many cells they walked. Whoever is
    // placed on a cell did not walk to it.
    [[nodiscard]] std::uint64_t StepsBegun() const noexcept { return m_stepsBegun; }

    // Where they are after the last tick, and after the one before it.
    [[nodiscard]] const WalkPosition& Position() const noexcept { return m_now; }
    [[nodiscard]] const WalkPosition& PositionBefore() const noexcept { return m_before; }

private:
    [[nodiscard]] bool IsBetweenCells() const noexcept { return m_now.from != m_now.to; }
    void BeginNextStep() noexcept;

    StepLengths m_lengths;
    // The room for the path, all of it in use from the start. The path has the first m_end cells, and m_next
    // is the first one whose step did not begin.
    std::vector<GridCell> m_cells;
    std::size_t m_next = 0;
    std::size_t m_end = 0;
    WalkPosition m_now;
    WalkPosition m_before;
    // What the last tick did not use, because the path ended.
    std::uint32_t m_leftover = 0;
    std::optional<GridStep> m_direction;
    std::uint64_t m_stepsBegun = 0;
};

} // namespace nexum::gridrpg
