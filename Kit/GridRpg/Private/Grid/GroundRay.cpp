#include "Nexum/GridRpg/Grid/GroundRay.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <utility>

namespace nexum::gridrpg {

namespace {

// How the search works. A place on the ray is a part of it, from 0 at the start to 1 at the end. The ground
// under the ray is a line with a bend only where the ray passes to another triangle, so it is enough to know
// how high the ray is above the ground at each bend: between two of them, the height changes evenly. The ray
// goes into the ground where that height goes from above to below. The end of a stretch is the start of the
// next one, with the same height, so nothing is lost between two triangles, whatever the rounding.

// A part that the ray never gets to.
constexpr double kNever = std::numeric_limits<double>::infinity();

// How high the ray is above the ground at one part of it.
struct Clearance {
    double part = 0.0;
    double height = 0.0;
};

// The stretch of the ray that is over the ground.
struct Stretch {
    double from = 0.0;
    double to = 1.0;
};

// The ray along one side of the grid, counted in cells.
struct Track {
    double start = 0.0;
    double way = 0.0;
    std::int32_t cell = 0;
    std::int32_t cells = 0;

    [[nodiscard]] double At(double part) const noexcept { return start + (way * part); }

    // How far into its cell the ray is, from 0 to 1.
    [[nodiscard]] double Along(double part) const noexcept { return At(part) - cell; }

    // The part of the ray where it passes to the next cell. In the last one, it never does.
    [[nodiscard]] double Leaves() const noexcept {
        if (way > 0.0 && cell + 1 < cells) {
            return (cell + 1 - start) / way;
        }
        if (way < 0.0 && cell > 0) {
            return (cell - start) / way;
        }
        return kNever;
    }

    void PassToNextCell() noexcept { cell += way > 0.0 ? 1 : -1; }
};

[[nodiscard]] bool IsFinite(const core::DVec3& vector) noexcept {
    return std::isfinite(vector.x) && std::isfinite(vector.y) && std::isfinite(vector.z);
}

// The cell with the whole part of a place, or the nearest one that there is.
[[nodiscard]] std::int32_t CellAt(double place, std::int32_t cells) noexcept {
    return static_cast<std::int32_t>(std::clamp(std::floor(place), 0.0, cells - 1.0));
}

// Leaves out of the stretch what is before the first cell of the side or after its last one. Returns false
// when nothing is left, and also for a ray that goes too far away to be counted in cells.
[[nodiscard]] bool KeepOverGround(Stretch& stretch, const Track& track) noexcept {
    if (!std::isfinite(track.start) || !std::isfinite(track.way)) {
        return false;
    }
    if (track.way == 0.0) {
        return track.start >= 0.0 && track.start <= track.cells;
    }
    const double atFirst = -track.start / track.way;
    const double atLast = (track.cells - track.start) / track.way;
    stretch.from = std::max(stretch.from, std::min(atFirst, atLast));
    stretch.to = std::min(stretch.to, std::max(atFirst, atLast));
    return stretch.from <= stretch.to;
}

// The part of the ray where it passes from one triangle of the cell to the other, over the diagonal.
[[nodiscard]] double CrossesDiagonal(const Track& x, const Track& y) noexcept {
    const double way = x.way - y.way;
    if (way == 0.0) {
        return kNever;
    }
    return ((x.cell - y.cell) - (x.start - y.start)) / way;
}

// Follows the ray from `before`, which becomes `now`, over one triangle. Returns the part of the ray where it
// goes down into it, if it does.
[[nodiscard]] std::optional<double> GoDown(Clearance& before, const Clearance& now) noexcept {
    const Clearance last = std::exchange(before, now);
    if (last.height < 0.0 || now.height > 0.0 || last.height <= now.height) {
        return std::nullopt;
    }
    return last.part + ((now.part - last.part) * (last.height / (last.height - now.height)));
}

// The search for the ground under one ray.
class Search {
public:
    Search(const HeightGrid& grid, const core::DVec3& start, const core::DVec3& way) noexcept
        : m_grid(grid), m_height(start.z), m_rise(way.z), m_x{.start = start.x / grid.CellSide(),
                                                              .way = way.x / grid.CellSide(),
                                                              .cells = grid.Size().columns - 1},
          m_y{.start = start.y / grid.CellSide(),
              .way = way.y / grid.CellSide(),
              .cells = grid.Size().rows - 1} {}

    // The part of the ray where it goes into the ground first.
    [[nodiscard]] std::optional<double> Find() noexcept {
        Stretch stretch;
        if (m_x.cells < 1 || m_y.cells < 1 || !KeepOverGround(stretch, m_x) ||
            !KeepOverGround(stretch, m_y)) {
            return std::nullopt;
        }
        m_x.cell = CellAt(m_x.At(stretch.from), m_x.cells);
        m_y.cell = CellAt(m_y.At(stretch.from), m_y.cells);
        Clearance before = ClearanceAt(stretch.from);
        // Each turn passes to the next column or to the next row, always to the same side, so there are never
        // more turns than this.
        for (std::int32_t left = m_x.cells + m_y.cells; left > 0; --left) {
            const double leaves = std::min({m_x.Leaves(), m_y.Leaves(), stretch.to});
            const std::optional<double> hit = FindInCell(before, std::max(leaves, before.part));
            if (hit || leaves >= stretch.to) {
                return hit;
            }
            (m_x.Leaves() <= m_y.Leaves() ? m_x : m_y).PassToNextCell();
        }
        return std::nullopt;
    }

private:
    [[nodiscard]] Clearance ClearanceAt(double part) const noexcept {
        // The cell is never one without ground: neither side goes past its last one.
        const CellGround ground = m_grid.GroundOf({.x = m_x.cell, .y = m_y.cell}).value_or(CellGround{});
        return {.part = part,
                .height = m_height + (m_rise * part) - ground.HeightAt(m_x.Along(part), m_y.Along(part))};
    }

    // Follows the ray over the two triangles of the cell where it is, up to the part where it leaves it.
    [[nodiscard]] std::optional<double> FindInCell(Clearance& before, double leaves) const noexcept {
        const double diagonal = CrossesDiagonal(m_x, m_y);
        if (diagonal > before.part && diagonal < leaves) {
            if (const std::optional<double> hit = GoDown(before, ClearanceAt(diagonal))) {
                return hit;
            }
        }
        return GoDown(before, ClearanceAt(leaves));
    }

    const HeightGrid& m_grid;
    double m_height;
    double m_rise;
    Track m_x;
    Track m_y;
};

} // namespace

std::optional<GroundHit> FindGround(const HeightGrid& grid, const GroundRay& ray) noexcept {
    const core::DVec3 way = ray.end - ray.start;
    if (!IsFinite(ray.start) || !IsFinite(way)) {
        return std::nullopt;
    }
    const std::optional<double> part = Search(grid, ray.start, way).Find();
    if (!part) {
        return std::nullopt;
    }
    const core::DVec3 point = ray.start + (way * *part);
    return GroundHit{.cell = {.x = CellAt(point.x / grid.CellSide(), grid.Size().columns - 1),
                              .y = CellAt(point.y / grid.CellSide(), grid.Size().rows - 1)},
                     .point = point};
}

} // namespace nexum::gridrpg
