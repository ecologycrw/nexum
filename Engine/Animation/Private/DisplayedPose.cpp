#include "Nexum/Animation/DisplayedPose.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Nexum/Core/Assert.hpp"
#include "PlaceBones.hpp"

namespace nexum::animation {

namespace {

// Two rotations whose components all differ by this or less are not blended (the spec of the animations,
// section 7).
constexpr float kSameRotation = 0.001F;
// A blended rotation with a squared length of this or less keeps the first rotation (idem).
constexpr float kShortestBlend = 0.000001F;

// The two keys of a clip that make the pose, and the weight of the second.
struct KeyBlend {
    std::size_t from = 0;
    std::size_t to = 0;
    float weight = 0.0F;
};

// A sample at the frame minus one key, modulo the period: the key below it, the next one and the fraction.
[[nodiscard]] KeyBlend SampleBeforeFrame(float frame, std::size_t period) {
    const auto keys = static_cast<float>(period);
    float sample = std::fmod(frame - 1.0F, keys);
    if (sample < 0.0F) {
        sample += keys;
    }
    const float whole = std::floor(sample);
    const auto below = static_cast<std::size_t>(whole);
    return {below, (below + 1) % period, sample - whole};
}

[[nodiscard]] KeyBlend BlendOfCursor(const assets::ModelClip& clip, const ClipCursor& cursor) {
    const float whole = std::floor(cursor.frame);
    const auto current = static_cast<std::size_t>(whole);
    const KeyBlend normal{cursor.previousKey, current, cursor.frame - whole};
    if (clip.keyCount < 2) {
        return normal;
    }
    const std::size_t period = RepeatPeriod(clip.keyCount, clip.lockRootXY);
    const std::size_t moved = ((current % period) + period - (cursor.previousKey % period)) % period;
    return moved < 2 ? normal : SampleBeforeFrame(cursor.frame, period);
}

[[nodiscard]] bool IsSameRotation(const core::Quat& first, const core::Quat& second) {
    return std::abs(first.x - second.x) <= kSameRotation && std::abs(first.y - second.y) <= kSameRotation &&
           std::abs(first.z - second.z) <= kSameRotation && std::abs(first.w - second.w) <= kSameRotation;
}

[[nodiscard]] float DotOf(const core::Quat& first, const core::Quat& second) {
    return (first.x * second.x) + (first.y * second.y) + (first.z * second.z) + (first.w * second.w);
}

// NLERP by the shorter way, keeping `first` when the two are the same or the blend has no direction.
[[nodiscard]] core::Quat BlendRotations(const core::Quat& first, const core::Quat& second, float weight) {
    if (IsSameRotation(first, second)) {
        return first;
    }
    const core::Quat shorter = DotOf(first, second) < 0.0F ? -second : second;
    const core::Quat sum = (first * (1.0F - weight)) + (shorter * weight);
    const float squaredLength = DotOf(sum, sum);
    if (squaredLength <= kShortestBlend) {
        return first;
    }
    return sum * (1.0F / std::sqrt(squaredLength));
}

// The track of bone 0 when the clip locks the root and bone 0 is not empty.
[[nodiscard]] std::optional<std::uint16_t> LockedTrack(const Skeleton& skeleton,
                                                       const assets::ModelClip& clip) {
    const std::span<const SkeletonBone> bones = skeleton.Bones();
    if (!clip.lockRootXY || bones.empty()) {
        return std::nullopt;
    }
    return bones.front().track;
}

} // namespace

void DisplayedPose(const Skeleton& skeleton, const assets::ModelClip& clip, const ClipCursor& cursor,
                   std::span<core::Mat4> pose) {
    const std::size_t keyCount = clip.keyCount;
    NEXUM_ASSERT(keyCount > 0);
    NEXUM_ASSERT(std::isfinite(cursor.frame) && cursor.frame >= 0.0F &&
                 cursor.frame < static_cast<float>(keyCount));
    NEXUM_ASSERT(cursor.previousKey < keyCount);
    NEXUM_ASSERT(clip.positions.size() == skeleton.TrackCount() * keyCount);
    NEXUM_ASSERT(clip.rotations.size() == clip.positions.size());
    const KeyBlend blend = BlendOfCursor(clip, cursor);
    const std::optional<std::uint16_t> lockedTrack = LockedTrack(skeleton, clip);
    PlaceBones(skeleton, pose, [&](std::uint16_t track) {
        const std::size_t first = std::size_t{track} * keyCount;
        const core::Vec3& from = clip.positions[first + blend.from];
        core::Vec3 position = from + ((clip.positions[first + blend.to] - from) * blend.weight);
        if (track == lockedTrack) {
            position.x = clip.positions[first].x;
            position.y = clip.positions[first].y;
        }
        const core::Quat rotation = BlendRotations(clip.rotations[first + blend.from],
                                                   clip.rotations[first + blend.to], blend.weight);
        return core::MakeTransform(position, rotation);
    });
}

} // namespace nexum::animation
