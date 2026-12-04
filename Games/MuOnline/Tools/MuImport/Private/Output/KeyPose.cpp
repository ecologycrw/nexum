#include "MuImport/Output/KeyPose.hpp"

#include <algorithm>
#include <cmath>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <numbers>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace muimport::output {

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;

constexpr double kApproximateNormalRadians = kApproximateNormalDegrees * std::numbers::pi / 180.0;

// The pose.

// Where the keys of each bone start in a clip: the t-th bone that is not empty has its keys from t × keyCount
// on. An empty bone has none, and its entry is never read.
[[nodiscard]] std::vector<std::size_t> AnimatedIndices(const std::vector<assets::ModelBone>& bones) {
    std::vector<std::size_t> indices(bones.size(), 0);
    std::size_t next = 0;
    for (std::size_t bone = 0; bone < bones.size(); ++bone) {
        if (!bones[bone].empty) {
            indices[bone] = next;
            ++next;
        }
    }
    return indices;
}

// T × R of the key of the bone.
[[nodiscard]] core::DMat4 LocalMatrix(const assets::ModelClip& clip, std::size_t animatedIndex,
                                      std::size_t key) {
    const std::size_t at = animatedIndex * std::size_t{clip.keyCount} + key;
    return core::MakeTransform(core::DVec3{clip.positions[at]}, core::DQuat{clip.rotations[at]});
}

// Puts in `waiting` the bone and then its ancestors, up to a root or to the first one already placed. The
// parents never make a cycle (the rules of the model), so the climb ends within the bone count.
void ClimbToPlaced(const std::vector<assets::ModelBone>& bones, const std::vector<bool>& placed,
                   std::size_t first, std::vector<std::size_t>& waiting) {
    for (std::size_t bone = first; !placed[bone];) {
        waiting.push_back(bone);
        NEXUM_ASSERT(waiting.size() <= bones.size());
        const std::int16_t parent = bones[bone].parent;
        if (parent < 0) {
            return;
        }
        bone = static_cast<std::size_t>(parent);
    }
}

// The approximate normals.

// The bone of the position and the bone of the normal of a vertex.
struct BonePair {
    std::uint16_t position = 0;
    std::uint16_t normal = 0;

    friend auto operator<=>(const BonePair&, const BonePair&) = default;
};

// The pairs of different bones that the vertices of the meshes use, in order and without repetition.
[[nodiscard]] std::vector<BonePair> PairsOfDifferentBones(const assets::Model& model) {
    std::vector<BonePair> pairs;
    for (const assets::ModelMesh& mesh : model.meshes) {
        for (const assets::ModelVertex& vertex : mesh.vertices) {
            if (vertex.positionBone != vertex.normalBone) {
                pairs.push_back(BonePair{vertex.positionBone, vertex.normalBone});
            }
        }
    }
    std::ranges::sort(pairs);
    const auto repeated = std::ranges::unique(pairs);
    pairs.erase(repeated.begin(), repeated.end());
    return pairs;
}

// The turn of the bone of the normal as the bone of the position sees it: Rv⁻¹ × Rn, in the rotation part.
[[nodiscard]] core::DMat4 TurnBetween(std::span<const core::DMat4> pose, const BonePair& pair) {
    return core::Inverse(pose[pair.position]) * pose[pair.normal];
}

// The angle of the rotation part of the matrix, from 0 to pi. For a rotation of an angle a, the trace of the
// rotation part is 1 + 2 cos(a), and the differences of the elements across the diagonal make a vector of
// length 2 sin(a). The arc tangent of the two stays precise for small angles, where the arc cosine of the
// trace does not. The elements are matrix[column][row].
[[nodiscard]] double RotationAngle(const core::DMat4& matrix) {
    const core::DVec3 twiceSine{matrix[1][2] - matrix[2][1], matrix[2][0] - matrix[0][2],
                                matrix[0][1] - matrix[1][0]};
    const double cosine = (matrix[0][0] + matrix[1][1] + matrix[2][2] - 1.0) / 2.0;
    return std::atan2(core::Length(twiceSine) / 2.0, cosine);
}

// Marks each pair whose turn in the pose differs from the turn at the reference key by more than the limit.
void MarkChangedPairs(std::span<const core::DMat4> pose, const std::vector<BonePair>& pairs,
                      const std::vector<core::DMat4>& undoReference, std::vector<bool>& changed) {
    for (std::size_t pair = 0; pair < pairs.size(); ++pair) {
        if (!changed[pair] &&
            RotationAngle(undoReference[pair] * TurnBetween(pose, pairs[pair])) > kApproximateNormalRadians) {
            changed[pair] = true;
        }
    }
}

