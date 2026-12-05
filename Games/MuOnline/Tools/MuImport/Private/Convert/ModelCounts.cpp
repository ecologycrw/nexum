#include "MuImport/Convert/ModelCounts.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "MuImport/Convert/MaterialTagReading.hpp"
#include "MuImport/Formats/Model/ModelFile.hpp"

namespace muimport::convert {

namespace {

namespace tags = mu::assets;

using nexum::assets::CacheCount;

// Keeps a count that is not 0.
void Add(std::vector<CacheCount>& counts, std::string_view name, std::uint64_t value) {
    if (value > 0) {
        counts.push_back(CacheCount{.name = std::string(name), .value = value});
    }
}

// The counts of the marks of the materials, one material for each mesh, in the order of the meshes.
void AddMarks(std::vector<CacheCount>& counts, const formats::SourceModel& source,
              const nexum::assets::Model& model) {
    struct Mark {
        std::string_view name;
        std::uint32_t tag = 0;
    };
    constexpr std::array<Mark, 7> kMarks{{
        {.name = kCountHiddenMeshes, .tag = tags::kMaterialHiddenMesh},
        {.name = kCountMarkedR, .tag = tags::kMaterialMayGlow},
        {.name = kCountMarkedH, .tag = tags::kMaterialHiddenInSomeDrawings},
        {.name = kCountMarkedN, .tag = tags::kMaterialNoReflections},
        {.name = kCountMarkedS, .tag = tags::kMaterialMovingTexture},
        {.name = kCountMarkedDC, .tag = tags::kMaterialBlackCopy},
        {.name = kCountMarkedDT, .tag = tags::kMaterialTexturedCopy},
    }};
    for (const Mark& mark : kMarks) {
        Add(counts, mark.name,
            static_cast<std::uint64_t>(std::ranges::count_if(
                model.materials, [&mark](const auto& material) { return (material.tags & mark.tag) != 0; })));
    }
    Add(counts, kCountGlowingName,
        static_cast<std::uint64_t>(
            std::ranges::count(source.meshes, kGlowingTextureName, &formats::SourceMesh::textureName)));
}

void AddTriangles(std::vector<CacheCount>& counts, const formats::SourceModel& source) {
    std::uint64_t triangles = 0;
    std::uint64_t discarded = 0;
    for (const formats::SourceMesh& mesh : source.meshes) {
        triangles += mesh.triangles.size() + mesh.discardedTriangles;
        discarded += mesh.discardedTriangles;
    }
    Add(counts, kCountTriangles, triangles);
    Add(counts, kCountDiscardedTriangles, discarded);
}

// The corners whose vertex of the engine has a bone for the position and another for the normal.
[[nodiscard]] std::uint64_t CornersWithDifferentBones(const nexum::assets::Model& model) {
    std::uint64_t corners = 0;
    for (const nexum::assets::ModelMesh& mesh : model.meshes) {
        for (const std::uint32_t index : mesh.indices) {
            const nexum::assets::ModelVertex& vertex = mesh.vertices[index];
            if (vertex.positionBone != vertex.normalBone) {
                ++corners;
            }
        }
    }
    return corners;
}

void AddBones(std::vector<CacheCount>& counts, const formats::SourceModel& source) {
    const std::vector<formats::SourceBone>& bones = source.bones;
    std::uint64_t roots = 0;
    std::uint64_t empty = 0;
    std::uint64_t emptyParents = 0;
    std::uint64_t beforeParent = 0;
    for (std::size_t index = 0; index < bones.size(); ++index) {
        const formats::SourceBone& bone = bones[index];
        if (bone.empty) {
            ++empty;
            continue;
        }
        if (bone.parent < 0) {
            ++roots;
            continue;
        }
        // The reading checked that the parent is a bone of the model.
        const auto parent = static_cast<std::size_t>(bone.parent);
        if (bones[parent].empty) {
            ++emptyParents;
        }
        if (parent > index) {
            ++beforeParent;
        }
    }
    Add(counts, kCountExtraRoots, roots > 1 ? roots - 1 : 0);
    Add(counts, kCountEmptyBones, empty);
    Add(counts, kCountEmptyParents, emptyParents);
    Add(counts, kCountBonesBeforeParent, beforeParent);
}

} // namespace

std::vector<CacheCount> CountModel(std::uint8_t version, const formats::SourceModel& source,
                                   const nexum::assets::Model& model, std::size_t approximateNormals) {
    std::vector<CacheCount> counts;
    Add(counts, kCountPlainVersion, version == formats::kPlainModelVersion ? 1 : 0);
    Add(counts, kCountMapCipherVersion, version == formats::kMapCipherModelVersion ? 1 : 0);
    Add(counts, kCountMeshes, source.meshes.size());
    AddMarks(counts, source, model);
    AddTriangles(counts, source);
    Add(counts, kCountDifferentBones, CornersWithDifferentBones(model));
    Add(counts, kCountApproximateNormals, approximateNormals);
    AddBones(counts, source);
    Add(counts, kCountTrailingBytes, source.trailingBytes);
    std::ranges::sort(counts, {}, &CacheCount::name);
    return counts;
}

} // namespace muimport::convert
