#pragma once

// The marks of a material, read from the name of its texture as the knowledge center describes it
// (docs/specs/formatos/texturas-ozj-ozt.md, "Texture Script" and, for the prefix hid only, "Achar o
// arquivo"). The bits are the ones of Mu/Assets/MaterialTags.hpp.

#include <cstdint>
#include <string_view>

namespace muimport::convert {

// The exact name of texture that may glow, as R does, without the letter.
inline constexpr std::string_view kGlowingTextureName = "mu_rgb_lights.jpg";

// Gives the marks that the name asks for, from two readings of the same name:
// - the letters: after the first "_", up to 4 characters, stopping before a ".", read from left to right.
//   R, H, S and N take one character each, DC and DT two; anything else, a lower case letter included,
//   cancels every mark of the letters. Besides, the exact name mu_rgb_lights.jpg may glow, as R does;
// - the prefix hid, in lower case: the mesh stays hidden.
//
// The name is read with its bytes as the model file gives them, before any of them becomes %XX
// (NameEscaping.hpp).
[[nodiscard]] std::uint32_t ReadMaterialTags(std::string_view textureName) noexcept;

} // namespace muimport::convert
