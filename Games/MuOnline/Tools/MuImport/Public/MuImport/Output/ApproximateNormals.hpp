#pragma once

// The normals that a format with one bone per vertex, such as glTF, gets only approximately. A vertex of the
// model of the engine keeps its position in one bone and its normal in another, which may differ (the
// knowledge center, docs/specs/formatos/modelos-bmd.md, "Osso da normal"). The glTF writes the normal for the
// bone of the vertex at the reference key, where it is exact, and it stays exact in another key only while
// the turn between the two bones stays the same. The poses come from Engine/Animation
// (Nexum/Animation/KeyPose.hpp).

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Nexum/Assets/Model.hpp"

namespace muimport::output {

// The limit of the knowledge center for a normal that the bone of its vertex turns only approximately, in
// degrees ("Osso da normal").
inline constexpr double kApproximateNormalDegrees = 0.1;

// For each mesh, in order, how many corners of its triangles have a normal that the bone of their vertex
// turns only approximately. A corner counts when the turn between its two bones, at some key of some clip,
// differs from the turn at the reference key by more than kApproximateNormalDegrees. A corner whose two bones
// are the same, or a model without keys, counts none. The model passes the rules of
// nexum::assets::WriteModel.
[[nodiscard]] std::vector<std::size_t> CountApproximateNormals(const nexum::assets::Model& model);

// The warning that the import and the export give for `corners` corners with an approximate normal, or none
// for 0.
[[nodiscard]] std::optional<std::string> ApproximateNormalWarning(std::size_t corners);

} // namespace muimport::output
