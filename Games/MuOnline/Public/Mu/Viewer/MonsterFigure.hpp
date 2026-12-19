#pragma once

// The figure of a monster in the model viewer, only in the development build (the plan of slice 6, "O arquivo
// de dados", "O desenho com os dados" and "A peça sobre o esqueleto"), from the data of the characters
// (Mu/Characters/CharactersData.hpp):
// - a monster with a monster model is the model alone, with its textures in the folder that its data give,
//   and drawn with what its data decide of its meshes (Mu/Characters/MonsterDrawing.hpp): its hidden mesh is
//   left out, and its glow mesh glows;
// - a monster with the body of a character, as the Skeleton, is the model of the player, whose skeleton and
//   clips give the pose, and then the parts of its body, drawn with that pose as the parts of a character are
//   (CharacterFigure.hpp), with their textures in the folder of the body;
// - either way, it is lit by the floor of the viewer plus the light of its look level, and its glow has the
//   strength of its data (mu::assets::ViewerMonsterLighting).
// The rules come from the specs of the knowledge center, base c405ae907: its spec of the animations (sections
// 8.2, 8.4 and 8.5: the model of each monster and its meshes, and the body of the Skeleton over the pose of
// the player), its spec of the light and materials (sections 3 and 6.1) and its spec of the textures ("Pastas
// por família de modelo"); the numbers, from the data.

#include <cstddef>

#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::viewer {

// A monster to open: its figure, and what its data decide of its drawing.
struct MonsterFigureRequest {
    // A figure of the kind Monster, named by the monster.
    FigureRequest figure;
    // Whether it is the body of a character: the first model, the model of the player, gives the skeleton,
    // the clips and the pose, and the meshes of the others, the parts of the body, are drawn with it.
    // Otherwise, the figure is the monster model alone, which draws its own meshes with its own pose.
    bool body = false;
    // The meshes of the monster model that its data leave out of the drawing and make glow; none in a body.
    assets::MeshesOfData meshes;
    // The light of its body, the floor of the viewer plus the light of its look level, and the strength of
    // its glow, with the alpha of a whole object and the light of the object on.
    assets::ModelLighting lighting;
};

// The monster `monster` of `data`, by its place in the data: its figure, with its models in the order they
// load, each with the folder of its textures (mu::assets::TextureFolderPathOf), and what its data decide of
// its drawing. Refuses, with the reason, a monster that the data do not have, a monster model that the data
// do not have, a look level without a known light and a folder that does not make a path of the cache; the
// reader of the data refuses the last three already.
[[nodiscard]] nexum::core::Result<MonsterFigureRequest> MonsterFigure(const characters::CharactersData& data,
                                                                      std::size_t monster);

} // namespace mu::viewer
