#pragma once

// The skeleton of a model of the cache, ready to be posed (IV.10 of the reference spec): for each bone, its
// parent and where its keys are in each clip, and the order in which a pose places the bones, each parent
// before its children. The clips are those of the model (Nexum/Assets/Model.hpp), read as they are: the
// skeleton only says where the keys of each bone start in them.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Nexum/Assets/Model.hpp"

namespace nexum::animation {

struct SkeletonBone {
    // The parent bone, or -1 for a root.
    std::int16_t parent = -1;
    // The track of the bone: its key k of a clip is at track × keyCount + k. An empty bone has no track and
    // no keys, and stays at the identity.
    std::optional<std::uint16_t> track;

    friend bool operator==(const SkeletonBone&, const SkeletonBone&) = default;
};

class Skeleton {
public:
    // The bones of a model that passes the rules of nexum::assets::WriteModel: at most kMostModelBones bones,
    // each parent -1 or one of the bones, and no cycle of parents. A parent may come after its child.
    explicit Skeleton(std::span<const assets::ModelBone> bones);

    // In the order of the bones of the model.
    [[nodiscard]] std::span<const SkeletonBone> Bones() const noexcept { return m_bones; }

    // Every bone once, each parent before its children: the bones in their order, where a parent that comes
    // after its child moves to just before it, with the ancestors that it waits for.
    [[nodiscard]] std::span<const std::uint16_t> PlacingOrder() const noexcept { return m_placingOrder; }

    // How many bones have a track: a clip of N keys has N × TrackCount() positions and as many rotations.
    [[nodiscard]] std::size_t TrackCount() const noexcept { return m_trackCount; }

private:
    std::vector<SkeletonBone> m_bones;
    std::vector<std::uint16_t> m_placingOrder;
    std::size_t m_trackCount = 0;
};

} // namespace nexum::animation
