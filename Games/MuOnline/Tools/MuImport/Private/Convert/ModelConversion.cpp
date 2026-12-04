#include "MuImport/Convert/ModelConversion.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "MuImport/Convert/ConversionVersion.hpp"
#include "MuImport/Convert/MaterialTagReading.hpp"
#include "MuImport/Convert/NameEscaping.hpp"
#include "Nexum/Core/Math.hpp"

namespace muimport::convert {

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;

constexpr std::size_t kCornersOfATriangle = 3;

// "bone 2".
[[nodiscard]] std::string Numbered(std::string_view item, std::size_t index) {
    return std::string(item) + " " + std::to_string(index);
}

// An index that the reading checked, so it is never negative.
[[nodiscard]] std::size_t IndexOf(std::int16_t checked) noexcept {
    return static_cast<std::size_t>(checked);
}

[[nodiscard]] std::uint16_t Unsigned(std::int16_t checked) noexcept {
    return static_cast<std::uint16_t>(checked);
}

// The name as the cache keeps it, with a warning when it had to be written another way.
[[nodiscard]] std::string KeptName(std::string_view name, const std::string& place,
                                   std::vector<std::string>& warnings) {
    std::string kept = EscapeName(name);
    if (kept != name) {
        warnings.push_back(place + " is kept as \"" + kept +
                           "\", with each byte outside printable ASCII and each % written as %XX");
    }
    return kept;
}

// The bones.

[[nodiscard]] std::vector<assets::ModelBone> ConvertBones(const std::vector<formats::SourceBone>& bones,
                                                          std::vector<std::string>& warnings) {
    std::vector<assets::ModelBone> converted(bones.size());
    for (std::size_t index = 0; index < bones.size(); ++index) {
        converted[index].name =
            KeptName(bones[index].name, "the name of " + Numbered("bone", index), warnings);
        converted[index].parent = bones[index].parent;
        converted[index].empty = bones[index].empty;
    }
    return converted;
}

// The clips.

// The rotation of the Euler angles, turned Rz × Ry × Rx in double and rounded to float once.
[[nodiscard]] core::Quat RotationOf(const core::Vec3& eulerAngles) noexcept {
    return core::Quat{core::RotationFromEuler(core::DVec3{eulerAngles})};
}

// The keys of the action, for each bone that is not empty, in the order of the bones: the key k of the t-th
// such bone lands at t × keyCount + k, where the model of the engine looks for it.
[[nodiscard]] assets::ModelClip ConvertAction(const formats::SourceAction& action,
                                              const std::vector<formats::SourceBone>& bones,
                                              std::size_t animatedBones) {
    assets::ModelClip clip;
    clip.lockRootXY = action.lockRoot;
    clip.keyCount = action.keyCount;
    const std::size_t keys = animatedBones * std::size_t{action.keyCount};
    clip.positions.reserve(keys);
    clip.rotations.reserve(keys);
    clip.eulerAngles.reserve(keys);
    const std::size_t end = action.firstKey + action.keyCount;
    for (const formats::SourceBone& bone : bones) {
        if (bone.empty) {
            continue;
        }
        for (std::size_t key = action.firstKey; key < end; ++key) {
            clip.positions.push_back(bone.positions[key]);
            clip.rotations.push_back(RotationOf(bone.rotations[key]));
            clip.eulerAngles.push_back(bone.rotations[key]);
        }
    }
    return clip;
}

[[nodiscard]] std::vector<assets::ModelClip> ConvertActions(const formats::SourceModel& model) {
    std::size_t animatedBones = 0;
    for (const formats::SourceBone& bone : model.bones) {
        animatedBones += bone.empty ? 0 : 1;
    }
    std::vector<assets::ModelClip> clips;
    clips.reserve(model.actions.size());
    for (const formats::SourceAction& action : model.actions) {
        clips.push_back(ConvertAction(action, model.bones, animatedBones));
    }
    return clips;
}

// The materials.

[[nodiscard]] std::vector<assets::ModelMaterial>
ConvertMaterials(const std::vector<formats::SourceMesh>& meshes, std::vector<std::string>& warnings) {
    std::vector<assets::ModelMaterial> materials(meshes.size());
    for (std::size_t index = 0; index < meshes.size(); ++index) {
        const std::string& name = meshes[index].textureName;
        materials[index].tags = ReadMaterialTags(name);
        materials[index].texture =
            KeptName(name, "the name of the texture of " + Numbered("mesh", index), warnings);
    }
    return materials;
}

// The meshes.

// The vertex, the normal and the UV that a corner gives, in one number: each index is below 2^15.
[[nodiscard]] std::uint64_t CornerKey(const formats::SourceTriangle& triangle, std::size_t corner) noexcept {
    return (std::uint64_t{Unsigned(triangle.vertices[corner])} << 32U) |
           (std::uint64_t{Unsigned(triangle.normals[corner])} << 16U) |
           std::uint64_t{Unsigned(triangle.uvs[corner])};
}

[[nodiscard]] assets::ModelVertex VertexOf(const formats::SourceMesh& mesh,
                                           const formats::SourceTriangle& triangle, std::size_t corner) {
    const formats::SourceVertex& vertex = mesh.vertices[IndexOf(triangle.vertices[corner])];
    const formats::SourceNormal& normal = mesh.normals[IndexOf(triangle.normals[corner])];
    assets::ModelVertex converted;
    converted.position = vertex.position;
    converted.normal = normal.normal;
    converted.uv = mesh.uvs[IndexOf(triangle.uvs[corner])];
    converted.positionBone = Unsigned(vertex.bone);
    converted.normalBone = Unsigned(normal.bone);
    return converted;
}

[[nodiscard]] assets::ModelMesh ConvertMesh(const formats::SourceMesh& mesh) {
    assets::ModelMesh converted;
    // One material per mesh, in the same order, so the texture index is the material.
    converted.material = Unsigned(mesh.texture);
    converted.indices.reserve(mesh.triangles.size() * kCornersOfATriangle);
    std::unordered_map<std::uint64_t, std::uint32_t> vertexOfCorner;
    for (const formats::SourceTriangle& triangle : mesh.triangles) {
        for (std::size_t corner = 0; corner < kCornersOfATriangle; ++corner) {
            const auto next = static_cast<std::uint32_t>(converted.vertices.size());
            const auto [found, isNew] = vertexOfCorner.try_emplace(CornerKey(triangle, corner), next);
            if (isNew) {
                converted.vertices.push_back(VertexOf(mesh, triangle, corner));
            }
            converted.indices.push_back(found->second);
        }
    }
    return converted;
}

[[nodiscard]] std::vector<assets::ModelMesh> ConvertMeshes(const std::vector<formats::SourceMesh>& meshes) {
    std::vector<assets::ModelMesh> converted;
    converted.reserve(meshes.size());
    for (const formats::SourceMesh& mesh : meshes) {
        converted.push_back(ConvertMesh(mesh));
    }
    return converted;
}

} // namespace

ConvertedModel ConvertModel(const formats::SourceModel& model, const core::Sha256Digest& source) {
    ConvertedModel converted;
    converted.model.conversionVersion = kConversionVersion;
    converted.model.source = source;
    // In the order of the file: the meshes, with the names of their textures, and then the bones.
    converted.model.materials = ConvertMaterials(model.meshes, converted.warnings);
    converted.model.meshes = ConvertMeshes(model.meshes);
    converted.model.bones = ConvertBones(model.bones, converted.warnings);
    converted.model.clips = ConvertActions(model);
    return converted;
}

} // namespace muimport::convert
