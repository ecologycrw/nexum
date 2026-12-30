#pragma once

#include <cstdint>
#include <string>

#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace other_game {

// A game written by another developer: it only knows the public interfaces of the engine and of the kit.
[[nodiscard]] std::string DescribeFoundation();

// What the value of a cell means in that game, which the kit does not know: the depth of the water, from 0
// for dry land to 7, and tall grass, which may grow at any depth.
inline constexpr std::uint8_t kTallGrass = 0x80;
// The wall of a castle, which nobody walks through. Its top is level, whatever the land under it.
inline constexpr std::uint8_t kCastleWall = 0x10;

// The hero of that game wades up to the depth of 3, and tall grass never stops it.
[[nodiscard]] nexum::gridrpg::WalkRule HeroWalkRule() noexcept;

// How that hero looks for a path: costs of its own, the whole cost as the estimate, the sides before the
// corners, and a start from any cell of the map.
[[nodiscard]] nexum::gridrpg::PathRules HeroPathRules() noexcept;

// The heights of the maps of that game, in meters: cells of 2 m, islands in a sea that is as deep on every
// side, and the top of the castle walls at 12 m.
inline constexpr nexum::gridrpg::HeightRules kLandHeights{.cellSide = 2.0F,
                                                          .heightBefore = -5.0F,
                                                          .heightAfter = -5.0F,
                                                          .specialBits = kCastleWall,
                                                          .specialHeight = 12.0F,
                                                          .farCorners =
                                                              nexum::gridrpg::FarCorners::RepeatLast};
static_assert(kLandHeights.AreComplete());

// A piece of that game that walks one cell to the east on every tick of the engine's tick clock.
class Walker {
public:
    // Runs the ticks of one frame and returns how many ran.
    std::uint32_t Frame(nexum::time::Seconds frameTime) noexcept;

    [[nodiscard]] std::int64_t Cell() const noexcept { return m_cell; }
    [[nodiscard]] const nexum::time::TickClock& Clock() const noexcept { return m_clock; }

private:
    nexum::time::TickClock m_clock;
    std::int64_t m_cell = 0;
};

} // namespace other_game
