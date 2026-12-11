#include "Nexum/Animation/FrameAdvance.hpp"

#include <cmath>
#include <cstdint>

#include "Nexum/Core/Assert.hpp"

namespace nexum::animation {

namespace {

// How far before N a clip that stops at the end stays (the spec of the animations, section 2).
constexpr float kStopBeforeEnd = 0.01F;

// The frame taken back by the period: the whole part modulo the period, plus the fraction.
[[nodiscard]] float WrappedFrame(float frame, float period) {
    const float whole = std::floor(frame);
    return std::fmod(whole, period) + (frame - whole);
}

} // namespace

std::uint16_t RepeatPeriod(std::uint16_t keyCount, bool lockRootXY) noexcept {
    if (keyCount <= 1) {
        return 1;
    }
    return lockRootXY ? static_cast<std::uint16_t>(keyCount - 1) : keyCount;
}

FrameAdvance AdvanceFrame(float frame, float speed, const ClipTiming& timing) noexcept {
    NEXUM_ASSERT(std::isfinite(frame) && frame >= 0.0F);
    NEXUM_ASSERT(std::isfinite(speed) && speed >= 0.0F);
    NEXUM_ASSERT(std::isfinite(timing.endNotice) && timing.endNotice >= 0.0F);
    if (timing.keyCount <= 1) {
        return {frame, false, false};
    }
    const auto keys = static_cast<float>(timing.keyCount);
    float advanced = frame + speed;
    const bool keyChanged = std::floor(advanced) != std::floor(frame);
    if (advanced <= 0.0F) {
        advanced += keys - 1.0F;
    }
    if (timing.end == ClipEnd::StopAtEnd) {
        const bool stopped = advanced >= keys;
        return {stopped ? keys - kStopBeforeEnd : advanced, stopped, keyChanged};
    }
    const auto period = static_cast<float>(RepeatPeriod(timing.keyCount, timing.lockRootXY));
    if (advanced + timing.endNotice >= period) {
        return {WrappedFrame(advanced, period), true, keyChanged};
    }
    return {advanced, false, keyChanged};
}

bool AdvanceCursor(ClipCursor& cursor, float speed, const ClipTiming& timing) noexcept {
    const FrameAdvance advanced = AdvanceFrame(cursor.frame, speed, timing);
    if (advanced.keyChanged) {
        // The frame of a clip is below N, which fits the 16 bits of the key count.
        NEXUM_ASSERT(cursor.frame < static_cast<float>(timing.keyCount));
        cursor.previousKey = static_cast<std::uint16_t>(cursor.frame);
    }
    cursor.frame = advanced.frame;
    return advanced.finished;
}

ClipCursor CursorBetweenTicks(ClipCursor before, float speed, const ClipTiming& timing,
                              float alpha) noexcept {
    NEXUM_ASSERT(alpha >= 0.0F && alpha <= 1.0F);
    // Moved by 0, a frame at 0 would get N − 1 more, as in a tick at the speed 0: at alpha 0, nothing moved.
    if (alpha == 0.0F) {
        return before;
    }
    AdvanceCursor(before, alpha * speed, timing);
    return before;
}

} // namespace nexum::animation
