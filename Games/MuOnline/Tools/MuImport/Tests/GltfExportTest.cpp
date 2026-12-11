// The glTF of a model of the engine (CA-13 of slice 3), read by cgltf, which validates it. The expected
// values come from the knowledge center (docs/specs/formatos/modelos-bmd.md, "Vetores": the pose of three
// bones, the vertex and the normal in different bones, and the front of the triangle of the synthetic model)
// and from the plan of the slice ("Suficiência das descrições": the same values in the axes of glTF, (x, z,
// -y), and the vertex (1, 0, 0) of the synthetic model at key 1 of action 0), both calculated from the
// descriptions. For CA-09 of slice 4, the bones of the glTF are also compared, at every key, with the pose of
// Engine/Animation, which the export uses. For CA-22 of slice 4, every texture with an alpha channel is cut
// out, with holes or without (docs/specs/formatos/texturas-ozj-ozt.md, the correction of 2026-12-05).
//
// The code of cgltf is compiled in this file: Tests/CMakeLists.txt defines CGLTF_IMPLEMENTATION only here.
// The code part of cgltf.h has no guard, so the header comes in only once, through GltfFile.hpp.
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <doctest/doctest.h>

#include "EngineModels.hpp"
#include "GltfFile.hpp"
#include "MuImport/Output/ApproximateNormals.hpp"
#include "MuImport/Output/GltfExport.hpp"
#include "Nexum/Animation/KeyPose.hpp"
#include "Nexum/Animation/Skeleton.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/ByteReader.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Platform/Png.hpp"

namespace {

using muimport::output::ExportGltf;
using muimport::output::GltfFile;
using muimport::output::GltfOptions;
using muimport::tests::AttributeOf;
using muimport::tests::Bone;
using muimport::tests::Checked;
using muimport::tests::Clip;
using muimport::tests::Decoded;
using muimport::tests::Floats;
using muimport::tests::Key;
using muimport::tests::KeyPlaces;
using muimport::tests::NodePlaces;
using muimport::tests::Radians;
using muimport::tests::ReadGltf;
using muimport::tests::RestPlaces;
using muimport::tests::SkinnedPosition;
using muimport::tests::TestTexture;
using muimport::tests::Vec3At;
using muimport::tests::Vertex;
using muimport::tests::WholeNumbers;
using muimport::tests::WorldOf;
using nexum::assets::Model;
using nexum::assets::ModelMaterial;
using nexum::assets::ModelMesh;
using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Quat;
using nexum::core::Vec3;

// The tolerance of the knowledge center for the pose, per value.
constexpr double kTolerance = 0.0001;

[[nodiscard]] std::string TextOf(const DVec3& vector) {
    std::ostringstream text;
    text.precision(9);
    text << '(' << vector.x << ", " << vector.y << ", " << vector.z << ')';
    return text.str();
}

[[nodiscard]] bool IsNear(const DVec3& actual, const DVec3& expected) {
    return std::abs(actual.x - expected.x) < kTolerance && std::abs(actual.y - expected.y) < kTolerance &&
           std::abs(actual.z - expected.z) < kTolerance;
}

[[nodiscard]] bool IsNear(const DMat4& actual, const DMat4& expected) {
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            if (std::abs(actual[column][row] - expected[column][row]) >= kTolerance) {
                return false;
            }
        }
    }
    return true;
}

[[nodiscard]] DVec3 TranslationOf(const DMat4& matrix) {
    return nexum::core::TransformPoint(matrix, DVec3{0.0, 0.0, 0.0});
}

// The options that leave every mesh in and give no texture to any material.
[[nodiscard]] GltfOptions OptionsFor(const Model& model, std::string name) {
    GltfOptions options;
    options.name = std::move(name);
    options.leftOut.assign(model.meshes.size(), false);
    options.textureOfMaterial.assign(model.materials.size(), std::nullopt);
    return options;
}

[[nodiscard]] GltfFile Exported(const Model& model, const GltfOptions& options) {
    auto file = ExportGltf(model, options);
    REQUIRE_MESSAGE(file.has_value(), (file ? std::string{} : file.error().message));
    return std::move(*file);
}

[[nodiscard]] ModelMaterial Material(std::string texture) {
    ModelMaterial material;
    material.texture = std::move(texture);
    return material;
}

// A mesh of one triangle of the material, with the three vertices in `bone`.
[[nodiscard]] ModelMesh Triangle(std::uint16_t material, std::uint16_t bone) {
    const Vec3 up{0.0F, 0.0F, 1.0F};
    ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Vertex(Vec3{0.0F, 0.0F, 0.0F}, bone, up, bone),
                     Vertex(Vec3{1.0F, 0.0F, 0.0F}, bone, up, bone),
                     Vertex(Vec3{0.0F, 1.0F, 0.0F}, bone, up, bone)};
    mesh.indices = {0, 1, 2};
    return mesh;
}

