#pragma once

// The figure of a character in the model viewer, only in the development build (the plan of slice 6, "A peça
// sobre o esqueleto" and "O arquivo de dados"): the model of the player, whose skeleton and clips give the
// pose, and the 5 parts of a form, whose meshes are drawn with that pose, each vertex with the matrix of the
// bone of the same index; the clips, the keys and the bones of the parts are not used. The rule comes from
// the spec of the animations of the knowledge center, base c405ae907, section 9; the models of each form,
// from the data of the characters (Mu/Characters/CharactersData.hpp), with their textures in the folder of
// the player that the data give (its spec of the textures, "Pastas por família de modelo").

#include <array>
#include <cstddef>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::viewer {

// The order in which the original draws the parts of a body (section 9): the boots, the gloves, the pants,
// the armor and the head. A character loads its parts in this order, after the model of the player, and the
// viewer draws them in it.
inline constexpr std::array<characters::BodyPart, characters::kBodyPartCount> kPartDrawingOrder{
    characters::BodyPart::Boots, characters::BodyPart::Gloves, characters::BodyPart::Pants,
    characters::BodyPart::Armor, characters::BodyPart::Head};

// The figure of the form `form` of the class `characterClass` of `data`, by their places in the data: a
// character named by its form, with the model of the player and then the 5 parts of the form in
// kPartDrawingOrder, each with its textures looked for in the folder of the player (TextureFolderPathOf).
// Refuses, with the reason, a class or a form that the data do not have, and a folder of the player that does
// not make a path of the cache.
[[nodiscard]] nexum::core::Result<FigureRequest>
CharacterFigure(const characters::CharactersData& data, std::size_t characterClass, std::size_t form);

} // namespace mu::viewer
