#pragma once

// The pose of one key: where each bone of a skeleton is, in the space of the model, at one key of a clip, and
// where it takes the vertices and the normals. The rules come from the knowledge center (the spec of the
// models of the original, "Pose dos ossos" and "Osso da normal", in the plan of slice 4, "Suficiência das
// descrições"):
// - the local matrix of a bone is T × R: the bone turns by the rotation of its key and then moves by its
//   position, so its own rotation does not turn its position, and the rotation of its parent does;
// - the matrix of a bone in the space of the model is parent × local, and that of a root is its local
//   matrix. An empty bone is the identity, also as the parent of another;
// - a vertex is taken by the whole matrix of its bone, and a normal only by the rotation of the bone of the
//   normal, which may differ from that of the vertex. Nothing is normalized.
//
// It is the exact pose of one key, without blending, the lock of the root, the height of the body or the turn
// of the head. The rotation of a key is the quaternion that the model keeps, and the calculations use double:
// the pose of a key serves the tools and the checks that compare with it.

#include <cstddef>
#include <optional>
#include <span>

#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace nexum::animation {

// One key of one clip of a model.
struct ClipKey {
    std::size_t clip = 0;
    std::size_t key = 0;

    friend bool operator==(const ClipKey&, const ClipKey&) = default;
};

// Places each bone at the key `key` of `clip`: `pose` gets the matrix of each bone in the space of the model,
// in the order of the bones, without asking for memory. The clip has its keys for the tracks of the skeleton,
// `key` is one of them, and `pose` has one matrix for each bone.
void PoseOfKey(const Skeleton& skeleton, const assets::ModelClip& clip, std::size_t key,
               std::span<core::DMat4> pose);

// The key that a model shows when it is not playing, which the export compares with: the first key of the
// first clip with keys. The knowledge center compares with key 0 of clip 0; when clip 0 has no keys, the
// Nexum takes the first clip that has some (the plan of slice 3). None when no clip has keys.
[[nodiscard]] std::optional<ClipKey> ReferenceKey(std::span<const assets::ModelClip> clips);

// The pose of the reference key, or every bone at the identity when no clip has keys, as PoseOfKey places it.
void ReferencePose(const Skeleton& skeleton, std::span<const assets::ModelClip> clips,
                   std::span<core::DMat4> pose);

// Where the pose takes the position of the vertex, in the space of the model.
[[nodiscard]] core::DVec3 PlacedPosition(std::span<const core::DMat4> pose,
                                         const assets::ModelVertex& vertex);

// Where the pose turns the normal of the vertex, in the space of the model: by the rotation of the bone of
// the normal, without its translation.
[[nodiscard]] core::DVec3 PlacedNormal(std::span<const core::DMat4> pose, const assets::ModelVertex& vertex);

} // namespace nexum::animation
