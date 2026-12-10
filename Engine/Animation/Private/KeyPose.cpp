#include "Nexum/Animation/KeyPose.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Nexum/Core/Assert.hpp"
#include "PlaceBones.hpp"

namespace nexum::animation {

void PoseOfKey(const Skeleton& skeleton, const assets::ModelClip& clip, std::size_t key,
               std::span<core::DMat4> pose) {
    const std::size_t keyCount = clip.keyCount;
    NEXUM_ASSERT(key < keyCount);
    NEXUM_ASSERT(clip.positions.size() == skeleton.TrackCount() * keyCount);
    NEXUM_ASSERT(clip.rotations.size() == clip.positions.size());
    // T × R of the key of the track.
    PlaceBones(skeleton, pose, [&clip, keyCount, key](std::uint16_t track) {
        const std::size_t at = (std::size_t{track} * keyCount) + key;
        return core::MakeTransform(core::DVec3{clip.positions[at]}, core::DQuat{clip.rotations[at]});
    });
}

std::optional<ClipKey> ReferenceKey(std::span<const assets::ModelClip> clips) {
    for (std::size_t clip = 0; clip < clips.size(); ++clip) {
        if (clips[clip].keyCount > 0) {
            return ClipKey{clip, 0};
        }
    }
    return std::nullopt;
}

void ReferencePose(const Skeleton& skeleton, std::span<const assets::ModelClip> clips,
                   std::span<core::DMat4> pose) {
    if (const std::optional<ClipKey> reference = ReferenceKey(clips)) {
        PoseOfKey(skeleton, clips[reference->clip], reference->key, pose);
        return;
    }
    NEXUM_ASSERT(pose.size() == skeleton.Bones().size());
    for (core::DMat4& matrix : pose) {
        matrix = core::DMat4{1.0};
    }
}

core::DVec3 PlacedPosition(std::span<const core::DMat4> pose, const assets::ModelVertex& vertex) {
    NEXUM_ASSERT(vertex.positionBone < pose.size());
    return core::TransformPoint(pose[vertex.positionBone], core::DVec3{vertex.position});
}

core::DVec3 PlacedNormal(std::span<const core::DMat4> pose, const assets::ModelVertex& vertex) {
    NEXUM_ASSERT(vertex.normalBone < pose.size());
    return core::TransformDirection(pose[vertex.normalBone], core::DVec3{vertex.normal});
}

} // namespace nexum::animation
