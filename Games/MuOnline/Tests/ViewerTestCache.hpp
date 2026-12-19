#pragma once

// The cache of the tests of the model viewer (CA-15 of slice 4 and CA-11 of slice 5), all of it the Nexum's
// own. The program muonline_viewer_test_cache writes it to a folder, for the tests of MuClient
// (ViewerCacheWriterTest.cpp), and the tests of muonline_tests mount the same files in memory
// (ModelListTest.cpp). Its files, by their paths in the cache:
// - models/test/model.nxmodel: one bone, one clip of 4 keys, and four meshes of four materials: a square with
//   the skin, which the cache has; a triangle whose texture it does not have; a triangle whose texture has a
//   name that would leave its folder; and a triangle with the prefix hid, which is never drawn;
// - models/test/broken.nxmodel: the first half of the bytes of that model, so a model that is not valid;
// - textures/test/skin.jpg.ktx2: the skin, 4 × 4 pixels of one color;
// - cache.nxindex: the index, as an import would write it. Its entries, in the order of their sources: the
//   broken model, a source that failed, a model whose path gives no name that --model takes
//   (models/test/.nxmodel, which the cache does not have), the model and the skin. So the list of models is
//   test/broken and test/model.
// Since slice 6, the cache also has a character of the tests (CA-07 and CA-08 of slice 6), which opens by the
// data of the characters (TestCharactersData), not by the list, so its files are not in the index:
// - models/test/skeleton.nxmodel: a skeleton without meshes, as the model of the player is (the spec of the
//   animations of the knowledge center, section 9): 4 bones, the last one empty, and 6 clips of 2 keys, all
//   of the same pose, the actions 0 to 5 that the data of the tests give the states (TestCharactersData);
// - models/test/head, armor, pants, gloves and boots.nxmodel: the 5 parts, each with the first 3 bones of the
//   skeleton, a clip of 1 key of another pose, which the viewer never uses, and one square with the texture
//   body.jpg on one of the bones; the head also has the hair, a mesh that glows (the mark R) with the texture
//   hair_r.jpg;
// - models/test/strayhead.nxmodel: a head whose vertices are on a fifth bone, which the skeleton does not
//   have, so a part that does not fit it;
// - textures/player/body.jpg.ktx2 and textures/player/hair_r.jpg.ktx2: the textures of the parts, in the
//   folder of the player that the data give, and not in the folder of the parts, test.
// It has no models/test/nopants.nxmodel. Since T21 of slice 6, it also has monsters of the tests (CA-08 and
// CA-10 of slice 6), which open by the same data:
// - models/test/beast.nxmodel: a monster model of one bone and 7 clips of 2 keys, with three meshes of three
//   materials, none with a mark: the head (mesh 0), a patch in front of the body (mesh 1) and the body (mesh
//   2), so the data decide which is hidden and which glows;
// - textures/monster/beasthead.jpg.ktx2, beastglow.jpg.ktx2 and beastbody.jpg.ktx2: its textures, in the
//   folder of the monsters that the data give;
// - models/test/bones.nxmodel: the body of a monster over the skeleton of the character, as the Skeleton is:
//   the bones of the parts, a clip of 1 key of another pose, and one square on the spine, with the texture
//   bones.jpg, in textures/skill/bones.jpg.ktx2, the folder of the body that the data give.
// It has no models/test/nobeast.nxmodel.

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"

