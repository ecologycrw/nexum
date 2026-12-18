// Whether a part fits a skeleton: each bone that a vertex or a normal of the part uses is in the skeleton,
// with the same name and, up to a root, the same names of parents. A refusal says the part, the vertex, the
// bone and the reason. Models of the Nexum's own, with neutral names.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "Nexum/Animation/PartFit.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"
#include "TestModels.hpp"

namespace {

using nexum::animation::CheckPartFits;
using nexum::animation::tests::Checked;
using nexum::animation::tests::Vertex;
using nexum::assets::Model;
using nexum::assets::ModelBone;
using nexum::assets::ModelVertex;
using nexum::core::Vec3;

[[nodiscard]] ModelBone Named(std::string name, std::int16_t parent) {
    ModelBone bone;
    bone.name = std::move(name);
    bone.parent = parent;
    return bone;
}

// Each bone the child of the one before: root, spine, arm and hand; and leg, a child of root.
[[nodiscard]] std::vector<ModelBone> FiveBones() {
    return {Named("root", -1), Named("spine", 0), Named("arm", 1), Named("hand", 2), Named("leg", 0)};
}

// A vertex with its position on one bone and its normal on another.
[[nodiscard]] ModelVertex On(std::uint16_t positionBone, std::uint16_t normalBone) {
    return Vertex(Vec3{1.0F, 2.0F, 3.0F}, positionBone, Vec3{0.0F, 0.0F, 1.0F}, normalBone);
}

// A part with the given bones and one mesh for each list of vertices, valid for the model of the engine.
[[nodiscard]] Model Part(std::vector<ModelBone> bones, const std::vector<std::vector<ModelVertex>>& meshes) {
    Model part;
    part.bones = std::move(bones);
    part.materials.resize(1);
    for (const std::vector<ModelVertex>& vertices : meshes) {
        nexum::assets::ModelMesh mesh;
        mesh.vertices = vertices;
        part.meshes.push_back(std::move(mesh));
    }
    return Checked(std::move(part));
}

// The reason of the refusal, or a note that the part was accepted.
[[nodiscard]] std::string RefusalOf(const Model& part, const std::vector<ModelBone>& skeleton) {
    const auto fits = CheckPartFits("puppet/arms", part, skeleton);
    return fits ? std::string("accepted") : fits.error().message;
}

constexpr const char* kRefused = "the part puppet/arms does not fit the skeleton: ";

} // namespace

TEST_CASE("[0006-CA-07] a part whose vertices and normals use bones of the same name and parents fits") {
    const std::vector<ModelBone> skeleton = FiveBones();

    SUBCASE("with fewer bones than the skeleton") {
        const Model part = Part({Named("root", -1), Named("spine", 0), Named("arm", 1), Named("hand", 2)},
                                {{On(3, 2), On(2, 1)}, {On(0, 3)}});
        CHECK(CheckPartFits("puppet/arms", part, skeleton).has_value());
    }
    SUBCASE("with more bones than the skeleton, and a bone of another name, which no vertex uses") {
        std::vector<ModelBone> bones = FiveBones();
        bones[4] = Named("tail", 0);
        bones.push_back(Named("wing", 1));
        bones.push_back(Named("feather", 5));
        const Model part = Part(std::move(bones), {{On(3, 3), On(1, 0)}});
        CHECK(CheckPartFits("puppet/arms", part, skeleton).has_value());
    }
    SUBCASE("with the parents at other indices, under the same names") {
        // From hand up: arm, spine and root, which are the bones 1, 4 and 0 of the part.
        const Model part = Part(
            {Named("root", -1), Named("arm", 4), Named("extra", -1), Named("hand", 1), Named("spine", 0)},
            {{On(3, 3)}});
        CHECK(CheckPartFits("puppet/arms", part, skeleton).has_value());
    }
    SUBCASE("without vertices, even on a skeleton without bones") {
        const Model part = Part(FiveBones(), {{}, {}});
        CHECK(CheckPartFits("puppet/arms", part, std::vector<ModelBone>{}).has_value());
    }
}

