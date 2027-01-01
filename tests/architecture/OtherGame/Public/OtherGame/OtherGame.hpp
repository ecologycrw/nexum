#pragma once

#include <array>
#include <cstdint>
#include <string>

#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"
#include "Nexum/GridRpg/Movement/PathFinder.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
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

// What covers a cell of the maps of that game, by the depth of its water: the land is of sand, the sea goes
// over it, moving, and from the depth of 5 on there is no land to see.
inline constexpr std::uint8_t kSandTexture = 5;
inline constexpr std::uint8_t kSeaTexture = 31;
[[nodiscard]] constexpr nexum::gridrpg::CellSurface LandSurfaceOf(std::uint8_t value) noexcept {
    const std::uint32_t depth = value & 0x07U;
    nexum::gridrpg::CellSurface surface;
    surface.hasGround = depth < 5;
    surface.baseTexture = kSandTexture;
    if (depth > 0) {
        surface.topTexture = kSeaTexture;
        surface.topMoves = true;
    }
    return surface;
}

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

// The light on the slopes of that game: the sun is over the sea in the west, a little to the north, and a
// tenth of the light comes from the sky, whichever way the land faces.
inline constexpr nexum::gridrpg::SlopeRule kWesternSun{.toSun = {-0.4, 0.2, 0.7}, .added = 0.1};
static_assert(kWesternSun.IsComplete());

// The camera of that game, in meters: it looks 35 degrees away from straight down, more from the west of the
// hero than from the south, and it is one and a half times its distance above them, plus 2 m. It sees 70
// degrees from side to side in an image of 16:9, from half a meter to 90 m ahead.
inline constexpr nexum::gridrpg::AerialCameraRules kHeroCamera{.tiltDegrees = 35.0,
                                                               .turnDegrees = -60.0,
                                                               .heightPerDistance = 1.5,
                                                               .heightAdded = 2.0,
                                                               .referenceFieldOfViewXDegrees = 70.0,
                                                               .referenceAspect = 16.0 / 9.0,
                                                               .nearDistance = 0.5,
                                                               .farDistance = 90.0};
static_assert(kHeroCamera.AreComplete());

// Its zoom has five distances, starts at the one in the middle and goes half of the way at each tick.
inline constexpr std::array<double, 5> kCameraDistances{8.0, 11.0, 16.0, 24.0, 40.0};
inline constexpr nexum::gridrpg::ZoomRules kCameraZoom{
    .distances = kCameraDistances, .firstLevel = 2, .partPerTick = 0.5};
static_assert(kCameraZoom.AreComplete());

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
