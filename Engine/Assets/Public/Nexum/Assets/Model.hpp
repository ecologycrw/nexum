#pragma once

// The model of the engine (.nxmodel), version 1 (ADR 0044 and the plan of slice 3, "O modelo (.nxmodel),
// versão 1"): the skeleton, the clips of animation, the materials and the meshes of a converted model, in a
// binary file of the engine's own. A model has a single way to be written, so reading a valid file and
// writing it again gives the same bytes. The reading checks the whole model before giving it and refuses each
// invalid case with the exact reason (INV-12).
//
// The layout, all in little-endian. A short text is a byte with its size, from 0 to 255, and then the bytes:
// UTF-8 without control characters. Every float is finite, and every reserved bit and field is 0.
// - The header, 52 bytes: the mark "NXMODEL" and the byte 1A; the format version (2); a reserved field (2);
// the
//   conversion version (4); the SHA-256 of the source (32); and the block count (4), always 4.
// - The blocks, in the order SKEL, CLIP, MATL and MESH: the type (4 ASCII letters), the size of the content
// (4)
//   and the content, which ends exactly there.
// - SKEL: the bone count (2, up to 1,024). For each bone: the options (1; bit 0, the bone is empty), the
// parent
//   (2, signed; -1 for a root) and the name (short text).
// - CLIP: the clip count (2). For each clip: the options (1; bit 0, the root keeps its X and Y), the key
// count N
//   (2) and then, for each bone that is not empty, in the order of the bones, N positions (3 floats), N
//   rotations (quaternions x, y, z and w) and N Euler angles (x, y and z, in radians).
// - MATL: the material count (2). For each material: the tags (4) and the name of the texture (short text).
// - MESH: the mesh count (2). For each mesh: the material (2), the vertex count (4) and the index count (4);
//   then its vertices, 36 bytes each (the position and the normal, 3 floats each; U and V; the bone of the
//   position (2) and the bone of the normal (2)); and then its indices, 4 bytes each.

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <vector>

#include "Nexum/Assets/Origin.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace nexum::assets {

// The version of the format that this Nexum writes and reads. It grows when the layout of the file changes.
inline constexpr std::uint16_t kModelFormatVersion = 1;
// The bytes of the header, which give the origin of the model.
inline constexpr std::size_t kModelHeaderSize = 52;
// The most bones a model may have.
inline constexpr std::size_t kMostModelBones = 1024;

struct ModelBone {
    std::string name;
    // The parent bone, or -1 for a root. A parent may come after its child; the parents never make a cycle.
    std::int16_t parent = -1;
    // An empty bone only keeps the numbering of the bones: it is always a root and has no keys.
    bool empty = false;

    friend bool operator==(const ModelBone&, const ModelBone&) = default;
};

// A clip of animation: `keyCount` keys for each bone that is not empty. The keys have no time; how fast a
// clip plays and how it ends are data of the game (ADR 0037).
struct ModelClip {
    // The root keeps its X and Y while the clip plays. The engine only keeps the option.
    bool lockRootXY = false;
    std::uint16_t keyCount = 0;
    // The keys of the bones that are not empty, one after the other in the order of the bones: the key k of
    // the t-th bone that is not empty is at t × keyCount + k. Each key keeps the rotation twice, as a
    // quaternion and as Euler angles turned Rz × Ry × Rx (ADR 0038).
    std::vector<core::Vec3> positions;
    std::vector<core::Quat> rotations;
    std::vector<core::Vec3> eulerAngles;

    friend bool operator==(const ModelClip&, const ModelClip&) = default;
};

struct ModelMaterial {
    // The name of the texture, as the source gives it.
    std::string texture;
    // 32 bits that the engine only keeps: what each one means is up to the game.
    std::uint32_t tags = 0;

    friend bool operator==(const ModelMaterial&, const ModelMaterial&) = default;
};

// The position is in the space of its bone, and the normal in the space of its own bone, which may differ.
struct ModelVertex {
    core::Vec3 position;
    core::Vec3 normal;
    core::Vec2 uv;
    std::uint16_t positionBone = 0;
    std::uint16_t normalBone = 0;

    friend bool operator==(const ModelVertex&, const ModelVertex&) = default;
};

struct ModelMesh {
    std::uint16_t material = 0;
    std::vector<ModelVertex> vertices;
    // Three for each triangle, in the order of its corners.
    std::vector<std::uint32_t> indices;

    friend bool operator==(const ModelMesh&, const ModelMesh&) = default;
};

struct Model {
    // Grows when the same source starts to give another result.
    std::uint32_t conversionVersion = 0;
    // Of the whole source file.
    core::Sha256Digest source;
    std::vector<ModelBone> bones;
    std::vector<ModelClip> clips;
    std::vector<ModelMaterial> materials;
    std::vector<ModelMesh> meshes;

    friend bool operator==(const Model&, const Model&) = default;
};

// How many bones are not empty: each clip has keys for these.
[[nodiscard]] std::size_t AnimatedBoneCount(const Model& model) noexcept;

// The bytes of the file. Refuses, with the reason, a model that breaks a rule of the format: a count or a
// text larger than its field, a text that is not UTF-8 or has a control character, a float that is not
// finite, a parent that is neither -1 nor one of the bones, an empty bone with a parent, a cycle of parents,
// a clip whose keys do not match the bones that are not empty, and a mesh with a material, a bone or an index
// that does not exist, or with an index count that is not a multiple of 3.
[[nodiscard]] core::Result<std::vector<std::byte>> WriteModel(const Model& model);

// Checks the whole file, in this order: the mark, the versions, the reserved field and the block count; each
// block in its place, whole, and with exactly its content, each count against the bytes that are left before
// any memory is asked for it; the bytes left over at the end; and then the rules of WriteModel. Gives the
// first reason it found.
[[nodiscard]] core::Result<Model> ParseModel(std::span<const std::byte> bytes);

// The origin of the model, from the start of its file: its first kModelHeaderSize bytes, or more. Checks the
// header as ParseModel does, and nothing after it. Gives the first reason it found.
[[nodiscard]] core::Result<Origin> ParseModelOrigin(std::span<const std::byte> start);

} // namespace nexum::assets
