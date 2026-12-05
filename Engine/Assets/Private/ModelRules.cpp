#include "ModelRules.hpp"

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "Text.hpp"

namespace nexum::assets {

namespace {

using core::MakeError;
using core::Result;

// The largest counts that fields of 2 and of 4 bytes hold.
constexpr std::size_t kMostOfTwoBytes = std::numeric_limits<std::uint16_t>::max();
constexpr std::size_t kMostOfFourBytes = std::numeric_limits<std::uint32_t>::max();
constexpr std::size_t kCornersOfATriangle = 3;

// "bone 2".
[[nodiscard]] std::string Numbered(std::string_view item, std::size_t index) {
    return std::string(item) + " " + std::to_string(index);
}

[[nodiscard]] Result<void> CheckCount(std::string_view owner, std::size_t count, std::string_view items,
                                      std::size_t most) {
    if (count > most) {
        return tl::unexpected(TooMany(owner, count, items, most));
    }
    return {};
}

[[nodiscard]] bool IsFinite(const core::Vec2& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y);
}

[[nodiscard]] bool IsFinite(const core::Vec3& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
}

[[nodiscard]] bool IsFinite(const core::Quat& value) noexcept {
    return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z) &&
           std::isfinite(value.w);
}

// The bones.

[[nodiscard]] Result<void> CheckBone(const std::vector<ModelBone>& bones, std::size_t index) {
    const ModelBone& bone = bones[index];
    if (auto name = CheckText(bone.name, kLongestShortText, "the name of " + Numbered("bone", index));
        !name) {
        return name;
    }
    const std::string parent = Numbered("bone", index) + " has the parent " + std::to_string(bone.parent);
    if (bone.parent < -1) {
        return MakeError(parent + ", but a root has the parent -1");
    }
    if (bone.parent >= 0 && static_cast<std::size_t>(bone.parent) >= bones.size()) {
        return MakeError(parent + ", but the model has " + Counted(bones.size(), "bone", "bones"));
    }
    if (bone.empty && bone.parent != -1) {
        return MakeError("the empty " + parent + ", but an empty bone is always a root");
    }
    return {};
}