// The pose of three bones, with a triangle of a vertex in each bone; the normal of the vertex of the
// grandchild is in the child.
[[nodiscard]] Model ThreeBonesWithTriangle() {
    Model model = muimport::tests::ThreeBones();
    model.materials = {Material("pele.jpg")};
    ModelMesh mesh;
    const Vec3 up{0.0F, 0.0F, 1.0F};
    mesh.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 0, up, 0), Vertex(Vec3{0.0F, 2.0F, 0.0F}, 1, up, 1),
                     Vertex(Vec3{1.0F, 2.0F, 3.0F}, 2, up, 1)};
    mesh.indices = {0, 1, 2};
    model.meshes = {mesh};
    return Checked(std::move(model));
}

[[nodiscard]] std::vector<std::size_t> IndicesOf(const cgltf_primitive& primitive) {
    std::vector<std::size_t> indices;
    for (std::size_t at = 0; at < primitive.indices->count; ++at) {
        indices.push_back(cgltf_accessor_read_index(primitive.indices, at));
    }
    return indices;
}

// The bytes of a view of the binary chunk.
[[nodiscard]] std::span<const std::byte> BytesOf(const cgltf_buffer_view* view) {
    REQUIRE(view != nullptr);
    return std::as_bytes(std::span(cgltf_buffer_view_data(view), view->size));
}

// The quaternion as glTF turns it: (x, z, -y, w).
[[nodiscard]] std::vector<float> InGltf(const Quat& rotation) {
    return {rotation.x, rotation.z, -rotation.y, rotation.w};
}

// A matrix of glTF in the axes of the engine: (x, z, -y) of glTF goes back to (x, y, z). Each node of glTF is
// the bone turned into the axes of glTF, so its matrix in the scene is A × bone × A⁻¹, where the columns of A
// are where the axes X, Y and Z of the engine go in glTF.
[[nodiscard]] DMat4 InEngineAxes(const DMat4& gltf) {
    DMat4 axes{1.0};
    axes[1][1] = 0.0;
    axes[1][2] = -1.0;
    axes[2][1] = 1.0;
    axes[2][2] = 0.0;
    return nexum::core::Inverse(axes) * gltf * axes;
}

// The keys of the five bones that are not empty in the test of CA-09 of slice 4: `keyCount` keys each, all
// different from each other, with positions and turns around the three axes.
[[nodiscard]] std::vector<std::vector<Key>> KeysOfFiveBones(std::size_t keyCount, float shift) {
    std::vector<std::vector<Key>> keys(5);
    for (std::size_t bone = 0; bone < keys.size(); ++bone) {
        const auto b = static_cast<float>(bone);
        for (std::size_t at = 0; at < keyCount; ++at) {
            const float k = static_cast<float>(at) + shift;
            keys[bone].push_back(Key{
                Vec3{b + k, (2.0F * b) - k, (0.5F * k) + 1.0F},
                Vec3{(0.1F * (b + 1.0F)) + (0.2F * k), (0.1F * k) - (0.3F * b), (0.25F * k) - (0.1F * b)}});
        }
    }
    return keys;
}

} // namespace

// A macro, and not a function, so that a failure names the line of the test.
#define NEXUM_TEST_CHECK_NEAR(actual, expected) CHECK_MESSAGE(IsNear((actual), (expected)), TextOf(actual))

