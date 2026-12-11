#pragma once

// The glTF of a model of the engine (CA-13 of slice 3): a .glb, glTF 2.0 in a single file, with the bones,
// the meshes, the clips of animation and the textures, for a person to check the model in a program such as
// Blender. The rules are those of the plan of slice 3 ("O glTF"):
// - the axes of the knowledge center: (x, y, z) becomes (x, z, -y), and the quaternion (x, y, z, w) becomes
//   (x, z, -y, w). It is a turn of -90 degrees around X, from Z up to Y up, which does not mirror the model
//   and keeps the front of the triangles. It applies to the vertices, the normals, the bones and the keys;
//   the scale does not change;
// - the reference pose is the first key of the first clip with keys (Nexum/Animation/KeyPose.hpp), or the
//   identity without keys. The vertices go to the space of the model in that pose, and the inverse bind
//   matrix of each bone is the inverse of the bone in it, so the model also shows whole in a program that
//   ignores the skeleton;
// - each normal goes to the space of the model turned by the rotation of its own bone in the reference pose,
//   and then follows the bone of its vertex, the only one a vertex of glTF has: it is exact at the reference
//   key (CountApproximateNormals). The normals are normalized here, and a normal of length 0 becomes (0, 1,
//   0);
// - the bones become the nodes with the same indices, under a root node of their own; an empty bone is a node
//   at the identity, with no keys. The mesh node holds one primitive for each mesh, in the order of the
//   meshes;
// - each clip with keys becomes an animation, with a channel of translation and one of rotation for each bone
//   that is not empty, at 10 keys per second, a speed only to check the model. When the dot product of two
//   quaternions in a row is negative, the second changes its sign, so the turn goes the short way;
// - the materials take the name of their texture. The images are PNG inside the file, which repeat and use
//   the NEAREST filter. A texture with an alpha channel shows both sides of its triangles and cuts the
//   pixels below the alpha 0.25, with holes or without (decision 8 of the spec of slice 4): glTF cannot cut
//   and blend at once, and the cut is the closest to the game. A texture without an alpha channel is opaque.
//   Without a texture, the material goes without an image.
//
// This part knows nothing of MU: which meshes stay out and which texture each material shows come from the
// caller. The same model and the same options always give the same bytes.

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::output {

// The time between two keys of the animations of the glTF, in seconds: 10 keys per second. It only serves to
// check the model; the speed of each clip is data of the game (ADR 0037).
inline constexpr double kGltfSecondsPerKey = 0.1;

// The alpha below which a material whose texture has an alpha channel cuts the pixel, from 0 to 1.
inline constexpr float kGltfCutoutAlpha = 0.25F;

struct GltfOptions {
    // The name of the model, for the root node of the bones, for the mesh and its node, and for the scene.
    std::string name;
    // For each mesh of the model, whether it stays out of the glTF.
    std::vector<bool> leftOut;
    // The textures that the materials show, each once.
    std::vector<nexum::assets::Texture> textures;
    // For each material of the model, the texture it shows, or none.
    std::vector<std::optional<std::size_t>> textureOfMaterial;
};

struct GltfFile {
    // The .glb.
    std::vector<std::byte> bytes;
    // How many primitives, animations and images it has.
    std::size_t meshes = 0;
    std::size_t animations = 0;
    std::size_t images = 0;
    // How many corners of the meshes in the glTF have an approximate normal (CountApproximateNormals).
    std::size_t approximateNormals = 0;
    // How many vertices of the meshes in the glTF have a normal of length 0, written as (0, 1, 0).
    std::size_t zeroNormals = 0;
};

// The meshes that go into the glTF: those that do not stay out and have triangles, in the order of the
// meshes. A mesh without triangles has nothing to show, and a primitive of glTF needs at least one vertex.
[[nodiscard]] std::vector<std::size_t> MeshesInGltf(const nexum::assets::Model& model,
                                                    const std::vector<bool>& leftOut);

// The materials of the meshes that go into the glTF, in the order of the materials, each once.
[[nodiscard]] std::vector<std::size_t> MaterialsInGltf(const nexum::assets::Model& model,
                                                       const std::vector<bool>& leftOut);

// The .glb of the model. The model passes the rules of nexum::assets::WriteModel; `leftOut` has one value for
// each mesh, and `textureOfMaterial` one for each material, each a position in `textures`. Refuses, with the
// reason, a texture that cannot become a PNG, a file that would be larger than the 4 GiB of a .glb, and a
// position of a vertex or an inverse bind matrix of the reference pose that does not fit a float: the keys
// are finite floats, but their sum along the bones can pass the largest float, and glTF asks for finite
// numbers.
[[nodiscard]] nexum::core::Result<GltfFile> ExportGltf(const nexum::assets::Model& model,
                                                       const GltfOptions& options);

} // namespace muimport::output
