#pragma once

// The conversion of a model of the original game, as the reading gives it (SourceModel.hpp), to the model of
// the engine (Nexum/Assets/Model.hpp), as the spec of slice 3 asks (CA-07). The rotations follow the
// knowledge center (docs/specs/formatos/modelos-bmd.md, "Eixos e rotações" and "Pose dos ossos"):
// - each bone keeps its index, its parent and whether it is empty, with its name as the cache keeps names
//   (NameEscaping.hpp);
// - each action becomes a clip, in the same order, with the lock of the root and the key count, even when it
//   has no keys. Each key of a bone that is not empty keeps its position, its rotation as a quaternion turned
//   Rz × Ry × Rx from the Euler angles, and the Euler angles themselves, which the game needs to turn the
//   head before it makes the quaternion (ADR 0038). The positions of the root that the file carries for a
//   locked action are not keys: the reading skipped them;
// - each mesh gives a material, in the order of the meshes: the marks that the name of its texture asks for
//   (MaterialTagReading.hpp), read before the name changes, and the name as the cache keeps it. A mesh uses
//   the material of its texture index, which is always a mesh of the model, and in every real model its own;
// - each mesh keeps its triangles, with the corners in the order 0, 1, 2. Each combination of a vertex, a
//   normal and a UV that a corner gives becomes one vertex of the engine, in the order the corners first give
//   it, with the bone of the position, the bone of the normal, and U and V unchanged. The positions and the
//   normals stay in the space of their own bones. What no corner gives is left out, and a mesh without
//   triangles stays in the list, without vertices.
//
// The calculations use double, and are rounded to float only when they are kept.

#include <cstdint>
#include <string>
#include <vector>

#include "MuImport/Formats/Model/SourceModel.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace muimport::convert {

// Grows when the same model file starts to give another model of the engine.
inline constexpr std::uint32_t kModelConversionVersion = 1;

struct ConvertedModel {
    nexum::assets::Model model;
    // What the conversion noticed, in the order it came: each name that the cache keeps written another way,
    // with its place.
    std::vector<std::string> warnings;
};

// Converts a model that ReadModelBody gave, and takes for granted what that reading checked: every count
// within the limits of the original game, every index inside its list, every bone of a vertex or a normal one
// of the model, the parents without a cycle, and every float that is kept finite. `source` is the SHA-256 of
// the whole model file. The model it gives passes the rules of nexum::assets::WriteModel.
[[nodiscard]] ConvertedModel ConvertModel(const formats::SourceModel& model,
                                          const nexum::core::Sha256Digest& source);

} // namespace muimport::convert
