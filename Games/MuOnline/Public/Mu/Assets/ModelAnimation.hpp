#pragma once

// How the clips of a MU model play in the Classic look: the rules that the engine gets as neutral numbers and
// choices, without knowing they are MU's (INV-03), as the light of the models (MeshDrawing.hpp).
//
// The rules come from the knowledge center, base c405ae907: its spec of the animations (animacoes.md, "2. O
// avanço e o modo de fim" and "7. A mistura das poses", with the vectors of the advance at 25 FPS and of the
// NLERP, updated on 2026-12-05 in its commit 37a1ceb).

#include "Nexum/Animation/ClipRules.hpp"

namespace mu::assets {

// The rules of the clips of every MU model (section 2 and section 7):
// - a clip that stops at the end stays at N − 0.01;
// - a frame that ends the tick at 0 or below gets N − 1 more, so a clip at 0 with a speed of 0 jumps to
//   N − 1;
// - the rotation of the key below stays when each of the 4 components of the two rotations differs by 0.001
//   or less, or when the blended sum has a squared length of 0.000001 or less.
inline constexpr nexum::animation::ClipRules kModelClipRules{.stopBeforeEnd = 0.01F,
                                                             .frameAtZeroJumpsToEnd = true,
                                                             .sameRotation = 0.001F,
                                                             .shortestBlend = 0.000001F};

} // namespace mu::assets