namespace viewer_test_cache {

inline constexpr std::string_view kModelName = "test/model";
inline constexpr std::string_view kBrokenName = "test/broken";
inline constexpr std::string_view kModelPath = "models/test/model.nxmodel";
inline constexpr std::string_view kBrokenPath = "models/test/broken.nxmodel";
inline constexpr std::string_view kSkinPath = "textures/test/skin.jpg.ktx2";
// The path in the index that gives no name that --model takes: the name would be "test/", a folder.
inline constexpr std::string_view kFolderPath = "models/test/.nxmodel";

// The character of the tests: the skeleton, the 5 parts in the order of mu::characters::BodyPart (head,
// armor, pants, gloves and boots), the head that does not fit the skeleton, a part that the cache does not
// have, the folder of the textures of the parts and their textures.
inline constexpr std::string_view kSkeletonName = "test/skeleton";
inline constexpr std::array<std::string_view, mu::characters::kBodyPartCount> kPartNames{
    "test/head", "test/armor", "test/pants", "test/gloves", "test/boots"};
inline constexpr std::string_view kStrayHeadName = "test/strayhead";
inline constexpr std::string_view kMissingPartName = "test/nopants";
inline constexpr std::string_view kPartTextures = "player";
inline constexpr std::string_view kBodyPath = "textures/player/body.jpg.ktx2";
inline constexpr std::string_view kHairPath = "textures/player/hair_r.jpg.ktx2";
// The bones of the skeleton: the root, the spine, the head and an empty one, which no part uses.
inline constexpr std::size_t kSkeletonBones = 4;
// The clips of the skeleton, the actions 0 to 5 of the player in the data of the tests, each of 2 keys.
inline constexpr std::size_t kSkeletonClips = 6;
// Where the clip of the skeleton puts each bone that is not empty, from its parent, in every key: the spine 1
// above the root, and the head 0.8 above the spine. The clip of each part puts them elsewhere (kPartPose).
inline constexpr std::array<nexum::core::Vec3, 3> kSkeletonPose{nexum::core::Vec3{0.0F, 0.0F, 0.0F},
                                                                nexum::core::Vec3{0.0F, 0.0F, 1.0F},
                                                                nexum::core::Vec3{0.0F, 0.0F, 0.8F}};
inline constexpr std::array<nexum::core::Vec3, 3> kPartPose{nexum::core::Vec3{0.0F, 0.0F, -7.0F},
                                                            nexum::core::Vec3{0.0F, 0.0F, 3.0F},
                                                            nexum::core::Vec3{0.0F, 0.0F, 3.0F}};

// The monsters of the tests: the monster model, its folder of textures and its textures, one for each mesh,
// in the order of the meshes; a monster model that the cache does not have; and the body over the skeleton of
// the character, with its folder of textures and its texture.
inline constexpr std::string_view kBeastName = "test/beast";
inline constexpr std::string_view kMissingBeastName = "test/nobeast";
inline constexpr std::string_view kBeastTextures = "monster";
inline constexpr std::array<std::string_view, 3> kBeastPaths{"textures/monster/beasthead.jpg.ktx2",
                                                             "textures/monster/beastglow.jpg.ktx2",
                                                             "textures/monster/beastbody.jpg.ktx2"};
inline constexpr std::size_t kBeastClips = 7;
inline constexpr std::string_view kBonesName = "test/bones";
inline constexpr std::string_view kBonesTextures = "skill";
inline constexpr std::string_view kBonesPath = "textures/skill/bones.jpg.ktx2";

// A file of the cache, by its path in it.
struct CacheFile {
    std::string name;
    std::vector<std::byte> bytes;
};

[[nodiscard]] inline nexum::core::Sha256Digest SourceOf(std::string_view name) {
    return nexum::core::Sha256Of(std::as_bytes(std::span(name)));
}

[[nodiscard]] inline nexum::assets::ModelVertex Corner(float x, float z) {
    return nexum::assets::ModelVertex{.position = nexum::core::Vec3{x, 0.0F, z},
                                      .normal = nexum::core::Vec3{0.0F, -1.0F, 0.0F},
                                      .uv = nexum::core::Vec2{x, z},
                                      .positionBone = 0,
                                      .normalBone = 0};
}

// A triangle in front of the square, a little lower than its top.
[[nodiscard]] inline nexum::assets::ModelMesh Triangle(std::uint16_t material, float left) {
    nexum::assets::ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Corner(left, 0.0F), Corner(left + 0.5F, 0.0F), Corner(left, 0.5F)};
    for (nexum::assets::ModelVertex& vertex : mesh.vertices) {
        vertex.position.y = -0.01F;
    }
    mesh.indices = {0, 1, 2};
    return mesh;
}

