#pragma once

// The pose of one key of a model of the engine (Nexum/Assets/Model.hpp): where each bone is, in the space of
// the model, at that key, and where it takes the vertices and the normals. The rules come from the knowledge
// center (docs/specs/formatos/modelos-bmd.md, "Pose dos ossos" and "Osso da normal"):
// - the local matrix of a bone is T × R: the bone turns by the rotation of its key and then moves by its
//   position, so its own rotation does not turn its position, and the rotation of its parent does;
// - the matrix of a bone in the space of the model is parent × local, and that of a root is its local matrix.
//   An empty bone is the identity, also as the parent of another;
// - a vertex is taken by the whole matrix of its bone, and a normal only by the rotation of the bone of the
//   normal, which may differ from that of the vertex. Nothing is normalized.
//
// It is the exact pose of one key, without blending, the lock of the root, the height of the body or the turn
// of the head. The rotation of a key is the quaternion that the model keeps, and the calculations use double.
// A parent that comes after its child in the list of bones is placed first, as in the tree (the plan of slice
// 3, "O glTF"); the reading of the original file has already warned about it.
//
// The pose lives in the importer for now, and moves to Engine/Animation when that module is born (TD-0043).

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace muimport::output {

// One key of one clip.
struct ClipKey {
    std::size_t clip = 0;
    std::size_t key = 0;

    friend bool operator==(const ClipKey&, const ClipKey&) = default;
};

// The limit of the knowledge center for a normal that the bone of its vertex turns only approximately, in
// degrees ("Osso da normal").
inline constexpr double kApproximateNormalDegrees = 0.1;

// The matrix of each bone in the space of the model at `at`, in the order of the bones. The model passes the
// rules of nexum::assets::WriteModel, and `at` is a key of one of its clips.
[[nodiscard]] std::vector<nexum::core::DMat4> PoseOfKey(const nexum::assets::Model& model, ClipKey at);

// The key that the glTF and the approximate normals compare with: the first key of the first clip with keys.
// The knowledge center compares with action 0, key 0; when action 0 has no keys, the Nexum takes the first
// action that has some (the plan of slice 3). None when no clip has keys.
[[nodiscard]] std::optional<ClipKey> ReferenceKey(const nexum::assets::Model& model);

// The pose of the reference key, or every bone at the identity when no clip has keys.
[[nodiscard]] std::vector<nexum::core::DMat4> ReferencePose(const nexum::assets::Model& model);

// Where the pose takes the position of the vertex, in the space of the model.
[[nodiscard]] nexum::core::DVec3 PlacedPosition(std::span<const nexum::core::DMat4> pose,
                                                const nexum::assets::ModelVertex& vertex);

// Where the pose turns the normal of the vertex, in the space of the model: by the rotation of the bone of
// the normal, without its translation.
[[nodiscard]] nexum::core::DVec3 PlacedNormal(std::span<const nexum::core::DMat4> pose,
                                              const nexum::assets::ModelVertex& vertex);

// For each mesh, in order, how many corners of its triangles have a normal that the bone of their vertex
// turns only approximately. A format with one bone per vertex, such as glTF, writes the normal for the bone
// of the vertex at the reference key, where it is exact; it stays exact in another key only while the turn
// between the two bones stays the same. A corner counts when that turn, at some key of some clip, differs
// from the turn at the reference key by more than kApproximateNormalDegrees. A corner whose two bones are the
// same, or a model without keys, counts none.
[[nodiscard]] std::vector<std::size_t> CountApproximateNormals(const nexum::assets::Model& model);

// The warning that the import and the export give for `corners` corners with an approximate normal, or none
// for 0.
[[nodiscard]] std::optional<std::string> ApproximateNormalWarning(std::size_t corners);

} // namespace muimport::output