TEST_CASE(
    "[0003-CA-13] the pose of three bones of the knowledge center goes to the axes of glTF, with the bones "
    "in their tree") {
    const Model model = ThreeBonesWithTriangle();
    const GltfFile file = Exported(model, OptionsFor(model, "test/three"));
    const ReadGltf gltf(file.bytes);

    // The three bones with their indices, the root of the model and the node of the mesh.
    REQUIRE(gltf->nodes_count == 5);
    const cgltf_node* nodes = gltf->nodes;
    CHECK(Decoded(nodes[0].name) == "raiz");
    CHECK(Decoded(nodes[1].name) == "filho");
    CHECK(Decoded(nodes[2].name) == "neto");
    CHECK(Decoded(nodes[3].name) == "test/three");
    CHECK(nodes[0].parent == &nodes[3]);
    CHECK(nodes[1].parent == &nodes[0]);
    CHECK(nodes[2].parent == &nodes[1]);
    CHECK(nodes[3].parent == nullptr);
    CHECK(nodes[4].parent == nullptr);
    CHECK(nodes[4].mesh == &gltf->meshes[0]);
    CHECK(nodes[4].skin == &gltf->skins[0]);
    REQUIRE(gltf->scenes_count == 1);
    REQUIRE(gltf->scene->nodes_count == 2);
    CHECK(gltf->scene->nodes[0] == &nodes[3]);
    CHECK(gltf->scene->nodes[1] == &nodes[4]);
    REQUIRE(gltf->skins_count == 1);
    const cgltf_skin& skin = gltf->skins[0];
    REQUIRE(skin.joints_count == 3);
    for (std::size_t joint = 0; joint < 3; ++joint) {
        CHECK(skin.joints[joint] == &nodes[joint]);
    }
    CHECK(skin.skeleton == &nodes[3]);

    // The vertices of the knowledge center in the space of the model, in the axes of glTF.
    REQUIRE(gltf->meshes_count == 1);
    REQUIRE(gltf->meshes[0].primitives_count == 1);
    const cgltf_primitive& primitive = gltf->meshes[0].primitives[0];
    const std::vector<float> positions = Floats(AttributeOf(primitive, cgltf_attribute_type_position));
    NEXUM_TEST_CHECK_NEAR(Vec3At(positions, 0), (DVec3{10.808307, 30.389418, -20.441580}));
    NEXUM_TEST_CHECK_NEAR(Vec3At(positions, 1), (DVec3{12.003963, 31.894827, -20.922404}));
    NEXUM_TEST_CHECK_NEAR(Vec3At(positions, 2), (DVec3{13.548101, 32.589994, -24.365706}));

    // The bones in the scene, where the knowledge center puts them.
    const NodePlaces rest = RestPlaces(*gltf);
    NEXUM_TEST_CHECK_NEAR(TranslationOf(WorldOf(*gltf, rest, &nodes[0])), (DVec3{10.0, 30.0, -20.0}));
    NEXUM_TEST_CHECK_NEAR(TranslationOf(WorldOf(*gltf, rest, &nodes[1])),
                          (DVec3{13.422628, 33.045328, -20.107703}));
    NEXUM_TEST_CHECK_NEAR(TranslationOf(WorldOf(*gltf, rest, &nodes[2])),
                          (DVec3{12.724669, 29.933566, -21.862637}));

    // The skin leaves each vertex in place, at rest and at the only key, which is the reference.
    REQUIRE(gltf->animations_count == 1);
    const NodePlaces key = KeyPlaces(*gltf, gltf->animations[0], 0);
    const std::vector<float> inverses = Floats(skin.inverse_bind_matrices);
    for (std::size_t vertex = 0; vertex < 3; ++vertex) {
        CAPTURE(vertex);
        NEXUM_TEST_CHECK_NEAR(SkinnedPosition(*gltf, rest, primitive, vertex), Vec3At(positions, vertex));
        NEXUM_TEST_CHECK_NEAR(SkinnedPosition(*gltf, key, primitive, vertex), Vec3At(positions, vertex));
        CHECK(IsNear(WorldOf(*gltf, rest, &nodes[vertex]) * muimport::tests::MatrixAt(inverses, vertex * 16),
                     DMat4{1.0}));
    }
}

TEST_CASE("[0003-CA-13] the normal in a bone other than that of its vertex is exact at the reference key") {
    const Model model = ThreeBonesWithTriangle();
    const GltfFile file = Exported(model, OptionsFor(model, "test/three"));
    const ReadGltf gltf(file.bytes);
    const cgltf_primitive& primitive = gltf->meshes[0].primitives[0];
    const std::vector<float> normals = Floats(AttributeOf(primitive, cgltf_attribute_type_normal));

    // The normal (0, 0, 1) of the child, with the vertex in the grandchild: the plan of the slice, in glTF.
    NEXUM_TEST_CHECK_NEAR(Vec3At(normals, 2), (DVec3{-0.642600, 0.765242, 0.038324}));
    // It is not the normal turned by the bone of the vertex, (0.403207, 0.100596, 0.909563) in the knowledge
    // center.
    CHECK_FALSE(IsNear(Vec3At(normals, 2), DVec3{0.403207, 0.909563, -0.100596}));
    for (std::size_t vertex = 0; vertex < 3; ++vertex) {
        CHECK(nexum::core::Length(Vec3At(normals, vertex)) == doctest::Approx(1.0).epsilon(1e-6));
    }
    // A single key, so no normal is approximate.
    CHECK(file.approximateNormals == 0);
    CHECK(file.zeroNormals == 0);
}