[[nodiscard]] inline nexum::assets::Model TestModel() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf("muclient viewer test model");
    model.bones = {nexum::assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    nexum::assets::ModelClip clip;
    clip.keyCount = 4;
    for (std::uint16_t key = 0; key < clip.keyCount; ++key) {
        clip.positions.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.1F * static_cast<float>(key)});
        clip.rotations.push_back(nexum::core::Quat{});
        clip.eulerAngles.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.0F});
    }
    model.clips = {clip};
    model.materials = {
        nexum::assets::ModelMaterial{.texture = "skin.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "missing.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "sub/outside.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "hidden", .tags = mu::assets::kMaterialHiddenMesh}};
    nexum::assets::ModelMesh square;
    square.material = 0;
    square.vertices = {Corner(-1.0F, 0.0F), Corner(1.0F, 0.0F), Corner(1.0F, 2.0F), Corner(-1.0F, 2.0F)};
    square.indices = {0, 1, 2, 0, 2, 3};
    model.meshes = {square, Triangle(1, -1.0F), Triangle(2, 0.0F), Triangle(3, 0.5F)};
    return model;
}

[[nodiscard]] inline nexum::assets::Texture SkinTexture() {
    constexpr std::uint32_t kSide = 4;
    return nexum::assets::Texture{
        .image = nexum::core::Image(kSide, kSide, nexum::core::Rgba8{.r = 200, .g = 120, .b = 60, .a = 255}),
        .original = nexum::assets::TextureSize{.width = kSide, .height = kSide},
        .logical = nexum::assets::TextureSize{.width = kSide, .height = kSide},
        .hasAlpha = false,
        .hasHoles = false,
        .conversionVersion = 1,
        .source = SourceOf("muclient viewer test skin")};
}

// A square that faces −Y, from `left` to `right` and from `bottom` to `top`, in the space of `bone`, which
// its positions and its normals use.
[[nodiscard]] inline nexum::assets::ModelMesh BoneSquare(std::uint16_t material, std::uint16_t bone,
                                                         float left, float right, float bottom, float top) {
    nexum::assets::ModelMesh mesh;
    mesh.material = material;
    mesh.vertices = {Corner(left, bottom), Corner(right, bottom), Corner(right, top), Corner(left, top)};
    for (nexum::assets::ModelVertex& vertex : mesh.vertices) {
        vertex.positionBone = bone;
        vertex.normalBone = bone;
    }
    mesh.indices = {0, 1, 2, 0, 2, 3};
    return mesh;
}

// A clip of `keys` keys, each with the bones that are not empty where `pose` puts them, without turning.
[[nodiscard]] inline nexum::assets::ModelClip PoseClip(std::span<const nexum::core::Vec3> pose,
                                                       std::uint16_t keys) {
    nexum::assets::ModelClip clip;
    clip.keyCount = keys;
    for (const nexum::core::Vec3& position : pose) {
        for (std::uint16_t key = 0; key < keys; ++key) {
            clip.positions.push_back(position);
            clip.rotations.push_back(nexum::core::Quat{});
            clip.eulerAngles.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.0F});
        }
    }
    return clip;
}

// The bones that the skeleton and the parts share: the root, the spine and the head, each above the one
// before.
[[nodiscard]] inline std::vector<nexum::assets::ModelBone> SharedBones() {
    return {nexum::assets::ModelBone{.name = "root", .parent = -1, .empty = false},
            nexum::assets::ModelBone{.name = "spine", .parent = 0, .empty = false},
            nexum::assets::ModelBone{.name = "head", .parent = 1, .empty = false}};
}

// The skeleton of the character: the shared bones and an empty one, kSkeletonClips clips of 2 keys, all of
// the same pose, so the character is drawn the same in each of its states, and no mesh.
[[nodiscard]] inline nexum::assets::Model SkeletonModel() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf("muclient viewer test skeleton");
    model.bones = SharedBones();
    model.bones.push_back(nexum::assets::ModelBone{.name = "spare", .parent = -1, .empty = true});
    model.clips.assign(kSkeletonClips, PoseClip(kSkeletonPose, 2));
    return model;
}

// A part with the shared bones and a clip of 1 key of another pose: its meshes, with the texture body.jpg
// and, with `hair`, in a second material, hair_r.jpg, which glows. The loader sends a texture for each
// material.
[[nodiscard]] inline nexum::assets::Model
PartModel(std::string_view source, std::vector<nexum::assets::ModelMesh> meshes, bool hair = false) {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf(source);
    model.bones = SharedBones();
    model.clips = {PoseClip(kPartPose, 1)};
    model.materials = {nexum::assets::ModelMaterial{.texture = "body.jpg", .tags = 0}};
    if (hair) {
        model.materials.push_back(
            nexum::assets::ModelMaterial{.texture = "hair_r.jpg", .tags = mu::assets::kMaterialMayGlow});
    }
    model.meshes = std::move(meshes);
    return model;
}

