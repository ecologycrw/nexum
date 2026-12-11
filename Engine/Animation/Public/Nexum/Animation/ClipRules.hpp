#pragma once

// The rules of a game for playing its clips: the numbers and the choices of the advance and of the displayed
// pose that the engine does not decide (INV-03). The defaults are neutral: each rule changes nothing until
// the game sets it, as the light of a scene (nexum::render::SceneLight).

namespace nexum::animation {

struct ClipRules {
    // How far before N, in keys, a clip that stops at the end stays: above 0 and below 1. At 0, the default,
    // it stays at the float just below N.
    float stopBeforeEnd = 0.0F;
    // A frame that ends the tick at 0 or below gets N − 1 more, so a clip at 0 with a speed of 0 jumps to
    // N − 1. Off by default: such a frame stays where it is.
    bool frameAtZeroJumpsToEnd = false;
    // The rotation of the first key stays as it is when each of the 4 components of the two rotations differs
    // by this or less, without turning the sign of the second. At 0, the default, only when the two are
    // equal.
    float sameRotation = 0.0F;
    // The rotation of the first key also stays when the blended sum has a squared length of this or less. At
    // 0, the default, only when the sum has no length, and so no direction.
    float shortestBlend = 0.0F;
};

} // namespace nexum::animation