TEST_CASE("[0003-CA-13] the key 1 of action 0 of the synthetic model takes its vertex (1, 0, 0) to its place "
          "in glTF") {
    const Model model = muimport::tests::Synthetic();
    const GltfFile file = Exported(model, OptionsFor(model, "teste"));
    const ReadGltf gltf(file.bytes);

    // The two actions, each with its two keys, one each 0.1 second.
    REQUIRE(gltf->animations_count == 2);
    CHECK(file.animations == 2);
    CHECK(Decoded(gltf->animations[0].name) == "clip 0");
    CHECK(Decoded(gltf->animations[1].name) == "clip 1");
    const cgltf_animation& action = gltf->animations[0];
    // A translation and a rotation for the root; none for the dummy.
    REQUIRE(action.channels_count == 2);
    CHECK(action.channels[0].target_node == &gltf->nodes[0]);
    CHECK(action.channels[0].target_path == cgltf_animation_path_type_translation);
    CHECK(action.channels[1].target_node == &gltf->nodes[0]);
    CHECK(action.channels[1].target_path == cgltf_animation_path_type_rotation);
    for (std::size_t sampler = 0; sampler < action.samplers_count; ++sampler) {
        CHECK(Floats(action.samplers[sampler].input) == std::vector<float>{0.0F, 0.1F});
        CHECK(action.samplers[sampler].interpolation == cgltf_interpolation_type_linear);
    }
    // The position (0, 2, 0) and the turn of 0.5 radian around Z of the key 1, in glTF.
    CHECK(Floats(action.channels[0].sampler->output) ==
          std::vector<float>{0.0F, 0.0F, 0.0F, 0.0F, 0.0F, -2.0F});
    const std::vector<float> rotations = Floats(action.channels[1].sampler->output);
    REQUIRE(rotations.size() == 8);
    NEXUM_TEST_CHECK_NEAR((DVec3{rotations[4], rotations[5], rotations[6]}),
                          (DVec3{0.0, std::sin(0.25), 0.0}));
    CHECK(rotations[7] == doctest::Approx(std::cos(0.25)).epsilon(1e-6));

    // The plan of the slice: (0.877583, 2.479426, 0), and (0.877583, 0, -2.479426) in glTF.
    const cgltf_primitive& primitive = gltf->meshes[0].primitives[0];
    NEXUM_TEST_CHECK_NEAR(SkinnedPosition(*gltf, KeyPlaces(*gltf, action, 1), primitive, 1),
                          (DVec3{0.877583, 0.0, -2.479426}));

    // The dummy is a root at the identity, under the root of the model, with no keys.
    CHECK(Decoded(gltf->nodes[2].name) == "teste");
    CHECK(gltf->nodes[1].parent == &gltf->nodes[2]);
    CHECK_FALSE(gltf->nodes[1].has_translation);
    CHECK_FALSE(gltf->nodes[1].has_rotation);
}