// The part of the character in `part`, in the order of mu::characters::BodyPart: the head on the bone of the
// head, with the face and the hair in front of it; the armor and the gloves on the spine; and the pants and
// the boots on the root.
[[nodiscard]] inline nexum::assets::Model BodyPartModel(mu::characters::BodyPart part) {
    using mu::characters::BodyPart;
    switch (part) {
    case BodyPart::Head: {
        nexum::assets::ModelMesh hair = BoneSquare(1, 2, -0.4F, 0.4F, 0.3F, 0.6F);
        for (nexum::assets::ModelVertex& vertex : hair.vertices) {
            vertex.position.y = -0.01F;
        }
        return PartModel("muclient viewer test head", {BoneSquare(0, 2, -0.4F, 0.4F, 0.0F, 0.5F), hair},
                         true);
    }
    case BodyPart::Armor:
        return PartModel("muclient viewer test armor", {BoneSquare(0, 1, -0.6F, 0.6F, 0.0F, 0.8F)});
    case BodyPart::Pants:
        return PartModel("muclient viewer test pants", {BoneSquare(0, 0, -0.5F, 0.5F, 0.5F, 1.0F)});
    case BodyPart::Gloves:
        return PartModel("muclient viewer test gloves", {BoneSquare(0, 1, 0.6F, 0.9F, 0.1F, 0.5F)});
    case BodyPart::Boots:
        break;
    }
    return PartModel("muclient viewer test boots", {BoneSquare(0, 0, -0.5F, 0.5F, 0.0F, 0.5F)});
}

// A head whose square is on a fifth bone, the tail, which the skeleton does not have.
[[nodiscard]] inline nexum::assets::Model StrayHeadModel() {
    nexum::assets::Model model =
        PartModel("muclient viewer test stray head", {BoneSquare(0, 4, -0.4F, 0.4F, 0.0F, 0.5F)});
    model.bones.push_back(nexum::assets::ModelBone{.name = "spare", .parent = -1, .empty = true});
    model.bones.push_back(nexum::assets::ModelBone{.name = "tail", .parent = 2, .empty = false});
    const std::array<nexum::core::Vec3, 4> pose{kPartPose[0], kPartPose[1], kPartPose[2],
                                                nexum::core::Vec3{0.0F, 0.0F, 0.5F}};
    model.clips = {PoseClip(pose, 1)};
    return model;
}

// The monster model of the tests: one bone, 7 clips of 2 keys, as the 7 actions of a monster model, and three
// meshes, each with a material of its own and none with a mark: the head on top (mesh 0), a patch a little in
// front of the body (mesh 1), and the body (mesh 2).
[[nodiscard]] inline nexum::assets::Model BeastModel() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = SourceOf("muclient viewer test beast");
    model.bones = {nexum::assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    const std::array<nexum::core::Vec3, 1> pose{nexum::core::Vec3{0.0F, 0.0F, 0.0F}};
    model.clips.assign(kBeastClips, PoseClip(pose, 2));
    model.materials = {nexum::assets::ModelMaterial{.texture = "beasthead.jpg", .tags = 0},
                       nexum::assets::ModelMaterial{.texture = "beastglow.jpg", .tags = 0},
                       nexum::assets::ModelMaterial{.texture = "beastbody.jpg", .tags = 0}};
    nexum::assets::ModelMesh patch = BoneSquare(1, 0, -0.2F, 0.2F, 0.4F, 0.8F);
    for (nexum::assets::ModelVertex& vertex : patch.vertices) {
        vertex.position.y = -0.01F;
    }
    model.meshes = {BoneSquare(0, 0, -0.3F, 0.3F, 1.0F, 1.5F), patch,
                    BoneSquare(2, 0, -0.5F, 0.5F, 0.0F, 1.0F)};
    return model;
}

// The body of a monster over the skeleton of the character: a part with one square on the spine, with the
// texture bones.jpg.
[[nodiscard]] inline nexum::assets::Model BonesModel() {
    nexum::assets::Model model =
        PartModel("muclient viewer test bones", {BoneSquare(0, 1, -0.3F, 0.3F, 0.0F, 0.8F)});
    model.materials = {nexum::assets::ModelMaterial{.texture = "bones.jpg", .tags = 0}};
    return model;
}

