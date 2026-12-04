#pragma once

// The checks that the reading of the body makes at its end, after the bones, as the knowledge center
// describes them (docs/specs/formatos/modelos-bmd.md, "Leitura passo a passo" and "Cuidados com os arquivos
// reais"): the hierarchy of the bones and then the triangles of each mesh.

#include <cstddef>
#include <string>
#include <string_view>

#include "MuImport/Formats/Model/SourceModel.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// "mesh 0".
[[nodiscard]] std::string Numbered(std::string_view item, std::size_t index);

// "1 vertex", "2 vertices".
[[nodiscard]] std::string Counted(std::size_t count, std::string_view one, std::string_view many);

// Refuses parents that make a cycle, and warns about each parent that comes after its child. The parents were
// checked by the reading: each one is -1 or another bone of the model.
[[nodiscard]] nexum::core::Result<void> CheckHierarchy(SourceModel& model);

// For each mesh, in order: refuses a corner that gives a vertex, a normal or a UV the mesh does not have, and
// a triangle without a repeated vertex that uses a bone the model does not have; discards, with a warning,
// the triangles with a repeated vertex that use such a bone; and then removes, with a warning, the vertices
// and normals with such a bone, which no triangle uses any more, and gives the triangles their new indices.
[[nodiscard]] nexum::core::Result<void> CheckTriangles(SourceModel& model);

} // namespace muimport::formats
