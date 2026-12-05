#pragma once

// The reading of the body of a model file of the original game (.bmd), as the knowledge center describes it
// (docs/specs/formatos/modelos-bmd.md, "Estrutura", "Leitura passo a passo" and "Cuidados com os arquivos
// reais"): the meshes, the actions and the bones, checked, without converting anything. The opening of the
// file gives the body in clear text (ModelFile.hpp).
//
// The body, in little-endian, from its first byte:
// - the header, 38 bytes: the name (a text of 32 bytes) and the mesh, bone and action counts (2 bytes each,
//   signed);
// - each mesh: the vertex, normal, UV and triangle counts and the texture index (2 bytes each, signed); the
//   vertices, 16 bytes each (the bone, 2 bytes of padding and the position); the normals, 20 bytes each (the
//   bone, 2 bytes of padding, the normal and 4 bytes the game does not use); the UVs, 8 bytes each (U and V);
//   the triangles, 64 bytes each (the corner count, 1 byte of padding, 4 indices of vertices, 4 of normals
//   and 4 of UVs, of which only the first 3 count, and 38 bytes the game does not use); and the name of the
//   texture (a text of 32 bytes);
// - each action: the key count (2 bytes, signed) and the lock of the root (1 byte). When the root is locked
// and
//   the action has keys, a position of the root follows for each key (3 floats): the animation does not need
//   them, and the reading skips them;
// - each bone: a first byte that, when it is not 0, makes the bone empty and ends it. Otherwise, the name (a
// text
//   of 32 bytes), the parent (2 bytes, signed; -1 for a root) and, for each action with keys, its positions
//   and then its rotations, 3 floats per key, the rotations as Euler angles in radians.
//
// A text of 32 bytes is kept up to its first zero, or whole when it has none. The floats are 32 bits.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"

namespace muimport::formats {

// The limits of the original game, which the Nexum keeps (docs/specs/formatos/modelos-bmd.md, "Corpo:
// cabeçalho" and "Cada malha"). The real models reach 15 meshes and 183 bones.
inline constexpr std::size_t kMostSourceMeshes = 50;
inline constexpr std::size_t kMostSourceBones = 200;
inline constexpr std::size_t kMostSourceVerticesPerMesh = 15'000;

// A position in the space of its bone, which is always one of the bones of the model.
struct SourceVertex {
    std::int16_t bone = 0;
    nexum::core::Vec3 position{};

    friend bool operator==(const SourceVertex&, const SourceVertex&) = default;
};

// A normal in the space of its own bone, which may differ from the bone of the vertex, and is always one of
// the bones of the model.
struct SourceNormal {
    std::int16_t bone = 0;
    nexum::core::Vec3 normal{};

    friend bool operator==(const SourceNormal&, const SourceNormal&) = default;
};

// The three corners, in the order of the file: each one gives a vertex, a normal and a UV of its mesh, all of
// them inside the lists of the mesh.
struct SourceTriangle {
    std::array<std::int16_t, 3> vertices{};
    std::array<std::int16_t, 3> normals{};
    std::array<std::int16_t, 3> uvs{};

    friend bool operator==(const SourceTriangle&, const SourceTriangle&) = default;
};

struct SourceMesh {
    std::vector<SourceVertex> vertices;
    std::vector<SourceNormal> normals;
    // U and V as the file gives them, even outside 0 to 1.
    std::vector<nexum::core::Vec2> uvs;
    // May be empty: the mesh stays in the list, so the meshes after it keep their indices.
    std::vector<SourceTriangle> triangles;
    // The index of a mesh of the model: in every real model, the mesh's own.
    std::int16_t texture = 0;
    // The name of the texture, which may carry codes in its letters, with its bytes as the file gives them.
    std::string textureName;
    // The triangles with a repeated vertex and a bone the model does not have, which the reading discarded.
    std::size_t discardedTriangles = 0;

    friend bool operator==(const SourceMesh&, const SourceMesh&) = default;
};

// An action of animation. The keys have no time: the speed and the end are not in the file.
struct SourceAction {
    std::uint16_t keyCount = 0;
    // The root keeps its X and Y while the action plays.
    bool lockRoot = false;
    // Where the keys of this action start in the keys of each bone: the sum of the key counts before it.
    std::size_t firstKey = 0;

    friend bool operator==(const SourceAction&, const SourceAction&) = default;
};

struct SourceBone {
    // An empty bone only keeps its index: it has no name, no parent and no keys, and stands at the identity.
    // No vertex or normal of a real model uses one.
    bool empty = false;
    std::string name;
    // -1 for a root; otherwise another bone of the model, empty or not, which may come after this one. The
    // parents never make a cycle.
    std::int16_t parent = -1;
    // The keys of every action, one after the other: the key k of the action a is at a.firstKey + k. Empty in
    // an empty bone. The rotations are Euler angles in radians.
    std::vector<nexum::core::Vec3> positions;
    std::vector<nexum::core::Vec3> rotations;

    friend bool operator==(const SourceBone&, const SourceBone&) = default;
};

struct SourceModel {
    std::string name;
    std::vector<SourceMesh> meshes;
    std::vector<SourceAction> actions;
    std::vector<SourceBone> bones;
    // The bytes after the last bone.
    std::size_t trailingBytes = 0;
    // What the reading noticed but did not refuse, in the order it came.
    std::vector<std::string> warnings;

    friend bool operator==(const SourceModel&, const SourceModel&) = default;
};

// Reads and checks the body, in the order of the file, and gives the first reason it found. Every count is
// checked before any memory is reserved for it: it is never negative, it stays inside the limits of the
// original game, and its items fit in the bytes that are left. Refuses, besides: a body cut anywhere; a
// triangle that does not have 3 corners, or whose corners give a vertex, a normal or a UV that the mesh does
// not have; a texture index that is not one of the meshes; a parent that is neither -1 nor another bone of
// the model, or parents that make a cycle; a vertex, a normal or a UV with a float that is infinite or not a
// number (the positions of the root and the 38 bytes of each triangle are not used, so not checked); and a
// triangle without a repeated vertex that uses a bone the model does not have.
//
// Accepts, with a warning: a texture index of another mesh; a triangle with a repeated vertex and a bone the
// model does not have, which is discarded, and then the vertices and normals with such a bone, which no
// triangle uses any more and are removed; a parent after its child; bytes after the last bone; a float of a
// key that is infinite or not a number, which takes the value of the key before it in the same action (in key
// 0, of the first next key where it is finite, or 0); and a float of a key above 1000000 or below -1000000,
// which is kept as it is. The warnings about the floats of the keys are listed one by one only up to 100 for
// each model, and the others are counted in one more warning, after them. Accepts without a warning: several
// roots, empty bones and empty parents, meshes without triangles and names that fill their 32 bytes.
//
// Each reason starts with "in the body, ", and its places count from the first byte of the body, not of the
// file.
[[nodiscard]] nexum::core::Result<SourceModel> ReadModelBody(std::span<const std::byte> body);

} // namespace muimport::formats
