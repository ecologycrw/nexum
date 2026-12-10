#pragma once

// Places the bones of a skeleton from the local matrix of each track, for the pose of one key (double) and
// the displayed pose (float).

#include <cstddef>
#include <cstdint>
#include <span>

#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Core/Assert.hpp"

namespace nexum::animation {

// Places each bone in the order of the skeleton: an empty bone at the identity, and the others at parent ×
// local, where `localOf` gives the local matrix of a track.
template <typename Matrix, typename LocalOf>
void PlaceBones(const Skeleton& skeleton, std::span<Matrix> pose, LocalOf localOf) {
    const std::span<const SkeletonBone> bones = skeleton.Bones();
    NEXUM_ASSERT(pose.size() == bones.size());
    for (const std::uint16_t bone : skeleton.PlacingOrder()) {
        const SkeletonBone& placed = bones[bone];
        if (!placed.track) {
            pose[bone] = Matrix(1);
            continue;
        }
        const Matrix local = localOf(*placed.track);
        pose[bone] = placed.parent < 0 ? local : pose[static_cast<std::size_t>(placed.parent)] * local;
    }
}

} // namespace nexum::animation
