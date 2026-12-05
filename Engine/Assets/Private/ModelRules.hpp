#pragma once

// The rules of a model that the writing and the reading share (Nexum/Assets/Model.hpp): what WriteModel
// refuses is exactly what ParseModel refuses after the layout, with the same reason.

#include <cstddef>
#include <string>
#include <string_view>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::assets {

// Gives the first rule the model breaks, in the order of the file: the bones, the clips, the materials and
// the meshes.
[[nodiscard]] core::Result<void> CheckModel(const Model& model);

// "the model has 1025 bones, more than 1024", with "the model" as the owner. The reading also checks the bone
// count before it asks memory for the bones.
[[nodiscard]] core::Error TooMany(std::string_view owner, std::size_t count, std::string_view items,
                                  std::size_t most);

// "1 bone", "3 bones"; "1 vertex", "3 vertices".
[[nodiscard]] std::string Counted(std::size_t count, std::string_view one, std::string_view many);

} // namespace nexum::assets