// For each pair, whether its turn changes more than the limit at some key of some clip.
[[nodiscard]] std::vector<bool> ChangedPairs(const assets::Model& model, const std::vector<BonePair>& pairs) {
    std::vector<bool> changed(pairs.size(), false);
    const std::optional<ClipKey> reference = ReferenceKey(model);
    if (!reference) {
        // Every bone is the identity, and nothing turns.
        return changed;
    }
    const std::vector<core::DMat4> referencePose = PoseOfKey(model, *reference);
    std::vector<core::DMat4> undoReference;
    undoReference.reserve(pairs.size());
    for (const BonePair& pair : pairs) {
        undoReference.push_back(core::Inverse(TurnBetween(referencePose, pair)));
    }
    for (std::size_t clip = 0; clip < model.clips.size(); ++clip) {
        for (std::size_t key = 0; key < model.clips[clip].keyCount; ++key) {
            MarkChangedPairs(PoseOfKey(model, ClipKey{clip, key}), pairs, undoReference, changed);
        }
    }
    return changed;
}

// How many corners of the mesh use a pair that changed.
[[nodiscard]] std::size_t CountInMesh(const assets::ModelMesh& mesh, const std::vector<BonePair>& pairs,
                                      const std::vector<bool>& changed) {
    std::size_t count = 0;
    for (const std::uint32_t index : mesh.indices) {
        const assets::ModelVertex& vertex = mesh.vertices[index];
        if (vertex.positionBone == vertex.normalBone) {
            continue;
        }
        const auto found = std::ranges::lower_bound(pairs, BonePair{vertex.positionBone, vertex.normalBone});
        if (changed[static_cast<std::size_t>(std::distance(pairs.begin(), found))]) {
            ++count;
        }
    }
    return count;
}

} // namespace

std::vector<core::DMat4> PoseOfKey(const assets::Model& model, ClipKey at) {
    NEXUM_ASSERT(at.clip < model.clips.size());
    const assets::ModelClip& clip = model.clips[at.clip];
    NEXUM_ASSERT(at.key < clip.keyCount);

    const std::vector<assets::ModelBone>& bones = model.bones;
    const std::vector<std::size_t> animated = AnimatedIndices(bones);
    // The identity is already the pose of an empty bone.
    std::vector<core::DMat4> pose(bones.size(), core::DMat4{1.0});
    std::vector<bool> placed(bones.size(), false);
    // Each bone waits for its parent: the last one in the list is placed first.
    std::vector<std::size_t> waiting;
    for (std::size_t first = 0; first < bones.size(); ++first) {
        ClimbToPlaced(bones, placed, first, waiting);
        for (; !waiting.empty(); waiting.pop_back()) {
            const std::size_t bone = waiting.back();
            if (!bones[bone].empty) {
                const core::DMat4 local = LocalMatrix(clip, animated[bone], at.key);
                const std::int16_t parent = bones[bone].parent;
                pose[bone] = parent < 0 ? local : pose[static_cast<std::size_t>(parent)] * local;
            }
            placed[bone] = true;
        }
    }
    return pose;
}

std::optional<ClipKey> ReferenceKey(const assets::Model& model) {
    for (std::size_t clip = 0; clip < model.clips.size(); ++clip) {
        if (model.clips[clip].keyCount > 0) {
            return ClipKey{clip, 0};
        }
    }
    return std::nullopt;
}

std::vector<core::DMat4> ReferencePose(const assets::Model& model) {
    const std::optional<ClipKey> reference = ReferenceKey(model);
    if (!reference) {
        return std::vector<core::DMat4>(model.bones.size(), core::DMat4{1.0});
    }
    return PoseOfKey(model, *reference);
}

core::DVec3 PlacedPosition(std::span<const core::DMat4> pose, const assets::ModelVertex& vertex) {
    NEXUM_ASSERT(vertex.positionBone < pose.size());
    return core::TransformPoint(pose[vertex.positionBone], core::DVec3{vertex.position});
}

core::DVec3 PlacedNormal(std::span<const core::DMat4> pose, const assets::ModelVertex& vertex) {
    NEXUM_ASSERT(vertex.normalBone < pose.size());
    return core::TransformDirection(pose[vertex.normalBone], core::DVec3{vertex.normal});
}

std::vector<std::size_t> CountApproximateNormals(const assets::Model& model) {
    std::vector<std::size_t> counts(model.meshes.size(), 0);
    const std::vector<BonePair> pairs = PairsOfDifferentBones(model);
    if (pairs.empty()) {
        return counts;
    }
    const std::vector<bool> changed = ChangedPairs(model, pairs);
    for (std::size_t mesh = 0; mesh < model.meshes.size(); ++mesh) {
        counts[mesh] = CountInMesh(model.meshes[mesh], pairs, changed);
    }
    return counts;
}

std::optional<std::string> ApproximateNormalWarning(std::size_t corners) {
    if (corners == 0) {
        return std::nullopt;
    }
    // The 0.1 is kApproximateNormalDegrees.
    return std::to_string(corners) + (corners == 1 ? " corner has" : " corners have") +
           " an approximate normal: the turn between the bone of the vertex and the bone of the normal "
           "changes "
           "more than 0.1 degrees from the first key, and a format with one bone per vertex, such as glTF, "
           "gets the normal exact only there";
}

} // namespace muimport::output
