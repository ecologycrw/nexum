#pragma once

// What the data of a monster decide of its drawing (the plan of slice 6, "O desenho com os dados"): the mesh
// of its monster model left out of the drawing, the mesh that glows and the strength of the glow, from the
// data of the characters (CharactersData.hpp). The drawing itself, the state of each mesh and the light of
// the look level, is in Mu/Assets/MeshDrawing.hpp, which takes these numbers from whoever draws the monster.
//
// The rules come from the knowledge center, base c405ae907: its spec of the JSON files of the models
// ("Monstros por número", the fields of the hidden mesh and of the glow mesh), its spec of the animations
// (section 8.4, the meshes of the monsters) and its spec of the light and materials (section 6.1: a monster
// without the light of a glow keeps the strength 1).

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"

namespace mu::characters {

// The meshes of the monster model of `monster` that its data leave out of the drawing and make glow, as
// mu::assets::StateOfMesh takes them; none for a monster with the body of a character, whose data have
// neither.
[[nodiscard]] assets::MeshesOfData MeshesOfMonster(const Monster& monster) noexcept;

// The strength of the glow of `monster`: the one of its data, or 1 without a glow mesh (section 6.1).
[[nodiscard]] float GlowStrengthOfMonster(const Monster& monster) noexcept;

} // namespace mu::characters
