#pragma once

// The pose that a model shows while one clip plays. The rules come from the knowledge center (the spec of the
// animations, "7. A mistura das poses", and the spec of the models of the original, `LockPositions`, in the
// plan of slice 4, "Suficiência das descrições"):
// - which keys are blended: when the frame moved 0 or 1 key from the previous key, modulo the period, the
//   previous key and the key of the frame, by the fraction of the frame. So the pose shows the frame minus
//   one key, and a clip that has not left key 0 shows key 0. When the frame jumped 2 keys or more, a sample
//   at the frame minus one: the key below it and the next one, modulo the period, by its fraction. A clip of
//   one key is always blended the first way. The period is that of RepeatPeriod, also for a clip that stops
//   at the end;
// - the blend of each bone: the positions linearly, and the rotations by NLERP, turning the sign of the
//   second rotation when the dot product is negative, so the turn takes the shorter way. The rotation of the
//   first key stays as it is when each of the 4 components differs by 0.001 or less, without turning the
//   sign, or when the blended sum has a squared length of 0.000001 or less;
// - the lock of the root, after the blend: when the clip has it, bone 0, if it is not empty, takes the X and
//   Y of its key 0, and keeps its blended Z and its rotation.
//
// It is the pose of one clip, without the blend between two clips, the height of the body or the turn of the
// head, which come with the characters.

#include <span>

#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace nexum::animation {

// Places each bone as `clip` shows it at `cursor`: `pose` gets the matrix of each bone in the space of the
// model, in the order of the bones, without asking for memory. The clip has at least one key and its keys for
// the tracks of the skeleton, the cursor came from AdvanceCursor (its frame and its previous key below N),
// and `pose` has one matrix for each bone.
void DisplayedPose(const Skeleton& skeleton, const assets::ModelClip& clip, const ClipCursor& cursor,
                   std::span<core::Mat4> pose);

} // namespace nexum::animation
