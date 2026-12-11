#include "Nexum/Animation/Skeleton.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace nexum::animation {

namespace {

// Each bone that is not empty takes the next track, in the order of the bones.
[[nodiscard]] std::vector<SkeletonBone> TrackedBones(std::span<const assets::ModelBone> bones) {
    std::vector<SkeletonBone> tracked(bones.size());
    std::uint16_t next = 0;
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        NEXUM_ASSERT(bones[bone].parent < 0 || static_cast<std::size_t>(bones[bone].parent) < bones.size());
        tracked[bone].parent = bones[bone].parent;
        if (!bones[bone].empty) {
            tracked[bone].track = next;
            ++next;
        }
    }
    return tracked;
}

// Puts in `waiting` the bone and then its ancestors, up to a root or to the first one already placed. The
// parents never make a cycle (the rules of the model), so the climb ends within the bone count.
void ClimbToPlaced(std::span<const SkeletonBone> bones, const std::vector<bool>& placed, std::size_t first,
                   std::vector<std::uint16_t>& waiting) {
    for (std::size_t bone = first; !placed[bone];) {
        waiting.push_back(static_cast<std::uint16_t>(bone));
        NEXUM_ASSERT(waiting.size() <= bones.size());
        const std::int16_t parent = bones[bone].parent;
        if (parent < 0) {
            return;
        }
        bone = static_cast<std::size_t>(parent);
    }
}

// Each bone after its ancestors: the last one that waits is placed first.
[[nodiscard]] std::vector<std::uint16_t> PlacingOrderOf(std::span<const SkeletonBone> bones) {
    std::vector<std::uint16_t> order;
    order.reserve(bones.size());
    std::vector<bool> placed(bones.size(), false);
    std::vector<std::uint16_t> waiting;
    for (std::size_t first = 0; first < bones.size(); ++first) {
        ClimbToPlaced(bones, placed, first, waiting);
        for (; !waiting.empty(); waiting.pop_back()) {
            order.push_back(waiting.back());
            placed[waiting.back()] = true;
        }
    }
    return order;
}

} // namespace

Skeleton::Skeleton(std::span<const assets::ModelBone> bones)
    : m_bones(TrackedBones(bones)), m_placingOrder(PlacingOrderOf(m_bones)) {
    NEXUM_ASSERT(bones.size() <= assets::kMostModelBones);
    for (const SkeletonBone& bone : m_bones) {
        if (bone.track) {
            ++m_trackCount;
        }
    }
}

} // namespace nexum::animation
