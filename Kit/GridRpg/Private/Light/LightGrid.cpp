#include "Nexum/GridRpg/Light/LightGrid.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <utility>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

// One color of the light as a screen shows it.
[[nodiscard]] std::uint8_t LevelOf(float light) noexcept {
    // Written so that a light that is not a number counts as 0.
    const float cut = light > 0.0F ? std::min(light, kWholeLight) : 0.0F;
    return static_cast<std::uint8_t>(cut);
}

// What the slope keeps of one color of the light, rounded once.
[[nodiscard]] float KeptOf(std::uint8_t level, double factor) noexcept {
    return static_cast<float>(level * factor);
}

} // namespace

double SlopeFactorAt(const HeightGrid& heights, const SlopeRule& rule, GridCell corner) noexcept {
    // The corner first: the ones beside it have a name only when it is one of the grid.
    if (!heights.Size().Contains(corner)) {
        return 1.0;
    }
    const auto alongX = heights.OwnCornerHeight({.x = corner.x + 1, .y = corner.y});
    const auto across = heights.OwnCornerHeight({.x = corner.x + 1, .y = corner.y + 1});
    const auto alongY = heights.OwnCornerHeight({.x = corner.x, .y = corner.y + 1});
    if (!alongX || !across || !alongY) {
        return 1.0;
    }
    // Straight up from the triangle, not yet of length 1. On level ground, it is exactly the side of a cell
    // along z, and the division by its length is exact.
    const core::DVec3 up{double{*alongY} - *across, double{*alongX} - *across, double{heights.CellSide()}};
    const double facing = core::Dot(up, rule.toSun) / core::Length(up);
    return std::clamp(facing + rule.added, 0.0, 1.0);
}

core::Rgba8 CornerColor(const core::Vec3& light) noexcept {
    return {.r = LevelOf(light.x), .g = LevelOf(light.y), .b = LevelOf(light.z), .a = 255};
}

LightGrid::LightGrid(GridSize size, std::vector<core::Rgba8> colors)
    : m_size(size), m_colors(std::move(colors)), m_base(m_colors.size()) {}

core::Result<LightGrid> LightGrid::FromColors(const HeightGrid& heights, std::vector<core::Rgba8> colors,
                                              const std::optional<SlopeRule>& slopes) {
    const GridSize size = heights.Size();
    if (colors.size() != size.CellCount()) {
        return core::MakeError("a grid of " + std::to_string(size.columns) + " x " +
                               std::to_string(size.rows) + " needs " + std::to_string(size.CellCount()) +
                               " lights, one for each corner, not " + std::to_string(colors.size()));
    }
    LightGrid grid(size, std::move(colors));
    grid.UseSlopes(heights, slopes);
    return grid;
}

void LightGrid::UseSlopes(const HeightGrid& heights, const std::optional<SlopeRule>& slopes) noexcept {
    NEXUM_ASSERT(heights.Size() == m_size);
    NEXUM_ASSERT(!slopes || slopes->IsComplete());
    for (std::int32_t y = 0; y < m_size.rows; ++y) {
        for (std::int32_t x = 0; x < m_size.columns; ++x) {
            const GridCell corner{.x = x, .y = y};
            const std::size_t place = m_size.PlaceOf(corner);
            const double factor = slopes ? SlopeFactorAt(heights, *slopes, corner) : 1.0;
            const core::Rgba8 given = m_colors[place];
            m_base[place] = {KeptOf(given.r, factor), KeptOf(given.g, factor), KeptOf(given.b, factor)};
        }
    }
}

std::optional<core::Vec3> LightGrid::BaseAt(GridCell corner) const noexcept {
    if (!m_size.Contains(corner)) {
        return std::nullopt;
    }
    return m_base[m_size.PlaceOf(corner)];
}

} // namespace nexum::gridrpg
