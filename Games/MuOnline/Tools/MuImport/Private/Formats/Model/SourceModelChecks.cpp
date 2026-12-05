#include "SourceModelChecks.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>
#include <vector>

namespace muimport::formats {

namespace {

using nexum::core::MakeError;
using nexum::core::Result;

using Corners = std::array<std::int16_t, 3>;

// Whether `index` is one of the `count` items of a list, the bones of the model included.
[[nodiscard]] bool Inside(std::int16_t index, std::size_t count) noexcept {
    return index >= 0 && static_cast<std::size_t>(index) < count;
}

// The hierarchy.

// A walk from a bone up to a root passes fewer bones than the model has. A walk that has not reached a root
// after as many steps as there are bones is inside a cycle, and the bone where it stopped is in that cycle.
[[nodiscard]] Result<void> CheckNoCycle(const std::vector<SourceBone>& bones) {
    for (std::size_t first = 0; first < bones.size(); ++first) {
        auto bone = static_cast<std::int16_t>(first);
        for (std::size_t step = 0; bone >= 0 && step < bones.size(); ++step) {
            bone = bones[static_cast<std::size_t>(bone)].parent;
        }
        if (bone >= 0) {
            return MakeError(Numbered("bone", static_cast<std::size_t>(bone)) + " is in a cycle of parents");
        }
    }
    return {};
}

// The original game computes the bones in the order of their indices, so a child computed before its parent
// takes the parent of the previous pose. The knowledge center asks to keep the case in sight.
void WarnParentsAfterChildren(SourceModel& model) {
    for (std::size_t index = 0; index < model.bones.size(); ++index) {
        const std::int16_t parent = model.bones[index].parent;
        if (parent >= 0 && static_cast<std::size_t>(parent) > index) {
            model.warnings.push_back(Numbered("bone", index) + " has the parent " + std::to_string(parent) +
                                     ", which comes after it");
        }
    }
}

// The triangles. The names of a triangle are made only for a reason, never for one that passes.

[[nodiscard]] std::string TriangleName(std::size_t triangle, std::size_t mesh) {
    return Numbered("triangle", triangle) + " of " + Numbered("mesh", mesh);
}

struct Place {
    std::size_t mesh = 0;
    std::size_t triangle = 0;
};

struct ListName {
    std::string_view one;
    std::string_view many;
};

[[nodiscard]] Result<void> CheckCorners(const Corners& corners, std::size_t count, ListName list,
                                        Place place) {
    for (const std::int16_t corner : corners) {
        if (!Inside(corner, count)) {
            return MakeError(TriangleName(place.triangle, place.mesh) + " uses the " + std::string(list.one) +
                             " " + std::to_string(corner) + ", but the mesh has " +
                             Counted(count, list.one, list.many));
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckAllCorners(const SourceTriangle& triangle, const SourceMesh& mesh,
                                           Place place) {
    if (auto vertices = CheckCorners(triangle.vertices, mesh.vertices.size(), {"vertex", "vertices"}, place);
        !vertices) {
        return vertices;
    }
    if (auto normals = CheckCorners(triangle.normals, mesh.normals.size(), {"normal", "normals"}, place);
        !normals) {
        return normals;
    }
    return CheckCorners(triangle.uvs, mesh.uvs.size(), {"UV", "UVs"}, place);
}

// The first bone of the corners that the model does not have: of the vertices, and then of the normals. Only
// after CheckAllCorners.
[[nodiscard]] std::optional<std::int16_t> MissingBone(const SourceTriangle& triangle, const SourceMesh& mesh,
                                                      std::size_t boneCount) {
    for (const std::int16_t vertex : triangle.vertices) {
        const std::int16_t bone = mesh.vertices[static_cast<std::size_t>(vertex)].bone;
        if (!Inside(bone, boneCount)) {
            return bone;
        }
    }
    for (const std::int16_t normal : triangle.normals) {
        const std::int16_t bone = mesh.normals[static_cast<std::size_t>(normal)].bone;
        if (!Inside(bone, boneCount)) {
            return bone;
        }
    }
    return std::nullopt;
}

// Two corners on the same vertex leave the triangle without area.
[[nodiscard]] bool HasRepeatedVertex(const SourceTriangle& triangle) noexcept {
    const Corners& vertices = triangle.vertices;
    return vertices[0] == vertices[1] || vertices[1] == vertices[2] || vertices[0] == vertices[2];
}

// Whether the triangle stays: a bone the model does not have discards a triangle without area and refuses the
// model when the triangle has an area. The knowledge center found the first case in four real models, in
// which every such triangle uses a single vertex in its three corners; it does not use the bone 0 in its
// place.
[[nodiscard]] Result<bool> CheckTriangle(const SourceTriangle& triangle, const SourceMesh& mesh,
                                         std::size_t boneCount, Place place) {
    if (auto corners = CheckAllCorners(triangle, mesh, place); !corners) {
        return tl::unexpected(corners.error());
    }
    const std::optional<std::int16_t> missing = MissingBone(triangle, mesh, boneCount);
    if (!missing) {
        return true;
    }
    if (HasRepeatedVertex(triangle)) {
        return false;
    }
    return MakeError(TriangleName(place.triangle, place.mesh) + " uses the bone " + std::to_string(*missing) +
                     ", which the model does not have, and has no repeated vertex");
}

// Checks each triangle of a mesh and keeps, in their order, the ones that stay.
[[nodiscard]] Result<void> DiscardTriangles(SourceMesh& mesh, std::size_t meshIndex, std::size_t boneCount) {
    std::size_t kept = 0;
    for (std::size_t index = 0; index < mesh.triangles.size(); ++index) {
        const auto stays = CheckTriangle(mesh.triangles[index], mesh, boneCount, {meshIndex, index});
        if (!stays) {
            return tl::unexpected(stays.error());
        }
        if (*stays) {
            mesh.triangles[kept] = mesh.triangles[index];
            ++kept;
        }
    }
    mesh.discardedTriangles = mesh.triangles.size() - kept;
    mesh.triangles.resize(kept);
    return {};
}

// Keeps, in their order, the items whose bone the model has, gives each corner of the triangles the new index
// of its item, and says how many items left. Only after the triangles that used the other items were
// discarded.
template <typename Item>
[[nodiscard]] std::size_t RemoveMissingBones(std::vector<Item>& items, Corners SourceTriangle::* corners,
                                             std::vector<SourceTriangle>& triangles, std::size_t boneCount) {
    const auto hasBone = [boneCount](const Item& item) { return Inside(item.bone, boneCount); };
    if (std::ranges::all_of(items, hasBone)) {
        return 0;
    }
    std::vector<std::int16_t> newIndices(items.size(), -1);
    std::size_t kept = 0;
    for (std::size_t index = 0; index < items.size(); ++index) {
        if (hasBone(items[index])) {
            newIndices[index] = static_cast<std::int16_t>(kept);
            items[kept] = items[index];
            ++kept;
        }
    }
    const std::size_t removed = items.size() - kept;
    items.resize(kept);
    for (SourceTriangle& triangle : triangles) {
        for (std::int16_t& corner : triangle.*corners) {
            corner = newIndices[static_cast<std::size_t>(corner)];
        }
    }
    return removed;
}

[[nodiscard]] Result<void> CheckMeshTriangles(SourceMesh& mesh, std::size_t meshIndex, std::size_t boneCount,
                                              std::vector<std::string>& warnings) {
    if (auto triangles = DiscardTriangles(mesh, meshIndex, boneCount); !triangles) {
        return triangles;
    }
    const std::string loses = Numbered("mesh", meshIndex) + " loses ";
    if (mesh.discardedTriangles > 0) {
        warnings.push_back(loses + Counted(mesh.discardedTriangles, "triangle", "triangles") +
                           " with a repeated vertex and a bone that the model does not have");
    }
    const std::size_t vertices =
        RemoveMissingBones(mesh.vertices, &SourceTriangle::vertices, mesh.triangles, boneCount);
    if (vertices > 0) {
        warnings.push_back(loses + Counted(vertices, "vertex", "vertices") +
                           " with a bone that the model does not have, which no triangle uses");
    }
    const std::size_t normals =
        RemoveMissingBones(mesh.normals, &SourceTriangle::normals, mesh.triangles, boneCount);
    if (normals > 0) {
        warnings.push_back(loses + Counted(normals, "normal", "normals") +
                           " with a bone that the model does not have, which no triangle uses");
    }
    return {};
}

} // namespace

std::string Numbered(std::string_view item, std::size_t index) {
    return std::string(item) + " " + std::to_string(index);
}

std::string Counted(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

Result<void> CheckHierarchy(SourceModel& model) {
    if (auto cycle = CheckNoCycle(model.bones); !cycle) {
        return cycle;
    }
    WarnParentsAfterChildren(model);
    return {};
}

Result<void> CheckTriangles(SourceModel& model) {
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        if (auto mesh = CheckMeshTriangles(model.meshes[index], index, model.bones.size(), model.warnings);
            !mesh) {
            return mesh;
        }
    }
    return {};
}

} // namespace muimport::formats
