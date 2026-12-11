#pragma once

// How the frame of a clip moves at each tick, and how the clip ends (the plan of slice 4, "Suficiência das
// descrições", has the sources):
// - the frame is a key with a fraction: 2.5 is halfway from key 2 to key 3. Each tick adds the speed, in keys
//   per tick, as it is, with no factor for the frame (INV-05);
// - a clip of one key or none does not move;
// - when the game asks for it (ClipRules::frameAtZeroJumpsToEnd), a frame that ends the tick at 0 or below
//   gets N − 1 more, N being the key count: a clip at 0 with a speed of 0 jumps to N − 1;
// - a clip that stops at the end stays just before N when the frame reaches N, as far before as the game says
//   (ClipRules::stopBeforeEnd);
// - a clip that repeats goes back by its period when the frame reaches it, keeping the fraction: the period
//   is N, or N − 1 when the root keeps its X and Y. The lock of the root does not change a clip that stops at
//   the end.
//
// The speed of each clip, how it ends and the rules are data of the game (ADR 0037): the model does not have
// them.

#include <cstdint>

#include "Nexum/Animation/ClipRules.hpp"

namespace nexum::animation {

// How a clip ends when its frame reaches the end.
enum class ClipEnd : std::uint8_t {
    // It goes back to the start and plays again.
    Repeat,
    // It stays just before the end (ClipRules::stopBeforeEnd).
    StopAtEnd,
};

// What decides how the frame of a clip moves, besides the speed.
struct ClipTiming {
    // N, the keys of the clip.
    std::uint16_t keyCount = 0;
    // The root keeps its X and Y while the clip plays (nexum::assets::ModelClip::lockRootXY).
    bool lockRootXY = false;
    ClipEnd end = ClipEnd::Repeat;
    // A clip that repeats already says that it finished when its frame is this many keys or less from the end
    // of its period, without going back earlier. It is 0 except where the game wants to know it early.
    float endNotice = 0.0F;
    // The rules of the game for its clips.
    ClipRules rules;
};

// The frame after one tick.
struct FrameAdvance {
    float frame = 0.0F;
    // The frame reached the end in this tick: a clip that repeats went back to the start (or came within
    // `endNotice` keys of it), and a clip that stops at the end would pass N and stayed just before it, which
    // it says again at each tick that would pass N.
    bool finished = false;
    // The whole part of the frame plus the speed differs from that of the frame, counted before the frame
    // goes back by the period or gets N − 1 more: the frame left the key it was on.
    bool keyChanged = false;
};

// The period of a clip that repeats, in keys: N, or N − 1 when the root keeps its X and Y; at least 1. The
// displayed pose takes its samples with the same period, whatever the end of the clip.
[[nodiscard]] std::uint16_t RepeatPeriod(std::uint16_t keyCount, bool lockRootXY) noexcept;

// Moves the frame by one tick at `speed` keys per tick. The frame, the speed and `timing.endNotice` are
// finite and not negative, and `timing.rules.stopBeforeEnd` is at least 0 and below 1.
[[nodiscard]] FrameAdvance AdvanceFrame(float frame, float speed, const ClipTiming& timing) noexcept;

// Where a clip is: its frame, and the key that the frame left the last time it changed key, which the
// displayed pose blends from (the spec of the animations, "7. A mistura das poses"). A clip starts at {0, 0}.
struct ClipCursor {
    float frame = 0.0F;
    std::uint16_t previousKey = 0;

    friend bool operator==(const ClipCursor&, const ClipCursor&) = default;
};

// One tick: moves the frame as AdvanceFrame does and, when the frame leaves its key, keeps that key, the
// whole part of the frame before the tick. Gives whether the clip finished (FrameAdvance::finished).
bool AdvanceCursor(ClipCursor& cursor, float speed, const ClipTiming& timing) noexcept;

// The cursor drawn between two ticks (IV.10 of the reference spec): `before`, the cursor of the tick before,
// moved by `alpha` (from 0 to 1) of the speed of the tick that followed it, with the same rules. With alpha 0
// it is `before`, even at frame 0, which a tick at the speed 0 may take to N − 1, and with alpha 1 the
// cursor of that tick; a clip that repeats goes back to the start between the two ticks as in a tick.
[[nodiscard]] ClipCursor CursorBetweenTicks(ClipCursor before, float speed, const ClipTiming& timing,
                                            float alpha) noexcept;

} // namespace nexum::animation
