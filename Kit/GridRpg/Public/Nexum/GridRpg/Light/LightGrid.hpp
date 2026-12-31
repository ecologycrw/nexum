#pragma once

// The light of the ground of a map: one for each corner of its cells, which the ground, the characters and
// the objects share. A game gives the light of each corner, such as from an image, and may give a rule for
// the slopes too: how much of that light a corner keeps for the way its slope faces (SlopeRule). The two
// together are the base of the light, which stays the same until the game changes the rule.
//
// The way of a light to the screen, always in this order:
// 1. the base: the light of the game times the part that the slope keeps, which is never above 1;
// 2. what the lights of the frame add, such as a torch, on a copy of the base. The sum may be above the whole
//    light, and stays so: a dark light may still take a part of it away;
// 3. the cut to what a screen shows, and only then the loss of the fraction (CornerColor).
//
// The unit is a level of an image of 8 bits: 0 is dark, and kWholeLight is the whole light. A light of an
// image that no slope changes is then a whole number, and stays exactly that number. The base is worked out
// in double and kept in float: a product that is a whole number is that number once kept, however each
// system rounds the last digit of a double, so the loss of the fraction gives the same color everywhere.

#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace nexum::gridrpg {

// The whole light, in each of the three colors.
inline constexpr float kWholeLight = 255.0F;

// The numbers of a game for the light on the slopes of its maps. The kit has none of its own (INV-03).
struct SlopeRule {
    // From the ground to the sun. Its length counts too: a longer one makes the slopes differ more.
    core::DVec3 toSun{0.0, 0.0, 0.0};
    // What every corner has, whichever way it faces.
    double added = 0.0;

    // Whether a grid can use the numbers: only finite ones that a float holds, and a sun in some direction. A
    // rule that nobody filled in is not complete.
    [[nodiscard]] constexpr bool IsComplete() const noexcept {
        constexpr double kLargest = std::numeric_limits<float>::max();
        const auto isFinite = [](double number) { return number >= -kLargest && number <= kLargest; };
        const bool hasSun = toSun.x != 0.0 || toSun.y != 0.0 || toSun.z != 0.0;
        return hasSun && isFinite(toSun.x) && isFinite(toSun.y) && isFinite(toSun.z) && isFinite(added);
    }
};

// The part of its light, from 0 to 1, that a corner keeps for the way its slope faces: the direction straight
// up from the slope, of length 1, times the way to the sun, plus what the rule adds, cut to 0 to 1.
//
// The slope of the corner (x, y) is the flat triangle of the other three corners of its cell, (x + 1, y),
// (x + 1, y + 1) and (x, y + 1), so the height of the corner itself does not count. The heights are the ones
// that came with the grid (HeightGrid::OwnCornerHeight), and the corners that the grid does not have follow
// its rule for them. A corner outside the grid has no slope, and keeps everything.
[[nodiscard]] double SlopeFactorAt(const HeightGrid& heights, const SlopeRule& rule,
                                   GridCell corner) noexcept;

// The color that the ground has at a corner, from its light after everything was added to it: cut to 0 to
// kWholeLight, and then without the fraction. A light that is not a number is dark. The alpha is always 255.
[[nodiscard]] core::Rgba8 CornerColor(const core::Vec3& light) noexcept;

// The light of a map before anything of the frame.
class LightGrid {
public:
    // The light that the game gives to each corner of the grid of heights, row by row from y = 0, as the
    // heights. The alpha does not count. Without a rule for the slopes, each corner has just the light that
    // it was given. Returns an error when there is not exactly one light for each corner (INV-12). The rule
    // has to be complete: it is a constant of the game.
    [[nodiscard]] static core::Result<LightGrid> FromColors(const HeightGrid& heights,
                                                            std::vector<core::Rgba8> colors,
                                                            const std::optional<SlopeRule>& slopes);

    // Makes the base again with another rule for the slopes, or without one. The lights are the ones that the
    // game gave, so the map is not loaded again, and what is asked for last is the only one that counts. The
    // heights have to be the ones of the same map. It asks for no memory (INV-13).
    void UseSlopes(const HeightGrid& heights, const std::optional<SlopeRule>& slopes) noexcept;

    [[nodiscard]] GridSize Size() const noexcept { return m_size; }

    // The base of every corner, row by row: what a frame copies before it adds its own lights.
    [[nodiscard]] std::span<const core::Vec3> Base() const noexcept { return m_base; }

    // The base of a corner, or nothing for one outside the grid.
    [[nodiscard]] std::optional<core::Vec3> BaseAt(GridCell corner) const noexcept;

private:
    LightGrid(GridSize size, std::vector<core::Rgba8> colors);

    GridSize m_size;
    // As the game gave them.
    std::vector<core::Rgba8> m_colors;
    std::vector<core::Vec3> m_base;
};

} // namespace nexum::gridrpg