// A texture of 4 × 4 pixels of one color.
[[nodiscard]] inline nexum::assets::Texture SolidTexture(nexum::core::Rgba8 color, std::string_view source) {
    constexpr std::uint32_t kSide = 4;
    return nexum::assets::Texture{.image = nexum::core::Image(kSide, kSide, color),
                                  .original = nexum::assets::TextureSize{.width = kSide, .height = kSide},
                                  .logical = nexum::assets::TextureSize{.width = kSide, .height = kSide},
                                  .hasAlpha = false,
                                  .hasHoles = false,
                                  .conversionVersion = 1,
                                  .source = SourceOf(source)};
}

// The places of the monsters in the data of the tests (TestCharactersData).
inline constexpr std::size_t kBeast = 0;
inline constexpr std::size_t kEliteBeast = 1;
inline constexpr std::size_t kQueenBeast = 2;
inline constexpr std::size_t kBones = 3;
inline constexpr std::size_t kLostBeast = 4;
inline constexpr std::size_t kStrayBones = 5;
inline constexpr std::size_t kTestMonsters = 6;
// The strength of the glow of the Test Queen Beast, which is not 1, so its drawing shows that the strength
// comes from the data.
inline constexpr float kQueenGlowStrength = 0.25F;

// An action of the player in the data of the tests (mu::characters::PlayerAction).
struct TestAction {
    std::uint16_t action = 0;
    mu::characters::ActionTiming timing;
    mu::characters::SpeedBonus bonus = mu::characters::SpeedBonus::None;
    std::string_view source;
};

// The states of the data of the tests (TestCharactersData), as the viewer plays them (FigureStates.hpp). The
// actions of the player, each a clip of the skeleton, with its speed: the punch 0 (0.5, with the bonus of the
// attack speed), the idle 1 (0.3), the walk 2 (0.4), the run 3 (0.45), the shock 4 (0.6) and the death 5
// (0.2, stopping at the end). The classes walk at 0.33 and run at 0.34, which take the place of the speeds of
// the walk and of the run (the spec of the animations of the knowledge center, section 3.2). Of these speeds,
// only 0.2 and 0.45 are steps of the speed that the viewer chooses by hand (0.05).
inline constexpr std::array<TestAction, kSkeletonClips> kTestPlayerActions{{
    {.action = 0,
     .timing = {.speed = 0.5F, .end = nexum::animation::ClipEnd::Repeat},
     .bonus = mu::characters::SpeedBonus::Attack,
     .source = "the tests, the punch"},
    {.action = 1,
     .timing = {.speed = 0.3F, .end = nexum::animation::ClipEnd::Repeat},
     .source = "the tests, the idle"},
    {.action = 2,
     .timing = {.speed = 0.4F, .end = nexum::animation::ClipEnd::Repeat},
     .source = "the tests, the walk"},
    {.action = 3,
     .timing = {.speed = 0.45F, .end = nexum::animation::ClipEnd::Repeat},
     .source = "the tests, the run"},
    {.action = 4,
     .timing = {.speed = 0.6F, .end = nexum::animation::ClipEnd::Repeat},
     .source = "the tests, the shock"},
    {.action = 5,
     .timing = {.speed = 0.2F, .end = nexum::animation::ClipEnd::StopAtEnd},
     .source = "the tests, the death"},
}};
inline constexpr std::string_view kTestClassSource = "the tests, the speeds of the class";
inline constexpr float kTestWalkSpeed = 0.33F;
inline constexpr float kTestRunSpeed = 0.34F;
// The action of each state of a class, in the order of mu::characters::ClassState: the idle, the walk, the
// run, the punch, the shock and the death.
inline constexpr std::array<std::uint16_t, mu::characters::kClassStateCount> kTestClassStates{1, 2, 3,
                                                                                              0, 4, 5};
// The action of each state of a body, in the order of mu::characters::BodyState: the idle and the idle in the
// safe zone, the walk, the run, the two attacks, the shock and the appearing.
inline constexpr std::array<std::uint16_t, mu::characters::kBodyStateCount> kTestBodyStates{1, 1, 2, 3,
                                                                                            0, 0, 4, 5};
