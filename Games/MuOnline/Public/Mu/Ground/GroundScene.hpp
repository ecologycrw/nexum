#pragma once

// The ground of a map in the scene of a frame, in both builds: what a camera sees of it, for the drawing of
// the engine (Nexum/Render/SceneList.hpp). It only reads the ground (INV-04) and asks for no memory (INV-13).

#include "Mu/Ground/GroundLoading.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace mu::ground {

// Has the scene show the ground through this camera, whose matrix takes a point of the world to the clip
// space of the whole target: the projection times the view, squeezed into a part of the target when only that
// part is seen. Only the parts of the ground that may be in the image go to the scene, and the choice is made
// with the matrix as it was given, before it is rounded for the GPU (ViewVolume).
//
// `movement` is how far the water is (WaterMovementAt). The scene has to have no ground yet, which is how
// SceneList::Reset leaves it. Its clear color is what is seen where there is no ground (kBackground).
void ShowGround(const LoadedGround& ground, const nexum::core::DMat4& viewProjection,
                const nexum::render::GroundMovement& movement, nexum::render::SceneList& scene);

} // namespace mu::ground