TEST_CASE("[0006-CA-07] a part whose vertex uses a bone that the skeleton does not have is refused") {
    std::vector<ModelBone> bones = FiveBones();
    bones.push_back(Named("finger", 3));

    SUBCASE("on the position of the vertex") {
        const Model part = Part(bones, {{On(3, 3), On(5, 3)}});
        CHECK(RefusalOf(part, FiveBones()) ==
              std::string(kRefused) +
                  "vertex 1 of mesh 0 has its position on bone 5 (\"finger\"), but the skeleton has 5 bones");
    }
    SUBCASE("on the normal of the vertex, whose position fits") {
        const Model part = Part(bones, {{On(1, 1)}, {On(2, 2), On(3, 3), On(3, 5)}});
        CHECK(RefusalOf(part, FiveBones()) ==
              std::string(kRefused) +
                  "vertex 2 of mesh 1 has its normal on bone 5 (\"finger\"), but the skeleton has 5 bones");
    }
    SUBCASE("on a skeleton of one bone, or of none") {
        const Model part = Part(FiveBones(), {{On(1, 0)}});
        CHECK(RefusalOf(part, {Named("root", -1)}) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 1 (\"spine\"), but the skeleton has 1 bone");
        CHECK(RefusalOf(part, {}) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 1 (\"spine\"), but the skeleton has 0 bones");
    }
}

TEST_CASE("[0006-CA-07] a part whose vertex uses a bone of another name is refused") {
    std::vector<ModelBone> bones = FiveBones();
    bones[3] = Named("paw", 2);
    const Model part = Part(std::move(bones), {{On(2, 2), On(3, 2)}});
    CHECK(RefusalOf(part, FiveBones()) ==
          std::string(kRefused) +
              "vertex 1 of mesh 0 has its position on bone 3 (\"paw\"), which is \"hand\" in the skeleton");
}

TEST_CASE("[0006-CA-07] a part whose vertex uses a bone of other parents is refused") {
    SUBCASE("the parent has another name") {
        std::vector<ModelBone> bones = FiveBones();
        bones[2] = Named("wrist", 1);
        const Model part = Part(std::move(bones), {{On(3, 3)}});
        CHECK(RefusalOf(part, FiveBones()) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 3 (\"hand\"), and the parent "
                  "of \"hand\" is \"wrist\" in the part but \"arm\" in the skeleton");
    }
    SUBCASE("a parent further up has another name") {
        std::vector<ModelBone> bones = FiveBones();
        bones[1] = Named("chest", 0);
        const Model part = Part(std::move(bones), {{On(0, 0), On(4, 3)}});
        CHECK(RefusalOf(part, FiveBones()) ==
              std::string(kRefused) +
                  "vertex 1 of mesh 0 has its normal on bone 3 (\"hand\"), and the parent "
                  "of \"arm\" is \"chest\" in the part but \"spine\" in the skeleton");
    }
    SUBCASE("the bone is a root in the part, and has a parent in the skeleton") {
        std::vector<ModelBone> bones = FiveBones();
        bones[1] = Named("spine", -1);
        const Model part = Part(std::move(bones), {{On(3, 3)}});
        CHECK(RefusalOf(part, FiveBones()) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 3 (\"hand\"), and \"spine\" "
                  "is a root in the part but has the parent \"root\" in the skeleton");
    }
    SUBCASE("the bone has a parent in the part, and is a root in the skeleton") {
        std::vector<ModelBone> skeleton = FiveBones();
        skeleton[2] = Named("arm", -1);
        const Model part = Part(FiveBones(), {{On(3, 3)}});
        CHECK(RefusalOf(part, skeleton) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 3 (\"hand\"), and \"arm\" has "
                  "the parent \"spine\" in the part but is a root in the skeleton");
    }
    SUBCASE("the chain of the skeleton is longer, under the same names") {
        // From spine up: root in the part; root and then base in the skeleton.
        std::vector<ModelBone> skeleton = FiveBones();
        skeleton[0] = Named("root", 5);
        skeleton.push_back(Named("base", -1));
        const Model part = Part(FiveBones(), {{On(1, 1)}});
        CHECK(RefusalOf(part, skeleton) ==
              std::string(kRefused) +
                  "vertex 0 of mesh 0 has its position on bone 1 (\"spine\"), and \"root\" "
                  "is a root in the part but has the parent \"base\" in the skeleton");
    }
}