TEST_CASE(
    "[0003-CA-13] the triangle of the synthetic model keeps its corners and its UVs, and shows its front "
    "up in glTF") {
    const Model model = muimport::tests::Synthetic();
    const GltfFile file = Exported(model, OptionsFor(model, "teste"));
    const ReadGltf gltf(file.bytes);
    const cgltf_primitive& primitive = gltf->meshes[0].primitives[0];
    CHECK(primitive.type == cgltf_primitive_type_triangles);

    // The corners in the order of the file, and U and V as the file gives them.
    const std::vector<std::size_t> indices = IndicesOf(primitive);
    CHECK(indices == std::vector<std::size_t>{0, 1, 2});
    CHECK(Floats(AttributeOf(primitive, cgltf_attribute_type_texcoord)) ==
          std::vector<float>{0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 1.0F});

    // At the reference key, action 0, key 0: the front faces +Z in the knowledge center, so +Y in glTF, where
    // a front turns counterclockwise.
    const std::vector<float> positions = Floats(AttributeOf(primitive, cgltf_attribute_type_position));
    const DVec3 first = Vec3At(positions, indices[0]);
    const DVec3 second = Vec3At(positions, indices[1]);
    const DVec3 third = Vec3At(positions, indices[2]);
    NEXUM_TEST_CHECK_NEAR(nexum::core::Normalize(nexum::core::Cross(second - first, third - first)),
                          (DVec3{0.0, 1.0, 0.0}));
    // Each vertex goes with its bone, which is all of its weight.
    CHECK(WholeNumbers(AttributeOf(primitive, cgltf_attribute_type_joints)) ==
          std::vector<std::uint32_t>{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
    CHECK(Floats(AttributeOf(primitive, cgltf_attribute_type_weights)) ==
          std::vector<float>{1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F});
}

TEST_CASE("[0003-CA-13] each key keeps its values in the axes of glTF, and a quaternion turns the short way "
          "from the previous one") {
    Model model;
    model.bones = {Bone(-1, false)};
    // The turns 0, 350 and 10 degrees around Z: from the first to the second, the dot product is negative.
    model.clips = {Clip({{Key{Vec3{1.0F, 2.0F, 3.0F}, Vec3{0.0F, 0.0F, 0.0F}},
                          Key{Vec3{4.0F, 5.0F, 6.0F}, Vec3{0.0F, 0.0F, Radians(350.0)}},
                          Key{Vec3{-1.0F, -2.0F, -3.0F}, Vec3{0.0F, 0.0F, Radians(10.0)}}}})};
    model = Checked(std::move(model));
    const std::vector<Quat>& stored = model.clips[0].rotations;
    REQUIRE((stored[0].z * stored[1].z) + (stored[0].w * stored[1].w) < 0.0F);

    const GltfFile file = Exported(model, OptionsFor(model, "keys"));
    const ReadGltf gltf(file.bytes);
    REQUIRE(gltf->animations_count == 1);
    const cgltf_animation& clip = gltf->animations[0];
    REQUIRE(clip.channels_count == 2);
    CHECK(Floats(clip.channels[0].sampler->output) ==
          std::vector<float>{1.0F, 3.0F, -2.0F, 4.0F, 6.0F, -5.0F, -1.0F, -3.0F, 2.0F});
    CHECK(Floats(clip.samplers[0].input) == std::vector<float>{0.0F, 0.1F, 0.2F});

    std::vector<float> expected = InGltf(stored[0]);
    std::vector<float> second = InGltf(stored[1]);
    for (float& value : second) {
        value = -value;
    }
    const std::vector<float> third = InGltf(stored[2]);
    expected.insert(expected.end(), second.begin(), second.end());
    expected.insert(expected.end(), third.begin(), third.end());
    CHECK(Floats(clip.channels[1].sampler->output) == expected);

    // The node is at the key of the reference, the first, as the model keeps it.
    const cgltf_node& node = gltf->nodes[0];
    REQUIRE(node.has_translation);
    REQUIRE(node.has_rotation);
    CHECK(std::vector<float>(node.translation, node.translation + 3) ==
          std::vector<float>{1.0F, 3.0F, -2.0F});
    CHECK(std::vector<float>(node.rotation, node.rotation + 4) == InGltf(stored[0]));
    // No mesh, so no skin.
    CHECK(gltf->meshes_count == 0);
    CHECK(gltf->skins_count == 0);
    CHECK(gltf->nodes_count == 2);
}

TEST_CASE("[0004-CA-09] at every key of every clip, each bone of the glTF read by cgltf is where the pose of "
          "Engine/Animation places it") {
    // Six bones: a root, its child, an empty bone, bone 3 under bone 4, which comes after it, bone 4 under
    // the child, and a second root. Clip 0 has three keys, clip 1 none and clip 2 two.
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false), Bone(-1, true),
                   Bone(4, false),  Bone(1, false), Bone(-1, false)};
    model.clips = {Clip(KeysOfFiveBones(3, 0.0F)), Clip(KeysOfFiveBones(0, 0.0F)),
                   Clip(KeysOfFiveBones(2, 0.7F))};
    model = Checked(std::move(model));

    const GltfFile file = Exported(model, OptionsFor(model, "posed"));
    const ReadGltf gltf(file.bytes);
    // The clips with keys, in their order: each animation of the glTF and the clip it came from.
    REQUIRE(gltf->animations_count == 2);
    CHECK(Decoded(gltf->animations[0].name) == "clip 0");
    CHECK(Decoded(gltf->animations[1].name) == "clip 2");
    const std::vector<std::pair<std::size_t, const cgltf_animation*>> animations = {
        {0, &gltf->animations[0]}, {2, &gltf->animations[1]}};

    const nexum::animation::Skeleton skeleton(model.bones);
    std::vector<DMat4> pose(model.bones.size());
    std::size_t compared = 0;
    for (const auto& [clip, animation] : animations) {
        for (std::size_t key = 0; key < model.clips[clip].keyCount; ++key) {
            CAPTURE(clip);
            CAPTURE(key);
            nexum::animation::PoseOfKey(skeleton, model.clips[clip], key, pose);
            const NodePlaces places = KeyPlaces(*gltf, *animation, key);
            for (std::size_t bone = 0; bone < model.bones.size(); ++bone) {
                CAPTURE(bone);
                CHECK(IsNear(InEngineAxes(WorldOf(*gltf, places, &gltf->nodes[bone])), pose[bone]));
                ++compared;
            }
        }
    }
    // The 5 keys of the 6 bones.
    CHECK(compared == 30);
}

