#include "Nexum/Animation/PartFit.hpp"

#include <bitset>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "Nexum/Core/Assert.hpp"

namespace nexum::animation {

namespace {

using Bones = std::span<const assets::ModelBone>;

[[nodiscard]] std::string Quoted(std::string_view text) {
    return "\"" + std::string(text) + "\"";
}

// "the skeleton has 5 bones".
[[nodiscard]] std::string SkeletonBoneCount(std::size_t bones) {
    return "the skeleton has " + std::to_string(bones) + (bones == 1 ? " bone" : " bones");
}

// Walks up the parents of the bone in the part and in the skeleton at once, up to a root. Gives why they
// differ, or nothing when they have the same names all the way.
[[nodiscard]] std::optional<std::string> ParentsDiffer(Bones part, Bones skeleton, std::size_t bone) {
    std::size_t inPart = bone;
    std::size_t inSkeleton = bone;
    for (std::size_t steps = 1;; ++steps) {
        // The parents of the part never make a cycle, so the walk ends within its bone count.
        NEXUM_ASSERT(steps <= part.size());
        const std::int16_t partParent = part[inPart].parent;
        const std::int16_t skeletonParent = skeleton[inSkeleton].parent;
        if (partParent < 0 && skeletonParent < 0) {
            return std::nullopt;
        }
        const std::string_view child = part[inPart].name;
        if (partParent < 0) {
            return Quoted(child) + " is a root in the part but has the parent " +
                   Quoted(skeleton[static_cast<std::size_t>(skeletonParent)].name) + " in the skeleton";
        }
        if (skeletonParent < 0) {
            return Quoted(child) + " has the parent " +
                   Quoted(part[static_cast<std::size_t>(partParent)].name) +
                   " in the part but is a root in the skeleton";
        }
        inPart = static_cast<std::size_t>(partParent);
        inSkeleton = static_cast<std::size_t>(skeletonParent);
        if (part[inPart].name != skeleton[inSkeleton].name) {
            return "the parent of " + Quoted(child) + " is " + Quoted(part[inPart].name) +
                   " in the part but " + Quoted(skeleton[inSkeleton].name) + " in the skeleton";
        }
    }
}

// Why the bone of the part does not fit the skeleton, or nothing when it fits.
[[nodiscard]] std::optional<std::string> BoneMisfit(Bones part, Bones skeleton, std::size_t bone) {
    if (bone >= skeleton.size()) {
        return ", but " + SkeletonBoneCount(skeleton.size());
    }
    if (part[bone].name != skeleton[bone].name) {
        return ", which is " + Quoted(skeleton[bone].name) + " in the skeleton";
    }
    if (auto parents = ParentsDiffer(part, skeleton, bone)) {
        return ", and " + *parents;
    }
    return std::nullopt;
}

// A bone that a vertex uses, for its position or for its normal.
struct BoneUse {
    std::string_view what;
    std::uint16_t bone = 0;
};

// What the check of one part keeps from one vertex to the next.
struct PartCheck {
    std::string_view partName;
    Bones part;
    Bones skeleton;
    // The bones already found to fit, which are not walked again.
    std::bitset<assets::kMostModelBones> fitting;
};

[[nodiscard]] core::Result<void> CheckUse(PartCheck& check, std::size_t mesh, std::size_t vertex,
                                          BoneUse use) {
    NEXUM_ASSERT(use.bone < check.part.size());
    if (check.fitting[use.bone]) {
        return {};
    }
    if (auto misfit = BoneMisfit(check.part, check.skeleton, use.bone)) {
        return core::MakeError("the part " + std::string(check.partName) +
                               " does not fit the skeleton: vertex " + std::to_string(vertex) + " of mesh " +
                               std::to_string(mesh) + " has its " + std::string(use.what) + " on bone " +
                               std::to_string(use.bone) + " (" + Quoted(check.part[use.bone].name) + ")" +
                               *misfit);
    }
    check.fitting.set(use.bone);
    return {};
}

} // namespace

core::Result<void> CheckPartFits(std::string_view partName, const assets::Model& part, Bones skeleton) {
    NEXUM_ASSERT(part.bones.size() <= assets::kMostModelBones);
    PartCheck check{partName, part.bones, skeleton, {}};
    for (std::size_t mesh = 0; mesh < part.meshes.size(); ++mesh) {
        const std::vector<assets::ModelVertex>& vertices = part.meshes[mesh].vertices;
        for (std::size_t vertex = 0; vertex < vertices.size(); ++vertex) {
            for (const BoneUse use : {BoneUse{"position", vertices[vertex].positionBone},
                                      BoneUse{"normal", vertices[vertex].normalBone}}) {
                if (auto fits = CheckUse(check, mesh, vertex, use); !fits) {
                    return fits;
                }
            }
        }
    }
    return {};
}

} // namespace nexum::animation
