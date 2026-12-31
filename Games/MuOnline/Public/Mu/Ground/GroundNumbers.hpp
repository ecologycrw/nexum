#pragma once

// The numbers of the MU for the ground of a map and for the camera over it, which the kit takes as data
// (Nexum/GridRpg/Grid, Light, Camera and Terrain): the heights, the textures of the cells, the background,
// the light on the slopes, how the camera sees, its zoom and how far the mouse reaches. And the ones of the
// water and of the wind, for the ground of the engine (Nexum/Render/SceneList.hpp, GroundMovement).
//
// Each number says where it comes from, always at the base c405ae907 of the client. "The spec" is the spec of
// the ground of a map of the knowledge center (docs/specs/formatos/chao-do-mapa-map.md), and "the spec of the
// heights", its spec of the heights of the maps, which the plan of slice 10 names.

#include <array>
#include <chrono>
#include <cstdint>

#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/GridRpg/Light/LightGrid.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace mu::ground {

// The heights of a map (the spec of the heights, "Altura num ponto qualquer"): cells of 100, the height 0 for
// a point with a negative x or y, and the special height after the map and in the cells with the bit 0x40.
// The special height is 1,200 (the reference spec, I.3.1). The far corners of the last column and of the last
// row are the ones of the other side of the map.
inline constexpr nexum::gridrpg::HeightRules kHeightRules{.cellSide = 100.0F,
                                                          .heightBefore = 0.0F,
                                                          .heightAfter = 1'200.0F,
                                                          .specialBits = world::kSpecialHeight,
                                                          .specialHeight = 1'200.0F,
                                                          .farCorners = nexum::gridrpg::FarCorners::GoAround};
static_assert(kHeightRules.AreComplete());

// The most columns and the most rows of a map: every map of the game has 256 x 256 cells (the spec, "Para que
// serve").
inline constexpr std::uint16_t kLargestMapSide = 256;

// The textures of the ground (the spec, section 2): the numbers of the game go from 0 to 29. In the upper
// layer of a map, 255 is no texture.
inline constexpr std::uint8_t kGroundTextureCount = 30;
inline constexpr std::uint8_t kNoUpperTexture = 255;

// The water, the only texture that moves in the maps that Nexum draws (the spec, section 7).
inline constexpr std::uint8_t kWaterTexture = 5;

// The water drifts along U, one whole image in this time (the spec, section 7, "mover").
inline constexpr nexum::time::Seconds kWaterDriftTime{20.0};

// The wind of a map (the spec, section 7, "vento"): at the column x, t milliseconds after the program
// started, it is 10 × sin((t mod 720,000) × 0.002 + 5 × x), with the angle in radians. The time of the wind
// starts again at 720 s, which is not a whole number of turns: by the letter of the spec, the wave jumps
// there. The grass of the original has the same wind (section 8).
inline constexpr double kWindStrength = 10.0;
inline constexpr double kWindRadiansPerSecond = 2.0;
inline constexpr double kWindRadiansPerColumn = 5.0;
inline constexpr nexum::time::Seconds kWindTime{720.0};

// How much of the wind the water takes, along V, in images (the spec, section 7): up to 0.02 to each side.
inline constexpr double kWaterPerWind = 0.002;

// The upper texture covers everything at a corner with this number in the blend of the map, whose numbers go
// from 0 (the spec, section 1).
inline constexpr std::uint8_t kWholeBlend = 255;

// How many pixels of a texture a cell covers, along x and along y, whatever its size (the spec, section 4).
inline constexpr std::uint32_t kTexelsPerCell = 64;

// What is seen where there is no ground: beyond the map, in its last column and its last row, and in the
// cells without ground (the spec, section 9). The code of the original has the three divided by 256, and the
// spec gives this color.
inline constexpr nexum::core::Rgba8 kBackground{.r = 10, .g = 20, .b = 14, .a = 255};

// The light on the slopes in the choice of the code of 2021 (the spec, section 6.2 and section 6.4): the sun
// and the 0.5 that every corner has. Level ground keeps its whole light.
inline constexpr nexum::gridrpg::SlopeRule kSlopeRule{.toSun = {0.5, -0.5, 0.5}, .added = 0.5};
static_assert(kSlopeRule.IsComplete());

// The same in the Battle Castle, which has another sun (the spec, section 6.2).
inline constexpr nexum::gridrpg::SlopeRule kBattleCastleSlopeRule{.toSun = {0.5, -1.0, 1.0}, .added = 0.5};
static_assert(kBattleCastleSlopeRule.IsComplete());

// The folder of the Battle Castle, the map of the siege, whose number is 30. The knowledge center says it in
// parts: its spec of the terrain attributes puts the walls of that castle and the grid of the siege in the
// folder 31 (section 5.1 and "Visão geral"), and the initial data of OpenMU, base b53c704c6, has the siege in
// the map 30.
inline constexpr std::uint32_t kBattleCastleFolder = 31;

// The camera follows the feet of the character. In a cell of the special height, it follows this height
// instead of theirs (the spec, section 10, "Ajustes"; the reference spec, I.3.1).
inline constexpr double kCameraHeightOnSpecialCell = 1'201.0;

// How far straight ahead of the camera the mouse finds the ground (the spec, section 5): without the 1.4 that
// takes the drawing farther.
inline constexpr double kMouseReach = 3'000.0;

// The camera of the game (the spec, section 10):
// - "Rotação da vista": the view turns by -45° around Z and then by -48.5° around X. The eye turns the other
//   way, and the camera of the kit is told how the eye turns. The turn has the sine and the cosine of 45°,
//   which the spec writes as 0.7071 in the position;
// - "Posição": along the ground at the distance of the zoom, and 150 less than it up;
// - "FOV": 40° from side to side in an image of 4:3;
// - "Plano próximo" and "Plano distante": 20, and 3,000 × 1.4.
inline constexpr nexum::gridrpg::AerialCameraRules kCameraRules{.tiltDegrees = 48.5,
                                                                .turnDegrees = 45.0,
                                                                .heightPerDistance = 1.0,
                                                                .heightAdded = -150.0,
                                                                .referenceFieldOfViewXDegrees = 40.0,
                                                                .referenceAspect = 4.0 / 3.0,
                                                                .nearDistance = 20.0,
                                                                .farDistance = 4'200.0};
static_assert(kCameraRules.AreComplete());

// The 8 distances of the zoom (the spec, section 10, "O zoom"). It starts at the fourth one, 1,300, and goes
// a third of what is missing every 40 ms, which is one tick. In the original, the zoom starts locked: whether
// the player may change it is of each screen, and not of these numbers.
inline constexpr std::array<double, 8> kZoomDistances{1'000.0, 1'100.0, 1'200.0, 1'300.0,
                                                      1'400.0, 1'500.0, 1'600.0, 1'700.0};
inline constexpr nexum::gridrpg::ZoomRules kZoomRules{
    .distances = kZoomDistances, .firstLevel = 3, .partPerTick = 1.0 / 3.0};
static_assert(kZoomRules.AreComplete());
static_assert(kZoomDistances[kZoomRules.firstLevel] == 1'300.0);
static_assert(nexum::time::kTickDuration == std::chrono::milliseconds{40});

} // namespace mu::ground
