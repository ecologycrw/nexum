// The normals that the glTF gets only approximately, and their warning (CA-13 of slice 3). The pose of one
// key, whose tests came here with it in slice 3, is in Engine/Animation since slice 4
// (Engine/Animation/Tests/KeyPoseTest.cpp).
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "EngineModels.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Math.hpp"

namespace {

using muimport::output::ApproximateNormalWarning;
using muimport::output::CountApproximateNormals;
using muimport::tests::Bone;
using muimport::tests::Checked;
using muimport::tests::Clip;
using muimport::tests::Key;
using muimport::tests::Radians;
using muimport::tests::Vertex;
using nexum::assets::Model;
using nexum::assets::ModelClip;
using nexum::assets::ModelMesh;
using nexum::core::Vec3;

// A turn of `degrees` around X, at the origin.
[[nodiscard]] Key TurnAroundX(double degrees) {
    return Key{Vec3{0.0F, 0.0F, 0.0F}, Vec3{Radians(degrees), 0.0F, 0.0F}};
}

// The root (bone 0) and its child (bone 1), with the keys of each. Mesh 0 has three corners: two with the
// vertex in the child and the normal in the root, and one with both in the root. Mesh 1 has three corners
// with both in the child.
[[nodiscard]] Model RootAndChild(const std::vector<std::vector<Key>>& rootKeysOfClips,
                                 const std::vector<std::vector<Key>>& childKeysOfClips) {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    for (std::size_t clip = 0; clip < rootKeysOfClips.size(); ++clip) {
        model.clips.push_back(Clip({rootKeysOfClips[clip], childKeysOfClips[clip]}));
    }
    model.materials = {nexum::assets::ModelMaterial{}};
    const Vec3 up{0.0F, 0.0F, 1.0F};
    ModelMesh shared;
    shared.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 0), Vertex(Vec3{0.0F, 1.0F, 0.0F}, 0, up, 0)};
    shared.indices = {0, 1, 0};
    ModelMesh own;
    own.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 1)};
    own.indices = {0, 0, 0};
    model.meshes = {shared, own};
    return Checked(std::move(model));
}

[[nodiscard]] std::vector<Key> Still(std::size_t keys) {
    return std::vector<Key>(keys, TurnAroundX(0.0));
}

} // namespace

TEST_CASE("[0003-CA-13] a normal is approximate when the turn between its two bones changes more than 0.1 "
          "degree from the reference key") {
    // In each case, the root stays still and the child turns around X: the turn between the two bones is the
    // turn of the child. Mesh 0 has two corners with the two bones, and mesh 1 none.
    SUBCASE("up to 0.099 degree, in every key, the normals are exact") {
        const Model model =
            RootAndChild({Still(1), Still(2)}, {{TurnAroundX(0.0)}, {TurnAroundX(0.05), TurnAroundX(0.099)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("0.101 degree in a single key makes the two corners approximate") {
        const Model model =
            RootAndChild({Still(1), Still(2)}, {{TurnAroundX(0.0)}, {TurnAroundX(0.05), TurnAroundX(0.101)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
    SUBCASE("the change counts from the reference key, and not from the identity") {
        const Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.3)}, {TurnAroundX(0.25)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("a change in the last clip counts") {
        const Model model = RootAndChild({Still(1), Still(1), Still(1)},
                                         {{TurnAroundX(0.0)}, {TurnAroundX(0.0)}, {TurnAroundX(-0.2)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
    SUBCASE("without keys in action 0, the reference is the first key of the next action with keys") {
        const Model model = RootAndChild({{}, Still(2)}, {{}, {TurnAroundX(5.0), TurnAroundX(5.05)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("two bones that turn together keep the normals exact") {
        const Key turnedRoot{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, Radians(30.0), Radians(90.0)}};
        const Model model = RootAndChild({Still(1), {turnedRoot}}, {Still(1), Still(1)});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("a turn of 180 degrees counts") {
        const Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.0)}, {TurnAroundX(180.0)}});
        CHECK(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});
    }
}

TEST_CASE("[0003-CA-13] a model without keys, or without corners in different bones, has no approximate "
          "normal") {
    // With its keys, the child turns 1 degree, and the two corners of mesh 0 count.
    Model model = RootAndChild({Still(1), Still(1)}, {{TurnAroundX(0.0)}, {TurnAroundX(1.0)}});
    REQUIRE(CountApproximateNormals(model) == std::vector<std::size_t>{2, 0});

    SUBCASE("without keys") {
        for (ModelClip& clip : model.clips) {
            clip = Clip({{}, {}});
        }
        CHECK(CountApproximateNormals(Checked(model)) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("without corners in different bones") {
        model.meshes[0].vertices[0].normalBone = 1;
        CHECK(CountApproximateNormals(Checked(model)) == std::vector<std::size_t>{0, 0});
    }
    SUBCASE("without meshes") {
        model.meshes.clear();
        CHECK(CountApproximateNormals(model).empty());
    }
}

TEST_CASE("[0003-CA-13] the warning about the approximate normals says how many corners they are") {
    CHECK(ApproximateNormalWarning(0) == std::nullopt);
    CHECK(
        ApproximateNormalWarning(1) ==
        std::optional<std::string>{
            "1 corner has an approximate normal: the turn between the bone of the vertex and the bone of the "
            "normal changes more than 0.1 degrees from the first key, and a format with one bone per vertex, "
            "such as glTF, gets the normal exact only there"});
    CHECK(ApproximateNormalWarning(11415) ==
          std::optional<std::string>{
              "11415 corners have an approximate normal: the turn between the bone of the vertex and the "
              "bone of "
              "the normal changes more than 0.1 degrees from the first key, and a format with one bone per "
              "vertex, such as glTF, gets the normal exact only there"});
}
