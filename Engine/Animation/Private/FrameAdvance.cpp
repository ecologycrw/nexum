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

} // namespace nexum::animation