// The speed and the end of each action of the cycle of the monster models of the tests, in the order of
// mu::characters::MonsterState: the idle 0.3, the second idle 0.2, the walk 0.34, the attacks 0.33 and 0.4,
// the shock 0.5, and the death 0.25, stopping at the end.
inline constexpr std::array<mu::characters::ActionTiming, mu::characters::kMonsterActionCount>
    kTestMonsterActions{{{.speed = 0.3F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.2F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.34F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.33F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.4F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.5F, .end = nexum::animation::ClipEnd::Repeat},
                         {.speed = 0.25F, .end = nexum::animation::ClipEnd::StopAtEnd}}};
inline constexpr std::string_view kTestModelSource = "the tests, the actions of the beast";

// A monster of the tests with the monster model at `model` in the data.
[[nodiscard]] inline mu::characters::Monster ModelMonster(std::uint16_t number, std::string name,
                                                          std::size_t model, std::uint8_t lookLevel) {
    mu::characters::Monster monster;
    monster.number = number;
    monster.name = std::move(name);
    monster.figure = mu::characters::MonsterModelIndex{.index = model};
    monster.lookLevel = lookLevel;
    monster.source = "the tests";
    return monster;
}

// A monster of the tests with a body of one part over the skeleton of the character, its textures in the
// folder of the body.
[[nodiscard]] inline mu::characters::Monster BodyMonster(std::uint16_t number, std::string name,
                                                         std::string_view part) {
    mu::characters::Monster monster;
    monster.number = number;
    monster.name = std::move(name);
    mu::characters::MonsterBody body;
    body.parts = {std::string(part)};
    body.textures = std::string(kBonesTextures);
    body.states = kTestBodyStates;
    monster.figure = std::move(body);
    monster.source = "the tests";
    return monster;
}

// The data of the characters of the tests, over the character and the monsters of the cache: the skeleton,
// with its textures in the folder of the player, and two classes. The first has three forms: the 5 parts; the
// same with the head that does not fit; and the same with the pants that the cache does not have. The second
// has one form, with the 5 parts, and the glow of its hair pulses. Two monster models, the one of the cache
// and one that the cache does not have, both with their textures in the folder of the monsters, and the
// monsters at the places kBeast to kStrayBones: the beast, which hides its head (mesh 0) and adds its patch
// (mesh 1), with the strength 1, at the look level 0; the elite beast, which hides and adds nothing, at the
// look level 1; the queen beast, which adds its body (mesh 2), with the strength kQueenGlowStrength, at the
// look level 3; the bones, with the body over the skeleton of the character; the lost beast, with the monster
// model that the cache does not have; and the stray bones, whose body is the head that does not fit the
// skeleton. Only what opens a figure is filled, with the states that the viewer plays (kTestPlayerActions and
// the constants after it: the bodies take the speeds of the walk and of the run of the first class), and the
// map and the level of each monster, which the panel Monsters shows: made up, each level apart from the
// number of its monster.
[[nodiscard]] inline mu::characters::CharactersData TestCharactersData() {
    using mu::characters::BodyPart;
    std::array<std::string, mu::characters::kBodyPartCount> parts;
    for (std::size_t part = 0; part < parts.size(); ++part) {
        parts[part] = std::string(kPartNames[part]);
    }
    std::array<std::string, mu::characters::kBodyPartCount> stray = parts;
    stray[static_cast<std::size_t>(BodyPart::Head)] = std::string(kStrayHeadName);
    std::array<std::string, mu::characters::kBodyPartCount> bare = parts;
    bare[static_cast<std::size_t>(BodyPart::Pants)] = std::string(kMissingPartName);

    mu::characters::CharactersData data;
    data.player = mu::characters::ModelInFolder{.model = std::string(kSkeletonName),
                                                .textures = std::string(kPartTextures)};
    for (const TestAction& action : kTestPlayerActions) {
        data.playerActions.push_back(mu::characters::PlayerAction{.action = action.action,
                                                                  .timing = action.timing,
                                                                  .bonus = action.bonus,
                                                                  .source = std::string(action.source)});
    }
    mu::characters::CharacterClass plain;
    plain.id = "test-plain";
    plain.states = kTestClassStates;
    plain.walkSpeed = kTestWalkSpeed;
    plain.runSpeed = kTestRunSpeed;
    plain.forms = {mu::characters::ClassForm{.name = "Test Plain", .parts = parts},
                   mu::characters::ClassForm{.name = "Test Stray", .parts = stray},
                   mu::characters::ClassForm{.name = "Test Bare", .parts = bare}};
    plain.source = std::string(kTestClassSource);
    mu::characters::CharacterClass pulsing;
    pulsing.id = "test-pulse";
    pulsing.states = kTestClassStates;
    pulsing.walkSpeed = kTestWalkSpeed;
    pulsing.runSpeed = kTestRunSpeed;
    pulsing.hairPulse = true;
    pulsing.forms = {mu::characters::ClassForm{.name = "Test Pulse", .parts = parts}};
    pulsing.source = std::string(kTestClassSource);
    data.classes = {std::move(plain), std::move(pulsing)};

    mu::characters::MonsterModel beast;
    beast.id = "test-beast";
    beast.look = mu::characters::ModelInFolder{.model = std::string(kBeastName),
                                               .textures = std::string(kBeastTextures)};
    beast.actions = kTestMonsterActions;
    beast.source = std::string(kTestModelSource);
    mu::characters::MonsterModel lost = beast;
    lost.id = "test-nobeast";
    lost.look.model = std::string(kMissingBeastName);
    data.monsterModels = {std::move(beast), std::move(lost)};

    mu::characters::Monster plainBeast = ModelMonster(1, "Test Beast", 0, 0);
    plainBeast.hiddenMesh = 0;
    plainBeast.glow = mu::characters::MonsterGlow{.mesh = 1, .strength = 1.0F};
    mu::characters::Monster queenBeast = ModelMonster(3, "Test Queen Beast", 0, 3);
    queenBeast.glow = mu::characters::MonsterGlow{.mesh = 2, .strength = kQueenGlowStrength};
    data.monsters = {std::move(plainBeast),
                     ModelMonster(2, "Test Elite Beast", 0, 1),
                     std::move(queenBeast),
                     BodyMonster(4, "Test Bones", kBonesName),
                     ModelMonster(5, "Test Lost Beast", 1, 0),
                     BodyMonster(6, "Test Stray Bones", kStrayHeadName)};
    const std::array<std::pair<std::string_view, std::uint16_t>, kTestMonsters> places{{{"Test Field", 12},
                                                                                        {"Test Field", 34},
                                                                                        {"Test Cave", 56},
                                                                                        {"Test Crypt", 78},
                                                                                        {"Test Cave", 90},
                                                                                        {"Test Crypt", 21}}};
    for (std::size_t monster = 0; monster < places.size(); ++monster) {
        data.monsters[monster].map = std::string(places[monster].first);
        data.monsters[monster].level = places[monster].second;
    }
    return data;
}

