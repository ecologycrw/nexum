#include "MuImport/Output/ApproximateNormals.hpp"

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

#include "MuImport/Text/MessageText.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Core/Math.hpp"

namespace muimport::output {

namespace {

namespace animation = nexum::animation;
namespace assets = nexum::assets;
namespace core = nexum::core;

constexpr double kApproximateNormalRadians = kApproximateNormalDegrees * std::numbers::pi / 180.0;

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
    const std::optional<animation::ClipKey> reference = animation::ReferenceKey(model.clips);
    if (!reference) {
        // Every bone is the identity, and nothing turns.
        return changed;
    }
    const animation::Skeleton skeleton(model.bones);
    std::vector<core::DMat4> pose(model.bones.size());
    animation::PoseOfKey(skeleton, model.clips[reference->clip], reference->key, pose);
    std::vector<core::DMat4> undoReference;
    undoReference.reserve(pairs.size());
    for (const BonePair& pair : pairs) {
        undoReference.push_back(core::Inverse(TurnBetween(pose, pair)));
    }
    for (const assets::ModelClip& clip : model.clips) {
        for (std::size_t key = 0; key < clip.keyCount; ++key) {
            animation::PoseOfKey(skeleton, clip, key, pose);
            MarkChangedPairs(pose, pairs, undoReference, changed);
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
    return Counted(corners, "corner has", "corners have") +
           " an approximate normal: the turn between the bone of the vertex and the bone of the normal "
           "changes "
           "more than 0.1 degrees from the first key, and a format with one bone per vertex, such as glTF, "
           "gets the normal exact only there";
}

} // namespace muimport::output
