#pragma once

// Whether a part fits a skeleton. A part is a model whose meshes are drawn with the pose of the skeleton of
// another model, each vertex with the matrix of the bone of the same index; the part lends only its meshes,
// and its bones only say what each vertex expects of the bone that it names. Any game that builds a body from
// parts checks each one here before drawing it.

#include <span>
#include <string_view>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::animation {

// Each bone that the position or the normal of a vertex of the part uses is in the skeleton, at the same
// index and with the same name, and its parents have, up to a root, the same names in the part and in the
// skeleton, even at other indices. The bones that no vertex uses are not compared, and neither is whether a
// bone is empty. Refuses the first vertex, in the order of the meshes and of their vertices, whose position
// bone, or then normal bone, does not fit, with the part, the vertex, the bone and the reason. The part and
// the bones of the skeleton pass the rules of nexum::assets::WriteModel.
[[nodiscard]] core::Result<void> CheckPartFits(std::string_view partName, const assets::Model& part,
                                               std::span<const assets::ModelBone> skeleton);

} // namespace nexum::animation