// An entry of the index for the source `source`, of `outcome`.
[[nodiscard]] inline nexum::assets::CacheEntry IndexEntry(std::string source,
                                                          nexum::assets::CacheOutcome outcome) {
    nexum::assets::CacheEntry entry;
    entry.sourceHash = SourceOf(source);
    entry.source = std::move(source);
    entry.sourceSize = 100;
    entry.outcome = outcome;
    return entry;
}

// A converted entry for the source `source`, whose result of `kind` is at `result`, of `size` bytes.
[[nodiscard]] inline nexum::assets::CacheEntry ConvertedEntry(std::string source,
                                                              nexum::assets::CacheResultKind kind,
                                                              std::string_view result, std::size_t size) {
    nexum::assets::CacheEntry entry = IndexEntry(std::move(source), nexum::assets::CacheOutcome::Converted);
    entry.resultKind = kind;
    entry.result = std::string(result);
    entry.resultSize = size;
    return entry;
}

// The file of `model` at the path of the model `name` in the cache, or why it could not be made.
[[nodiscard]] inline nexum::core::Result<CacheFile> ModelFile(std::string_view name,
                                                              const nexum::assets::Model& model) {
    auto bytes = nexum::assets::WriteModel(model);
    if (!bytes) {
        return nexum::core::MakeError("could not make the model " + std::string(name) + ": " +
                                      bytes.error().message);
    }
    return CacheFile{.name = "models/" + std::string(name) + ".nxmodel", .bytes = std::move(*bytes)};
}

