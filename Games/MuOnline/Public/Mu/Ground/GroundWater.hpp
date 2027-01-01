#pragma once

// How the water of a map moves with the time. Which cells have water that moves is in GroundCells.hpp, and
// the numbers are in GroundNumbers.hpp.
//
// "The spec" is the one of the ground of a map of the knowledge center
// (docs/specs/formatos/chao-do-mapa-map.md), base c405ae907 of the client.

#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::ground {

// How far the water is at this time, for the ground of a scene (GroundDraw::movement): the drift and the wind
// of the spec, section 7.
//
// `sinceStart` is the time since the program started, from the clock of the wall and not from the ticks: the
// water goes on at every frame (INV-05). A scene that has to come out always the same gives a fixed one. A
// time that is negative, infinite or not a number counts as the start, as in the clock of the ticks.
//
// The time is worked out in double, and what goes to the GPU is only the part of the last image and of the
// last turn: after days with the program open, the water moves as smoothly as at the start.
[[nodiscard]] nexum::render::GroundMovement WaterMovementAt(nexum::time::Seconds sinceStart) noexcept;

} // namespace mu::ground