TEST_CASE("[0003-CA-13] without keys in action 0, the reference is the first action with keys, and each "
          "animation keeps the number of its action") {
    Model model;
    model.bones = {Bone(-1, false)};
    const Key moved{Vec3{5.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};
    model.clips = {Clip({{}}), Clip({{moved, moved}})};
    model.materials = {Material("a.jpg")};
    model.meshes = {Triangle(0, 0)};
    model = Checked(std::move(model));

    const GltfFile file = Exported(model, OptionsFor(model, "late"));
    const ReadGltf gltf(file.bytes);
    REQUIRE(gltf->animations_count == 1);
    CHECK(Decoded(gltf->animations[0].name) == "clip 1");
    REQUIRE(gltf->nodes[0].has_translation);
    CHECK(std::vector<float>(gltf->nodes[0].translation, gltf->nodes[0].translation + 3) ==
          std::vector<float>{5.0F, 0.0F, 0.0F});
    // The vertices in the pose of that key: (1, 0, 0) of the bone at (6, 0, 0).
    const std::vector<float> positions =
        Floats(AttributeOf(gltf->meshes[0].primitives[0], cgltf_attribute_type_position));
    NEXUM_TEST_CHECK_NEAR(Vec3At(positions, 1), (DVec3{6.0, 0.0, 0.0}));
}

TEST_CASE(
    "[0003-CA-13] a model without keys stays at the identity, with the vertices as the file gives them") {
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    model.clips = {Clip({{}, {}})};
    model.materials = {Material("a.jpg")};
    model.meshes = {Triangle(0, 1)};
    model = Checked(std::move(model));

    const GltfFile file = Exported(model, OptionsFor(model, "still"));
    const ReadGltf gltf(file.bytes);
    CHECK(gltf->animations_count == 0);
    CHECK(file.animations == 0);
    CHECK_FALSE(gltf->nodes[0].has_translation);
    CHECK_FALSE(gltf->nodes[1].has_rotation);
    const std::vector<float> inverses = Floats(gltf->skins[0].inverse_bind_matrices);
    CHECK(IsNear(muimport::tests::MatrixAt(inverses, 16), DMat4{1.0}));
    const cgltf_primitive& primitive = gltf->meshes[0].primitives[0];
    // (0, 1, 0) of the file is (0, 0, -1) in glTF, and the normal (0, 0, 1) is (0, 1, 0).
    CHECK(Floats(AttributeOf(primitive, cgltf_attribute_type_position)) ==
          std::vector<float>{0.0F, 0.0F, -0.0F, 1.0F, 0.0F, -0.0F, 0.0F, 0.0F, -1.0F});
    CHECK(Floats(AttributeOf(primitive, cgltf_attribute_type_normal)) ==
          std::vector<float>{0.0F, 1.0F, -0.0F, 0.0F, 1.0F, -0.0F, 0.0F, 1.0F, -0.0F});
}

TEST_CASE("[0003-CA-13] the meshes left out, and those without triangles, stay out of the glTF, and so do "
          "their approximate normals and their materials") {
    // The root stays still, and the child turns 1 degree at the second key: the corners with the vertex in
    // the child and the normal in the root are approximate.
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    const Key still{Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};
    const Key turned{Vec3{0.0F, 0.0F, 0.0F}, Vec3{Radians(1.0), 0.0F, 0.0F}};
    model.clips = {Clip({{still, still}, {still, turned}})};
    model.materials = {Material("a.jpg"), Material("hid_b.jpg"), Material("c.jpg"), Material("d.jpg")};
    const Vec3 up{0.0F, 0.0F, 1.0F};
    ModelMesh approximate;
    approximate.vertices = {Vertex(Vec3{1.0F, 0.0F, 0.0F}, 1, up, 0),
                            Vertex(Vec3{0.0F, 1.0F, 0.0F}, 1, up, 0),
                            Vertex(Vec3{0.0F, 0.0F, 0.0F}, 0, up, 0)};
    approximate.indices = {0, 1, 2};
    ModelMesh leftOut = approximate;
    leftOut.material = 1;
    ModelMesh empty;
    empty.material = 2;
    ModelMesh zero = Triangle(3, 0);
    zero.vertices[1].normal = Vec3{0.0F, 0.0F, 0.0F};
    model.meshes = {approximate, leftOut, empty, zero};
    model = Checked(std::move(model));
    REQUIRE(muimport::output::CountApproximateNormals(model) == std::vector<std::size_t>{2, 2, 0, 0});

    GltfOptions options = OptionsFor(model, "parts");
    options.leftOut[1] = true;
    CHECK(muimport::output::MeshesInGltf(model, options.leftOut) == std::vector<std::size_t>{0, 3});
    CHECK(muimport::output::MaterialsInGltf(model, options.leftOut) == std::vector<std::size_t>{0, 3});
    const GltfFile file = Exported(model, options);
    CHECK(file.meshes == 2);
    CHECK(file.approximateNormals == 2);
    CHECK(file.zeroNormals == 1);

    const ReadGltf gltf(file.bytes);
    REQUIRE(gltf->meshes[0].primitives_count == 2);
    REQUIRE(gltf->materials_count == 2);
    CHECK(Decoded(gltf->materials[0].name) == "a.jpg");
    CHECK(Decoded(gltf->materials[1].name) == "d.jpg");
    CHECK(gltf->meshes[0].primitives[0].material == &gltf->materials[0]);
    CHECK(gltf->meshes[0].primitives[1].material == &gltf->materials[1]);
    // The normal of length 0 points up.
    const std::vector<float> normals =
        Floats(AttributeOf(gltf->meshes[0].primitives[1], cgltf_attribute_type_normal));
    NEXUM_TEST_CHECK_NEAR(Vec3At(normals, 1), (DVec3{0.0, 1.0, 0.0}));
}

TEST_CASE(
    "[0003-CA-13] the textures go inside the file as PNG, each once, with the material that their alpha "
    "asks for") {
    Model model;
    model.bones = {Bone(-1, false)};
    model.materials = {Material("opaco.jpg"),    Material("buracos.tga"), Material("lados.tga"),
                       Material("hid_fora.jpg"), Material("Opaco.jpg"),   Material("sem.jpg")};
    for (std::uint16_t material = 0; material < 6; ++material) {
        model.meshes.push_back(Triangle(material, 0));
    }
    model = Checked(std::move(model));
    GltfOptions options = OptionsFor(model, "materials");
    options.leftOut[3] = true;
    options.textures = {TestTexture(2, 2, 10, false, false), TestTexture(2, 2, 50, true, true),
                        TestTexture(4, 2, 90, true, false)};
    options.textureOfMaterial = {std::size_t{0}, std::size_t{1}, std::size_t{2},
                                 std::size_t{1}, std::size_t{0}, std::nullopt};

    const GltfFile file = Exported(model, options);
    CHECK(file.images == 3);
    const ReadGltf gltf(file.bytes);
    REQUIRE(gltf->materials_count == 5);
    REQUIRE(gltf->images_count == 3);
    REQUIRE(gltf->textures_count == 3);
    REQUIRE(gltf->samplers_count == 1);
    const cgltf_sampler& sampler = gltf->samplers[0];
    CHECK(sampler.mag_filter == cgltf_filter_type_nearest);
    CHECK(sampler.min_filter == cgltf_filter_type_nearest);
    CHECK(sampler.wrap_s == cgltf_wrap_mode_repeat);
    CHECK(sampler.wrap_t == cgltf_wrap_mode_repeat);

    const auto imageOf = [&gltf](std::size_t material) -> const cgltf_image* {
        const cgltf_texture* texture =
            gltf->materials[material].pbr_metallic_roughness.base_color_texture.texture;
        REQUIRE(texture != nullptr);
        CHECK(texture->sampler == &gltf->samplers[0]);
        return texture->image;
    };
    for (std::size_t material = 0; material < 3; ++material) {
        CAPTURE(material);
        const cgltf_image* image = imageOf(material);
        CHECK(std::string(image->mime_type) == "image/png");
        const auto png = nexum::platform::DecodePng(BytesOf(image->buffer_view));
        REQUIRE(png.has_value());
        CHECK(*png == options.textures[material].image);
    }
    for (std::size_t material = 0; material < 5; ++material) {
        CAPTURE(material);
        const cgltf_material& made = gltf->materials[material];
        REQUIRE(made.has_pbr_metallic_roughness);
        CHECK(made.pbr_metallic_roughness.metallic_factor == 0.0F);
        CHECK(made.pbr_metallic_roughness.roughness_factor == 1.0F);
    }

    // Without alpha: opaque, one side.
    CHECK(Decoded(gltf->materials[0].name) == "opaco.jpg");
    CHECK(gltf->materials[0].alpha_mode == cgltf_alpha_mode_opaque);
    CHECK_FALSE(gltf->materials[0].double_sided);
    // With alpha, with holes or without: the pixels below the alpha 0.25 are cut, and both sides show.
    for (std::size_t material = 1; material < 3; ++material) {
        CAPTURE(material);
        CHECK(gltf->materials[material].alpha_mode == cgltf_alpha_mode_mask);
        CHECK(gltf->materials[material].alpha_cutoff == 0.25F);
        CHECK(gltf->materials[material].double_sided);
    }
    // The material left out is not there, and the next one shares the image of the first.
    CHECK(Decoded(gltf->materials[3].name) == "Opaco.jpg");
    CHECK(imageOf(3) == imageOf(0));
    // Without a texture, no image.
    CHECK(Decoded(gltf->materials[4].name) == "sem.jpg");
    CHECK(gltf->materials[4].pbr_metallic_roughness.base_color_texture.texture == nullptr);
    CHECK_FALSE(gltf->materials[4].double_sided);
}

TEST_CASE("[0004-CA-22] the glTF cuts out at the alpha 0.25 every texture with an alpha channel, with holes "
          "or without") {
    Model model;
    model.bones = {Bone(-1, false)};
    model.materials = {Material("buracos.tga"), Material("inteira.tga"), Material("opaca.jpg")};
    for (std::uint16_t material = 0; material < 3; ++material) {
        model.meshes.push_back(Triangle(material, 0));
    }
    model = Checked(std::move(model));
    GltfOptions options = OptionsFor(model, "holes");
    // With holes; with an alpha channel and without holes, as a .OZT whose pixels are all opaque; and
    // without an alpha channel, as a .OZJ.
    options.textures = {TestTexture(2, 2, 10, true, true), TestTexture(2, 2, 50, true, false),
                        TestTexture(2, 2, 90, false, false)};
    options.textureOfMaterial = {std::size_t{0}, std::size_t{1}, std::size_t{2}};

    const ReadGltf gltf(Exported(model, options).bytes);
    REQUIRE(gltf->materials_count == 3);
    for (std::size_t material = 0; material < 2; ++material) {
        CAPTURE(material);
        CHECK(gltf->materials[material].alpha_mode == cgltf_alpha_mode_mask);
        CHECK(gltf->materials[material].alpha_cutoff == 0.25F);
        CHECK(gltf->materials[material].double_sided);
    }
    CHECK(gltf->materials[2].alpha_mode == cgltf_alpha_mode_opaque);
    CHECK_FALSE(gltf->materials[2].double_sided);
}

TEST_CASE("[0003-CA-13] the names keep their quotes, backslashes and bytes outside ASCII") {
    Model model;
    model.bones = {Bone(-1, false)};
    model.bones[0].name = "a\"b\\c/\xC3\xA9";
    model.materials = {Material("p%C3%A9 \"x\".jpg")};
    model.meshes = {Triangle(0, 0)};
    model = Checked(std::move(model));

    const GltfFile file = Exported(model, OptionsFor(model, "m\xC3\xA9s/\"q\""));
    const ReadGltf gltf(file.bytes);
    CHECK(Decoded(gltf->nodes[0].name) == "a\"b\\c/\xC3\xA9");
    CHECK(Decoded(gltf->nodes[1].name) == "m\xC3\xA9s/\"q\"");
    CHECK(Decoded(gltf->materials[0].name) == "p%C3%A9 \"x\".jpg");
}

TEST_CASE(
    "[0003-CA-13] the .glb has its header and its two chunks, and the same model gives the same bytes") {
    const Model model = ThreeBonesWithTriangle();
    const GltfFile file = Exported(model, OptionsFor(model, "test/three"));
    CHECK(Exported(model, OptionsFor(model, "test/three")).bytes == file.bytes);

    nexum::core::ByteReader reader(file.bytes);
    // "glTF", version 2 and the size of the whole file.
    CHECK(reader.Read<std::uint32_t>("magic").value() == 0x46546C67U);
    CHECK(reader.Read<std::uint32_t>("version").value() == 2U);
    CHECK(reader.Read<std::uint32_t>("length").value() == file.bytes.size());
    const std::uint32_t textSize = reader.Read<std::uint32_t>("text size").value();
    CHECK(textSize % 4 == 0);
    CHECK(reader.Read<std::uint32_t>("text type").value() == 0x4E4F534AU);
    const auto text = reader.ReadBytes(textSize, "text").value();
    CHECK(text.front() == std::byte{'{'});
    const std::uint32_t binarySize = reader.Read<std::uint32_t>("binary size").value();
    CHECK(binarySize % 4 == 0);
    CHECK(reader.Read<std::uint32_t>("binary type").value() == 0x004E4942U);
    CHECK(reader.Remaining() == binarySize);
}

TEST_CASE("[0003-CA-13] a reference pose beyond the largest float is refused with the reason, and one just "
          "below it is exported") {
    // Each bone moves 3e38 from its parent: the child is at 6e38, beyond the 3.4e38 of a float, which glTF
    // needs finite.
    const float far = 3.0e38F;
    Model model;
    model.bones = {Bone(-1, false), Bone(0, false)};
    const Key moved{Vec3{far, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, 0.0F}};
    model.clips = {Clip({{moved}, {moved}})};
    model.materials = {Material("a.jpg")};

    SUBCASE("a vertex in the child") {
        model.meshes = {Triangle(0, 0), Triangle(0, 1)};
        model = Checked(std::move(model));
        const auto file = ExportGltf(model, OptionsFor(model, "far"));
        REQUIRE_FALSE(file.has_value());
        CHECK(file.error().message ==
              "in the reference pose, the position of vertex 0 of mesh 1 does not fit a float of glTF");
    }
    SUBCASE("every vertex in the root, and the child without vertices") {
        model.meshes = {Triangle(0, 0)};
        model = Checked(std::move(model));
        const auto file = ExportGltf(model, OptionsFor(model, "far"));
        REQUIRE_FALSE(file.has_value());
        CHECK(file.error().message ==
              "in the reference pose, the inverse of bone 1 does not fit a float of glTF");
    }
    SUBCASE("only the root, at 3e38") {
        model.bones = {Bone(-1, false)};
        model.clips = {Clip({{moved}})};
        model.meshes = {Triangle(0, 0)};
        model = Checked(std::move(model));
        const GltfFile file = Exported(model, OptionsFor(model, "far"));
        const ReadGltf gltf(file.bytes);
        const std::vector<float> positions =
            Floats(AttributeOf(gltf->meshes[0].primitives[0], cgltf_attribute_type_position));
        CHECK(positions.front() == far);
        const std::vector<float> inverses = Floats(gltf->skins[0].inverse_bind_matrices);
        CHECK(inverses[12] == -far);
    }
}

TEST_CASE("[0003-CA-13] a model without meshes and without bones still gives a valid glTF") {
    Model model;
    const GltfFile file = Exported(model, OptionsFor(model, "nothing"));
    const ReadGltf gltf(file.bytes);
    CHECK(gltf->nodes_count == 1);
    CHECK(gltf->buffers_count == 0);
    CHECK(file.meshes == 0);
}