// The files of the character and of the monsters of the tests, or why one could not be made.
[[nodiscard]] inline nexum::core::Result<std::vector<CacheFile>> FigureFiles() {
    std::vector<std::pair<std::string_view, nexum::assets::Model>> models;
    models.emplace_back(kSkeletonName, SkeletonModel());
    for (std::size_t part = 0; part < kPartNames.size(); ++part) {
        models.emplace_back(kPartNames[part], BodyPartModel(static_cast<mu::characters::BodyPart>(part)));
    }
    models.emplace_back(kStrayHeadName, StrayHeadModel());
    models.emplace_back(kBeastName, BeastModel());
    models.emplace_back(kBonesName, BonesModel());
    std::vector<CacheFile> files;
    for (const auto& [name, model] : models) {
        auto file = ModelFile(name, model);
        if (!file) {
            return tl::unexpected(file.error());
        }
        files.push_back(std::move(*file));
    }
    const std::array<std::pair<std::string_view, nexum::assets::Texture>, 6> textures{
        {{kBodyPath, SolidTexture(nexum::core::Rgba8{.r = 90, .g = 160, .b = 220, .a = 255},
                                  "muclient viewer test body")},
         {kHairPath, SolidTexture(nexum::core::Rgba8{.r = 240, .g = 200, .b = 40, .a = 255},
                                  "muclient viewer test hair")},
         {kBeastPaths[0], SolidTexture(nexum::core::Rgba8{.r = 120, .g = 70, .b = 40, .a = 255},
                                       "muclient viewer test beast head")},
         {kBeastPaths[1], SolidTexture(nexum::core::Rgba8{.r = 60, .g = 200, .b = 240, .a = 255},
                                       "muclient viewer test beast glow")},
         {kBeastPaths[2], SolidTexture(nexum::core::Rgba8{.r = 150, .g = 110, .b = 80, .a = 255},
                                       "muclient viewer test beast body")},
         {kBonesPath, SolidTexture(nexum::core::Rgba8{.r = 230, .g = 225, .b = 210, .a = 255},
                                   "muclient viewer test bones")}}};
    for (const auto& [path, texture] : textures) {
        auto bytes = nexum::assets::WriteTexture(texture);
        if (!bytes) {
            return nexum::core::MakeError("could not make the texture " + std::string(path) + ": " +
                                          bytes.error().message);
        }
        files.push_back(CacheFile{.name = std::string(path), .bytes = std::move(*bytes)});
    }
    return files;
}

// The files of the cache, or why one could not be made.
[[nodiscard]] inline nexum::core::Result<std::vector<CacheFile>> CacheFiles() {
    auto model = nexum::assets::WriteModel(TestModel());
    if (!model) {
        return nexum::core::MakeError("could not make the model: " + model.error().message);
    }
    auto skin = nexum::assets::WriteTexture(SkinTexture());
    if (!skin) {
        return nexum::core::MakeError("could not make the texture: " + skin.error().message);
    }
    std::vector<std::byte> broken(model->begin(),
                                  model->begin() + static_cast<std::ptrdiff_t>(model->size() / 2));

    using nexum::assets::CacheResultKind;
    nexum::assets::CacheIndex index;
    index.conversionVersion = 1;
    nexum::assets::CacheEntry failed = IndexEntry("sources/test/failed", nexum::assets::CacheOutcome::Failed);
    failed.messages = {"the test source could not be converted"};
    index.entries = {
        ConvertedEntry("sources/test/broken", CacheResultKind::Model, kBrokenPath, broken.size()),
        std::move(failed),
        ConvertedEntry("sources/test/folder", CacheResultKind::Model, kFolderPath, model->size()),
        ConvertedEntry("sources/test/model", CacheResultKind::Model, kModelPath, model->size()),
        ConvertedEntry("sources/test/skin", CacheResultKind::Texture, kSkinPath, skin->size())};
    auto indexBytes = nexum::assets::WriteCacheIndex(index);
    if (!indexBytes) {
        return nexum::core::MakeError("could not make the index: " + indexBytes.error().message);
    }

    std::vector<CacheFile> files;
    files.push_back(CacheFile{.name = std::string(kModelPath), .bytes = std::move(*model)});
    files.push_back(CacheFile{.name = std::string(kBrokenPath), .bytes = std::move(broken)});
    files.push_back(CacheFile{.name = std::string(kSkinPath), .bytes = std::move(*skin)});
    files.push_back(
        CacheFile{.name = std::string(nexum::assets::kCacheIndexName), .bytes = std::move(*indexBytes)});
    auto figures = FigureFiles();
    if (!figures) {
        return tl::unexpected(figures.error());
    }
    for (CacheFile& file : *figures) {
        files.push_back(std::move(file));
    }
    return files;
}

} // namespace viewer_test_cache