// Each bone is walked up to a root once. A bone met again on the same walk closes a cycle, and is in it. The
// parents were already checked: each is -1 or a bone of the model.
[[nodiscard]] Result<void> CheckNoCycle(const std::vector<ModelBone>& bones) {
    enum class Walk : std::uint8_t { NotYet, OnThisWalk, Done };
    std::vector<Walk> walks(bones.size(), Walk::NotYet);
    for (std::size_t first = 0; first < bones.size(); ++first) {
        std::size_t bone = first;
        bool cycle = false;
        while (walks[bone] == Walk::NotYet) {
            walks[bone] = Walk::OnThisWalk;
            if (bones[bone].parent < 0) {
                break;
            }
            bone = static_cast<std::size_t>(bones[bone].parent);
            cycle = walks[bone] == Walk::OnThisWalk;
        }
        if (cycle) {
            return MakeError(Numbered("bone", bone) + " is in a cycle of parents");
        }
        // The walk ended at a root or at a bone already done: every bone on it is done.
        for (bone = first; walks[bone] == Walk::OnThisWalk;) {
            walks[bone] = Walk::Done;
            if (bones[bone].parent < 0) {
                break;
            }
            bone = static_cast<std::size_t>(bones[bone].parent);
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckBones(const std::vector<ModelBone>& bones) {
    if (auto count = CheckCount("the model", bones.size(), "bones", kMostModelBones); !count) {
        return count;
    }
    for (std::size_t index = 0; index < bones.size(); ++index) {
        if (auto bone = CheckBone(bones, index); !bone) {
            return bone;
        }
    }
    return CheckNoCycle(bones);
}

// The clips.

// The bones that are not empty, in their order: the t-th one has the t-th track of keys of each clip.
[[nodiscard]] std::vector<std::size_t> AnimatedBones(const std::vector<ModelBone>& bones) {
    std::vector<std::size_t> animated;
    for (std::size_t index = 0; index < bones.size(); ++index) {
        if (!bones[index].empty) {
            animated.push_back(index);
        }
    }
    return animated;
}

[[nodiscard]] Result<void> CheckClipShape(const ModelClip& clip, std::size_t index, std::size_t animated) {
    struct Values {
        std::string_view one;
        std::string_view many;
        std::size_t count;
    };
    const std::array values{Values{"position", "positions", clip.positions.size()},
                            Values{"rotation", "rotations", clip.rotations.size()},
                            Values{"set of Euler angles", "sets of Euler angles", clip.eulerAngles.size()}};
    const std::size_t expected = animated * std::size_t{clip.keyCount};
    for (const Values& kind : values) {
        if (kind.count != expected) {
            return MakeError(Numbered("clip", index) + " has " + Counted(kind.count, kind.one, kind.many) +
                             ", not " + std::to_string(expected) + ": " +
                             Counted(clip.keyCount, "key", "keys") + " for each of " +
                             Counted(animated, "animated bone", "animated bones"));
        }
    }
    return {};
}

// "the position of bone 0 in key 1 of clip 0 is not finite".
[[nodiscard]] core::Error KeyNotFinite(std::string_view what, std::string_view verb, std::size_t bone,
                                       std::size_t key, std::size_t clip) {
    return core::Error{std::string(what) + " of " + Numbered("bone", bone) + " in " + Numbered("key", key) +
                       " of " + Numbered("clip", clip) + " " + std::string(verb) + " not finite"};
}

// Only after CheckClipShape: the three kinds of values have one per key of each animated bone.
[[nodiscard]] Result<void> CheckKeysFinite(const ModelClip& clip, std::size_t index,
                                           const std::vector<std::size_t>& animatedBones) {
    const std::size_t keyCount = clip.keyCount;
    for (std::size_t value = 0; value < clip.positions.size(); ++value) {
        const std::size_t bone = animatedBones[value / keyCount];
        const std::size_t key = value % keyCount;
        if (!IsFinite(clip.positions[value])) {
            return tl::unexpected(KeyNotFinite("the position", "is", bone, key, index));
        }
        if (!IsFinite(clip.rotations[value])) {
            return tl::unexpected(KeyNotFinite("the rotation", "is", bone, key, index));
        }
        if (!IsFinite(clip.eulerAngles[value])) {
            return tl::unexpected(KeyNotFinite("the Euler angles", "are", bone, key, index));
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckClips(const Model& model) {
    if (auto count = CheckCount("the model", model.clips.size(), "clips", kMostOfTwoBytes); !count) {
        return count;
    }
    const std::vector<std::size_t> animatedBones = AnimatedBones(model.bones);
    for (std::size_t index = 0; index < model.clips.size(); ++index) {
        const ModelClip& clip = model.clips[index];
        if (auto shape = CheckClipShape(clip, index, animatedBones.size()); !shape) {
            return shape;
        }
        if (auto finite = CheckKeysFinite(clip, index, animatedBones); !finite) {
            return finite;
        }
    }
    return {};
}

// The materials.

[[nodiscard]] Result<void> CheckMaterials(const std::vector<ModelMaterial>& materials) {
    if (auto count = CheckCount("the model", materials.size(), "materials", kMostOfTwoBytes); !count) {
        return count;
    }
    for (std::size_t index = 0; index < materials.size(); ++index) {
        if (auto texture = CheckText(materials[index].texture, kLongestShortText,
                                     "the texture of " + Numbered("material", index));
            !texture) {
            return texture;
        }
    }
    return {};
}

// The meshes.

[[nodiscard]] Result<void> CheckVertex(const ModelVertex& vertex, const std::string& name,
                                       std::size_t bones) {
    if (!IsFinite(vertex.position)) {
        return MakeError("the position of " + name + " is not finite");
    }
    if (!IsFinite(vertex.normal)) {
        return MakeError("the normal of " + name + " is not finite");
    }
    if (!IsFinite(vertex.uv)) {
        return MakeError("the UV of " + name + " is not finite");
    }
    const std::string model = ", but the model has " + Counted(bones, "bone", "bones");
    if (vertex.positionBone >= bones) {
        return MakeError(name + " has the position bone " + std::to_string(vertex.positionBone) + model);
    }
    if (vertex.normalBone >= bones) {
        return MakeError(name + " has the normal bone " + std::to_string(vertex.normalBone) + model);
    }
    return {};
}

[[nodiscard]] Result<void> CheckMeshCounts(const ModelMesh& mesh, const std::string& name) {
    if (auto vertices = CheckCount(name, mesh.vertices.size(), "vertices", kMostOfFourBytes); !vertices) {
        return vertices;
    }
    if (auto indices = CheckCount(name, mesh.indices.size(), "indices", kMostOfFourBytes); !indices) {
        return indices;
    }
    if (mesh.indices.size() % kCornersOfATriangle != 0) {
        return MakeError(name + " has " + std::to_string(mesh.indices.size()) +
                         " indices, which is not a multiple of 3");
    }
    return {};
}

[[nodiscard]] Result<void> CheckMesh(const Model& model, std::size_t index) {
    const ModelMesh& mesh = model.meshes[index];
    const std::string name = Numbered("mesh", index);
    if (mesh.material >= model.materials.size()) {
        return MakeError(name + " uses the material " + std::to_string(mesh.material) +
                         ", but the model has " + Counted(model.materials.size(), "material", "materials"));
    }
    if (auto counts = CheckMeshCounts(mesh, name); !counts) {
        return counts;
    }
    for (std::size_t vertex = 0; vertex < mesh.vertices.size(); ++vertex) {
        if (auto checked = CheckVertex(mesh.vertices[vertex], Numbered("vertex", vertex) + " of " + name,
                                       model.bones.size());
            !checked) {
            return checked;
        }
    }
    for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner) {
        if (mesh.indices[corner] >= mesh.vertices.size()) {
            return MakeError(Numbered("index", corner) + " of " + name + " is " +
                             std::to_string(mesh.indices[corner]) + ", but the mesh has " +
                             Counted(mesh.vertices.size(), "vertex", "vertices"));
        }
    }
    return {};
}

[[nodiscard]] Result<void> CheckMeshes(const Model& model) {
    if (auto count = CheckCount("the model", model.meshes.size(), "meshes", kMostOfTwoBytes); !count) {
        return count;
    }
    for (std::size_t index = 0; index < model.meshes.size(); ++index) {
        if (auto mesh = CheckMesh(model, index); !mesh) {
            return mesh;
        }
    }
    return {};
}

} // namespace

core::Error TooMany(std::string_view owner, std::size_t count, std::string_view items, std::size_t most) {
    return core::Error{std::string(owner) + " has " + std::to_string(count) + " " + std::string(items) +
                       ", more than " + std::to_string(most)};
}

std::string Counted(std::size_t count, std::string_view one, std::string_view many) {
    return std::to_string(count) + " " + std::string(count == 1 ? one : many);
}

Result<void> CheckModel(const Model& model) {
    if (auto bones = CheckBones(model.bones); !bones) {
        return bones;
    }
    if (auto clips = CheckClips(model); !clips) {
        return clips;
    }
    if (auto materials = CheckMaterials(model.materials); !materials) {
        return materials;
    }
    return CheckMeshes(model);
}

std::size_t AnimatedBoneCount(const Model& model) noexcept {
    std::size_t animated = 0;
    for (const ModelBone& bone : model.bones) {
        animated += bone.empty ? 0 : 1;
    }
    return animated;
}

} // namespace nexum::assets
