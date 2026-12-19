// The state of each mesh (CA-13) and the light of the models (CA-21) in the Classic look, with the vectors of
// the knowledge center: its spec of the light and materials of the models (luz-e-materiais-dos-modelos.md,
// section "Vetores", and the tables of sections 5 to 7) and the tables of the plan of slice 4 ("O estado de
// cada malha" and "A luz do modelo"). The colors follow the formula of the engine for a vertex
// (Nexum/Render/SceneList.hpp), worked out on the CPU; Engine/Render/Tests/SceneDrawTest.cpp proves that the
// GPU draws the same.
//
// The drawing with the data (CA-10 of slice 6): the hidden mesh and the glow mesh of the monsters of the data
// file of the repository, the light of their look levels, the light of the own player on the characters and
// the pulse of the hair, with the examples of the plan of slice 6 ("O desenho dos 20 monstros" and "A luz do
// personagem e o pulso do cabelo"). The data of a monster reach the drawing as the game passes them
// (Mu/Characters/MonsterDrawing.hpp). The expected numbers are written from the specs of the knowledge center
// (the light and materials, sections 3, 5, 6, 6.1 and 8.5 and its vectors, and the animations, sections 8.4,
// 8.5 and 9), apart from the data file and from the code.
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include <doctest/doctest.h>

#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Characters/MonsterDrawing.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "RepositoryCharacters.hpp"

namespace {

using mu::assets::AsksForSecondCopy;
using mu::assets::DrawingOfMesh;
using mu::assets::HairGlowStrength;
using mu::assets::kCutAlpha;
using mu::assets::kModelLight;
using mu::assets::kOwnPlayerLight;
using mu::assets::kViewerBodyLight;
using mu::assets::kViewerFloorLight;
using mu::assets::LightOfLookLevel;
using mu::assets::MeshDrawing;
using mu::assets::MeshesOfData;
using mu::assets::MeshOfModel;
using mu::assets::MeshState;
using mu::assets::MeshTexture;
using mu::assets::ModelLighting;
using mu::assets::StateOfMesh;
using mu::assets::ViewerCharacterLighting;
using mu::assets::ViewerMonsterLighting;
using mu::characters::CharactersData;
using mu::characters::GlowStrengthOfMonster;
using mu::characters::Monster;
using nexum::core::Vec3;
using nexum::render::Blending;
using nexum::render::MeshLight;
using nexum::render::MeshMaterial;
using nexum::render::SceneLight;

namespace tags = mu::assets;

constexpr MeshTexture kNoAlphaChannel{.hasAlpha = false, .hasHoles = false};
// A texture with an alpha channel whose alpha is 255 everywhere: four channels, without holes.
constexpr MeshTexture kAlphaChannel{.hasAlpha = true, .hasHoles = false};
constexpr MeshTexture kAlphaChannelWithHoles{.hasAlpha = true, .hasHoles = true};
// The checkerboard of a missing texture has no alpha channel.
constexpr MeshTexture kMissingTexture{};

constexpr float kWholeObject = 1.0F;

// A model without data: no mesh hidden or glowing by the data.
constexpr MeshesOfData kNoData{};

// The mesh at `index` of a model, with the texture of index `texture`. The importer keeps the index of the
// texture of each mesh as its material.
MeshOfModel Mesh(std::size_t index, std::uint16_t texture, std::uint32_t tags = 0U,
                 MeshTexture file = kNoAlphaChannel) {
    return MeshOfModel{.index = index, .texture = texture, .tags = tags, .file = file};
}

// The mesh at `index`, with the texture of the same index, as in the real models (the spec of the light,
// section 6).
MeshOfModel RealMesh(std::size_t index, std::uint32_t tags = 0U, MeshTexture file = kNoAlphaChannel) {
    return Mesh(index, static_cast<std::uint16_t>(index), tags, file);
}

// The state of a mesh of a model without data.
MeshState StateWithoutData(std::uint32_t tags, MeshTexture texture, float objectAlpha) {
    return StateOfMesh(RealMesh(0, tags, texture), objectAlpha, kNoData);
}

// --- The formula of the engine, on the CPU -----------------------------------------------------------------

float Factor(const SceneLight& light, const Vec3& normal) {
    return std::max((light.scale * nexum::core::Dot(normal, light.direction)) + light.offset, light.minimum);
}

float Cut(float value) {
    return std::clamp(value, 0.0F, 1.0F);
}

// The color of a vertex: the light of the mesh cut to [0, 1], then times the factor when it applies, then
// cut.
Vec3 VertexColor(const MeshLight& mesh, const Vec3& normal) {
    const Vec3 base{Cut(mesh.color.x), Cut(mesh.color.y), Cut(mesh.color.z)};
    if (!mesh.usesDirection) {
        return base;
    }
    const float factor = Factor(kModelLight, normal);
    return Vec3{Cut(base.x * factor), Cut(base.y * factor), Cut(base.z * factor)};
}

// Whether a pixel of the texel alpha `byte` stays, on a vertex of the drawing.
bool PixelStays(std::uint8_t byte, const MeshDrawing& drawing) {
    return (static_cast<float>(byte) / 255.0F) * drawing.light.alpha > drawing.material.cut;
}

void CheckNear(float actual, float expected) {
    CHECK_MESSAGE(std::abs(actual - expected) <= 0.001F, actual, " instead of ", expected);
}

void CheckGray(const Vec3& color, float expected) {
    CheckNear(color.x, expected);
    CheckNear(color.y, expected);
    CheckNear(color.z, expected);
}

ModelLighting BodyLight(const Vec3& body) {
    ModelLighting lighting;
    lighting.body = body;
    return lighting;
}

ModelLighting ObjectAlpha(float alpha) {
    ModelLighting lighting;
    lighting.alpha = alpha;
    return lighting;
}

// --- The state of each mesh --------------------------------------------------------------------------------

TEST_CASE("[0004-CA-13] the prefix hid and the letter H leave a mesh out of the drawing of the body") {
    CHECK(StateWithoutData(tags::kMaterialHiddenMesh, kMissingTexture, kWholeObject) == MeshState::LeftOut);
    CHECK(StateWithoutData(tags::kMaterialHiddenInSomeDrawings, kNoAlphaChannel, kWholeObject) ==
          MeshState::LeftOut);
    CHECK(StateWithoutData(tags::kMaterialHiddenInSomeDrawings, kAlphaChannel, kWholeObject) ==
          MeshState::LeftOut);
    // hid_R.jpg has both marks, and the glow does not bring the mesh back.
    CHECK(StateWithoutData(tags::kMaterialHiddenMesh | tags::kMaterialMayGlow, kMissingTexture,
                           kWholeObject) == MeshState::LeftOut);
    CHECK(StateWithoutData(tags::kMaterialHiddenInSomeDrawings | tags::kMaterialMayGlow, kNoAlphaChannel,
                           kWholeObject) == MeshState::LeftOut);
}

TEST_CASE(
    "[0004-CA-13] the state comes from the alpha channel of the texture, never from the mark of the holes") {
    // A texture with an alpha channel, all opaque and without holes, still cuts and blends.
    CHECK(StateWithoutData(0U, kAlphaChannel, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateWithoutData(0U, kAlphaChannelWithHoles, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateWithoutData(0U, kNoAlphaChannel, kWholeObject) == MeshState::Opaque);
    CHECK(StateWithoutData(0U, kMissingTexture, kWholeObject) == MeshState::Opaque);
}

TEST_CASE("[0004-CA-13] the letter R makes the mesh glow, whatever its texture and the alpha of the object") {
    CHECK(StateWithoutData(tags::kMaterialMayGlow, kNoAlphaChannel, kWholeObject) == MeshState::Glow);
    CHECK(StateWithoutData(tags::kMaterialMayGlow, kAlphaChannel, kWholeObject) == MeshState::Glow);
    CHECK(StateWithoutData(tags::kMaterialMayGlow, kNoAlphaChannel, 0.5F) == MeshState::Glow);
}

TEST_CASE("[0004-CA-13] an object below 0.99 of alpha cuts and blends every mesh that does not glow") {
    CHECK(StateWithoutData(0U, kNoAlphaChannel, 0.98F) == MeshState::CutAndBlend);
    CHECK(StateWithoutData(0U, kNoAlphaChannel, 0.2F) == MeshState::CutAndBlend);
    CHECK(StateWithoutData(0U, kNoAlphaChannel, 0.99F) == MeshState::Opaque);
    CHECK(StateWithoutData(0U, kAlphaChannel, 0.99F) == MeshState::CutAndBlend);
}

TEST_CASE("the marks N, S, DC and DT do not change the state, and DC and DT ask for a second copy") {
    constexpr std::uint32_t kOtherMarks = tags::kMaterialNoReflections | tags::kMaterialMovingTexture |
                                          tags::kMaterialBlackCopy | tags::kMaterialTexturedCopy;
    CHECK(StateWithoutData(kOtherMarks, kNoAlphaChannel, kWholeObject) == MeshState::Opaque);
    CHECK(StateWithoutData(kOtherMarks, kAlphaChannel, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateWithoutData(kOtherMarks | tags::kMaterialMayGlow, kNoAlphaChannel, kWholeObject) ==
          MeshState::Glow);

    CHECK(AsksForSecondCopy(tags::kMaterialBlackCopy));
    CHECK(AsksForSecondCopy(tags::kMaterialTexturedCopy));
    CHECK(AsksForSecondCopy(tags::kMaterialTexturedCopy | tags::kMaterialMayGlow));
    CHECK_FALSE(AsksForSecondCopy(0U));
    CHECK_FALSE(AsksForSecondCopy(tags::kMaterialMayGlow | tags::kMaterialHiddenInSomeDrawings |
                                  tags::kMaterialNoReflections | tags::kMaterialMovingTexture |
                                  tags::kMaterialHiddenMesh));
}

TEST_CASE("[0004-CA-13] each state is drawn as the table of the knowledge center says") {
    const ModelLighting viewer;

    const MeshMaterial opaque = DrawingOfMesh(MeshState::Opaque, viewer).material;
    CHECK(opaque.blending == Blending::None);
    CHECK_FALSE(opaque.twoSided);
    CHECK(opaque.writesDepth);
    CHECK(opaque.cut < 0.0F);

    const MeshMaterial cutAndBlend = DrawingOfMesh(MeshState::CutAndBlend, viewer).material;
    CHECK(cutAndBlend.blending == Blending::Alpha);
    CHECK(cutAndBlend.twoSided);
    CHECK(cutAndBlend.writesDepth);
    CHECK(cutAndBlend.cut == kCutAlpha);

    const MeshMaterial glow = DrawingOfMesh(MeshState::Glow, viewer).material;
    CHECK(glow.blending == Blending::Add);
    CHECK(glow.twoSided);
    CHECK_FALSE(glow.writesDepth);
    CHECK(glow.cut < 0.0F);
}

TEST_CASE("[0004-CA-13] the cut: the byte 63 goes, 64 stays, and 127 goes with the object at 0.5") {
    const MeshDrawing whole =
        DrawingOfMesh(StateWithoutData(0U, kAlphaChannel, kWholeObject), ObjectAlpha(kWholeObject));
    CHECK_FALSE(PixelStays(63, whole));
    CHECK(PixelStays(64, whole));
    CHECK(PixelStays(255, whole));

    const MeshDrawing half = DrawingOfMesh(StateWithoutData(0U, kAlphaChannel, 0.5F), ObjectAlpha(0.5F));
    CHECK_FALSE(PixelStays(127, half));
    CHECK(PixelStays(255, half));

    // A model without an alpha channel disappears whole with the object at 0.2.
    const MeshDrawing faded = DrawingOfMesh(StateWithoutData(0U, kNoAlphaChannel, 0.2F), ObjectAlpha(0.2F));
    CHECK_FALSE(PixelStays(255, faded));
}

// --- The light of the models -------------------------------------------------------------------------------

TEST_CASE("[0004-CA-21] the light of the models gives the factors of the knowledge center") {
    CheckNear(Factor(kModelLight, Vec3{0.0F, 0.0F, 1.0F}), 2.0F);
    CheckNear(Factor(kModelLight, Vec3{1.0F, 0.0F, 0.0F}), 1.44F);
    CheckNear(Factor(kModelLight, Vec3{0.0F, 1.0F, 0.0F}), 0.4F);
    CheckNear(Factor(kModelLight, Vec3{0.0F, 0.0F, -1.0F}), 0.2F);
    CheckNear(Factor(kModelLight, Vec3{0.6F, 0.0F, 0.8F}), 2.304F);
}

TEST_CASE("[0004-CA-21] the viewer lights a model as a monster of level 0 on a floor of 0.5") {
    const ModelLighting viewer;
    CHECK(kViewerBodyLight == 0.7F);
    CHECK(viewer.body == Vec3{0.7F, 0.7F, 0.7F});
    CHECK(viewer.glowStrength == 1.0F);
    CHECK(viewer.alpha == 1.0F);
    CHECK(viewer.lightOn);

    for (const MeshState state : {MeshState::Opaque, MeshState::CutAndBlend}) {
        const MeshLight light = DrawingOfMesh(state, viewer).light;
        CHECK(light.usesDirection);
        CHECK(light.alpha == 1.0F);
        // 0.7 × 1.44 = 1.008, cut to 1.
        CheckGray(VertexColor(light, Vec3{1.0F, 0.0F, 0.0F}), 1.0F);
        CheckGray(VertexColor(light, Vec3{0.0F, 1.0F, 0.0F}), 0.28F);
        CheckGray(VertexColor(light, Vec3{0.0F, 0.0F, -1.0F}), 0.14F);
    }
}

TEST_CASE("[0004-CA-21] the light of the body is cut to [0, 1] before the factor, in each color") {
    // An item on the floor: floor 0.9 and its own light 0.2. The GPU of the original gives 0.40; the old
    // count of the CPU, which cuts after the factor, would give 0.44.
    const MeshLight item = DrawingOfMesh(MeshState::Opaque, BodyLight(Vec3{1.1F, 1.1F, 1.1F})).light;
    CheckGray(VertexColor(item, Vec3{0.0F, 1.0F, 0.0F}), 0.4F);

    // A monster of level 2 on a floor of 0.5: (0.7, -0.1, -0.1), cut to (0.7, 0, 0), times 2.
    const MeshLight red = DrawingOfMesh(MeshState::Opaque, BodyLight(Vec3{0.7F, -0.1F, -0.1F})).light;
    const Vec3 top = VertexColor(red, Vec3{0.0F, 0.0F, 1.0F});
    CheckNear(top.x, 1.0F);
    CheckNear(top.y, 0.0F);
    CheckNear(top.z, 0.0F);

    // An "Elite" monster (level 1) on a floor of 0.3: -0.1, black in any normal.
    const MeshLight elite = DrawingOfMesh(MeshState::CutAndBlend, BodyLight(Vec3{-0.1F, -0.1F, -0.1F})).light;
    CheckGray(VertexColor(elite, Vec3{0.0F, 0.0F, 1.0F}), 0.0F);
    CheckGray(VertexColor(elite, Vec3{1.0F, 0.0F, 0.0F}), 0.0F);
}

TEST_CASE(
    "[0004-CA-21] the glow is the light of the body times its strength, without the factor, with alpha 1") {
    const MeshLight viewerGlow = DrawingOfMesh(MeshState::Glow, ObjectAlpha(0.5F)).light;
    CHECK_FALSE(viewerGlow.usesDirection);
    CHECK(viewerGlow.alpha == 1.0F);
    CheckGray(VertexColor(viewerGlow, Vec3{0.0F, 0.0F, -1.0F}), 0.7F);
    CheckGray(VertexColor(viewerGlow, Vec3{0.0F, 0.0F, 1.0F}), 0.7F);

    // A floor of 0.7 and a strength of 0.6: the texture times 0.42 is added to the image.
    ModelLighting dim = BodyLight(Vec3{0.7F, 0.7F, 0.7F});
    dim.glowStrength = 0.6F;
    CheckGray(VertexColor(DrawingOfMesh(MeshState::Glow, dim).light, Vec3{0.0F, 1.0F, 0.0F}), 0.42F);

    // An item under the mouse: 0.5 + 1.5 = 2.0, cut to 1.
    CheckGray(VertexColor(DrawingOfMesh(MeshState::Glow, BodyLight(Vec3{2.0F, 2.0F, 2.0F})).light,
                          Vec3{0.0F, 1.0F, 0.0F}),
              1.0F);
}

TEST_CASE("[0004-CA-21] with the light of the object off, the color is the light of the body in any normal") {
    ModelLighting off;
    off.lightOn = false;
    for (const MeshState state : {MeshState::Opaque, MeshState::CutAndBlend, MeshState::Glow}) {
        const MeshLight light = DrawingOfMesh(state, off).light;
        CHECK_FALSE(light.usesDirection);
        CheckGray(VertexColor(light, Vec3{1.0F, 0.0F, 0.0F}), 0.7F);
        CheckGray(VertexColor(light, Vec3{0.0F, 1.0F, 0.0F}), 0.7F);
        CheckGray(VertexColor(light, Vec3{0.0F, 0.0F, -1.0F}), 0.7F);
    }
}

TEST_CASE("the alpha of the vertex is the alpha of the object in the meshes that do not glow") {
    CHECK(DrawingOfMesh(MeshState::Opaque, ObjectAlpha(0.995F)).light.alpha == 0.995F);
    CHECK(DrawingOfMesh(MeshState::CutAndBlend, ObjectAlpha(0.5F)).light.alpha == 0.5F);
    CHECK(DrawingOfMesh(MeshState::Glow, ObjectAlpha(0.5F)).light.alpha == 1.0F);
}

// --- The drawing with the data (CA-10 of slice 6) ----------------------------------------------------------

// Some monsters of the data file, by their numbers on the server (the spec of the animations, section 8.2).
constexpr std::uint16_t kBullFighter = 0;
constexpr std::uint16_t kHound = 1;
constexpr std::uint16_t kEliteBullFighter = 4;
constexpr std::uint16_t kSkeleton = 14;
constexpr std::uint16_t kIceMonster = 22;
constexpr std::uint16_t kIceQueen = 25;
constexpr std::uint16_t kGoblin = 26;
constexpr std::uint16_t kBeetleMonster = 28;
constexpr std::uint16_t kEliteGoblin = 33;

// The normals of the vectors of the knowledge center: toward the light above, on the side, and below.
constexpr Vec3 kUp{0.0F, 0.0F, 1.0F};
constexpr Vec3 kSide{0.0F, 1.0F, 0.0F};
constexpr Vec3 kDown{0.0F, 0.0F, -1.0F};

const Monster& MonsterNumbered(const CharactersData& data, std::uint16_t number) {
    return data.monsters[repository_characters::MonsterIndex(data, number)];
}

// What the data of a monster decide of its meshes, as the game passes them to the drawing.
MeshesOfData MeshesOf(const Monster& monster) {
    return mu::characters::MeshesOfMonster(monster);
}

// The lighting of a monster in the viewer, from its data, as the viewer makes it.
ModelLighting LightingOf(const Monster& monster) {
    const std::optional<ModelLighting> lighting =
        ViewerMonsterLighting(monster.lookLevel, GlowStrengthOfMonster(monster));
    REQUIRE(lighting.has_value());
    return *lighting;
}

TEST_CASE("[0006-CA-10] the hidden mesh of the data is left out of the drawing, before the glow") {
    const CharactersData data = repository_characters::RepositoryData();
    // The Bull Fighter hides its helmet and the Hound its head, both the mesh 0; the Elite Bull Fighter, with
    // the same model, shows the helmet (the spec of the animations, section 8.4).
    for (const std::uint16_t number : {kBullFighter, kHound}) {
        CAPTURE(number);
        const MeshesOfData meshes = MeshesOf(MonsterNumbered(data, number));
        CHECK(StateOfMesh(RealMesh(0), kWholeObject, meshes) == MeshState::LeftOut);
        CHECK(StateOfMesh(RealMesh(0, 0U, kAlphaChannel), kWholeObject, meshes) == MeshState::LeftOut);
        CHECK(StateOfMesh(RealMesh(1), kWholeObject, meshes) == MeshState::Opaque);
        CHECK(StateOfMesh(RealMesh(1, 0U, kAlphaChannel), kWholeObject, meshes) == MeshState::CutAndBlend);
    }
    CHECK(StateOfMesh(RealMesh(0), kWholeObject, MeshesOf(MonsterNumbered(data, kEliteBullFighter))) ==
          MeshState::Opaque);

    // Out of the drawing comes first: the hidden mesh does not glow, by the letter R or by the data.
    const MeshesOfData hidden{.hidden = 0, .glow = std::nullopt};
    CHECK(StateOfMesh(RealMesh(0, tags::kMaterialMayGlow), kWholeObject, hidden) == MeshState::LeftOut);
    CHECK(StateOfMesh(Mesh(0, 3), kWholeObject, MeshesOfData{.hidden = 0, .glow = 3}) == MeshState::LeftOut);
    // The hidden mesh is the one at that place in the model, whatever the index of its texture.
    CHECK(StateOfMesh(Mesh(0, 1), kWholeObject, hidden) == MeshState::LeftOut);
    CHECK(StateOfMesh(Mesh(1, 0), kWholeObject, hidden) == MeshState::Opaque);
}

TEST_CASE("[0006-CA-10] the glow mesh of the data is added to the image, with the strength of the data") {
    const CharactersData data = repository_characters::RepositoryData();
    // The Beetle Monster adds its mesh 1, the Ice Monster its mesh 0 and the Ice Queen its mesh 2, each with
    // the strength 1 (the spec of the light, section 6.1).
    struct Glowing {
        std::uint16_t number = 0;
        std::size_t mesh = 0;
    };
    for (const Glowing glowing :
         {Glowing{.number = kBeetleMonster, .mesh = 1}, Glowing{.number = kIceMonster, .mesh = 0},
          Glowing{.number = kIceQueen, .mesh = 2}}) {
        CAPTURE(glowing.number);
        const Monster& monster = MonsterNumbered(data, glowing.number);
        const MeshesOfData meshes = MeshesOf(monster);
        for (std::size_t index = 0; index < 4; ++index) {
            CAPTURE(index);
            CHECK(StateOfMesh(RealMesh(index), kWholeObject, meshes) ==
                  (index == glowing.mesh ? MeshState::Glow : MeshState::Opaque));
        }
        // The glow wins over the alpha channel and over an object that fades.
        CHECK(StateOfMesh(RealMesh(glowing.mesh, 0U, kAlphaChannel), 0.5F, meshes) == MeshState::Glow);

        const ModelLighting lighting = LightingOf(monster);
        CHECK(lighting.glowStrength == 1.0F);
        const MeshDrawing glow = DrawingOfMesh(MeshState::Glow, lighting);
        CHECK(glow.material.blending == Blending::Add);
        CHECK_FALSE(glow.material.writesDepth);
        CHECK_FALSE(glow.light.usesDirection);
        CHECK(glow.light.alpha == 1.0F);
    }

    // The vectors of the knowledge center: the Beetle Monster (level 0) on a floor of 0.5 adds the texture
    // times 0.7 × 1, and times 0.7 × 0.05 = 0.035 with the strength of after a fade-in.
    const Monster& beetle = MonsterNumbered(data, kBeetleMonster);
    CheckGray(VertexColor(DrawingOfMesh(MeshState::Glow, LightingOf(beetle)).light, kSide), 0.7F);
    const std::optional<ModelLighting> faded = ViewerMonsterLighting(beetle.lookLevel, 0.05F);
    REQUIRE(faded.has_value());
    CheckGray(VertexColor(DrawingOfMesh(MeshState::Glow, *faded).light, kSide), 0.035F);

    // A monster without a glow mesh keeps the strength 1 (section 6.1), and the Skeleton, whose body is drawn
    // over the pose of the player, has neither a hidden nor a glowing mesh (the spec of the animations,
    // section 8.5).
    CHECK(GlowStrengthOfMonster(MonsterNumbered(data, kGoblin)) == 1.0F);
    const Monster& skeleton = MonsterNumbered(data, kSkeleton);
    CHECK(GlowStrengthOfMonster(skeleton) == 1.0F);
    CHECK_FALSE(MeshesOf(skeleton).hidden.has_value());
    CHECK_FALSE(MeshesOf(skeleton).glow.has_value());

    // The glow mesh is the mesh whose texture has that index (section 6).
    const MeshesOfData glowing{.hidden = std::nullopt, .glow = 2};
    CHECK(StateOfMesh(Mesh(0, 2), kWholeObject, glowing) == MeshState::Glow);
    CHECK(StateOfMesh(Mesh(2, 0), kWholeObject, glowing) == MeshState::Opaque);
    // The letter R still makes its mesh glow, and without data only the letter R does.
    CHECK(StateOfMesh(RealMesh(1, tags::kMaterialMayGlow), kWholeObject, glowing) == MeshState::Glow);
    for (std::size_t index = 0; index < 4; ++index) {
        CAPTURE(index);
        CHECK(StateOfMesh(RealMesh(index), kWholeObject, kNoData) == MeshState::Opaque);
    }
}

TEST_CASE(
    "[0006-CA-10] the light of the body of a monster is the floor of 0.5 plus the light of its look level") {
    // The lights of the look levels that the monsters use (the spec of the light, section 3), the same in the
    // three colors. The levels 2 and 4 have lights of other colors, which no monster of the data uses.
    CHECK(kViewerFloorLight == 0.5F);
    const std::optional<Vec3> level0 = LightOfLookLevel(0);
    const std::optional<Vec3> level1 = LightOfLookLevel(1);
    const std::optional<Vec3> level3 = LightOfLookLevel(3);
    REQUIRE(level0.has_value());
    REQUIRE(level1.has_value());
    REQUIRE(level3.has_value());
    CheckGray(*level0, 0.2F);
    CheckGray(*level1, -0.4F);
    CheckGray(*level3, 1.5F);
    CHECK_FALSE(LightOfLookLevel(2).has_value());
    CHECK_FALSE(LightOfLookLevel(4).has_value());
    CHECK_FALSE(ViewerMonsterLighting(2, 1.0F).has_value());

    const CharactersData data = repository_characters::RepositoryData();
    // A monster of level 0, as the Goblin: 0.5 + 0.2 = 0.7, the light of a loose model.
    const ModelLighting goblin = LightingOf(MonsterNumbered(data, kGoblin));
    CheckGray(goblin.body, 0.7F);
    CheckGray(goblin.body, kViewerBodyLight);

    // The Ice Queen (level 3): 0.5 + 1.5 = 2.0, cut to 1 before the factor, and its mesh 2 adds the whole
    // texture (the spec of the light, sections 3, 4 and 6).
    const Monster& iceQueen = MonsterNumbered(data, kIceQueen);
    const ModelLighting queen = LightingOf(iceQueen);
    CheckGray(queen.body, 2.0F);
    CHECK(queen.alpha == 1.0F);
    CHECK(queen.lightOn);
    const MeshLight body =
        DrawingOfMesh(StateOfMesh(RealMesh(0), kWholeObject, MeshesOf(iceQueen)), queen).light;
    CHECK(body.usesDirection);
    CheckGray(VertexColor(body, kUp), 1.0F);
    CheckGray(VertexColor(body, kSide), 0.4F);
    const MeshLight glow =
        DrawingOfMesh(StateOfMesh(RealMesh(2), kWholeObject, MeshesOf(iceQueen)), queen).light;
    CheckGray(VertexColor(glow, kDown), 1.0F);

    // The Elite Goblin (level 1): 0.5 − 0.4 = 0.1, which gives 0.1 × 2.0 = 0.2 on top.
    const ModelLighting elite = LightingOf(MonsterNumbered(data, kEliteGoblin));
    CheckGray(elite.body, 0.1F);
    const MeshLight dark = DrawingOfMesh(MeshState::Opaque, elite).light;
    CheckGray(VertexColor(dark, kUp), 0.2F);
    CheckGray(VertexColor(dark, kSide), 0.04F);
}

TEST_CASE("[0006-CA-10] a character is lit as the own player, with the light (1, 1, 1)") {
    CHECK(kOwnPlayerLight == Vec3{1.0F, 1.0F, 1.0F});
    const ModelLighting player = ViewerCharacterLighting(false, 0, 0.0F);
    CHECK(player.body == Vec3{1.0F, 1.0F, 1.0F});
    CHECK(player.glowStrength == 1.0F);
    CHECK(player.alpha == 1.0F);
    CHECK(player.lightOn);

    // The vectors of the knowledge center: 1.44 cut to 1 toward the light, and 0.4 on the side.
    const MeshLight light = DrawingOfMesh(MeshState::Opaque, player).light;
    CheckGray(VertexColor(light, Vec3{1.0F, 0.0F, 0.0F}), 1.0F);
    CheckGray(VertexColor(light, kSide), 0.4F);

    // Without the pulse, the glow of a character keeps the strength 1 at any time.
    CHECK(ViewerCharacterLighting(false, 39, 0.275F).glowStrength == 1.0F);
}

TEST_CASE("[0006-CA-10] the glow of the hair pulses by the ticks and the part of the frame") {
    // Only the Dark Lord, and its evolution, have the mesh of the hair (the spec of the animations, section
    // 9).
    const CharactersData data = repository_characters::RepositoryData();
    for (const mu::characters::CharacterClass& characterClass : data.classes) {
        CAPTURE(characterClass.id);
        CHECK(characterClass.hairPulse == (characterClass.id == std::string_view{"dark-lord"}));
    }

    // 0.7 + 0.1 × sin(0.001 × t), with t in milliseconds: 40 for each tick, and the part of the frame between
    // two ticks. t = 0 ms gives 0.7; t = 1,571 ms, 39 ticks and 0.275, gives 0.8; and t = 4,712 ms, 117 ticks
    // and 0.8, gives 0.6.
    CheckNear(HairGlowStrength(0, 0.0F), 0.7F);
    CheckNear(HairGlowStrength(39, 0.275F), 0.8F);
    CheckNear(HairGlowStrength(117, 0.8F), 0.6F);
    // Where the pulse falls the fastest: t = 3,141.6 ms, 78 ticks and 0.54, gives 0.7; without the part of
    // the frame, t would be 3,120 ms, and the strength 0.702. A tick later, t = 3,181.6 ms gives 0.696.
    CheckNear(HairGlowStrength(78, 0.54F), 0.7F);
    CheckNear(HairGlowStrength(79, 0.54F), 0.696F);

    // On the Dark Lord, the hair (the letter R of the texture of the mesh 1 of the head) adds its texture
    // times the strength, with the light 1 of the own player; the other meshes keep that light.
    const ModelLighting pulsing = ViewerCharacterLighting(true, 39, 0.275F);
    CheckGray(pulsing.body, 1.0F);
    CheckNear(pulsing.glowStrength, 0.8F);
    const MeshLight hair =
        DrawingOfMesh(StateOfMesh(RealMesh(1, tags::kMaterialMayGlow), kWholeObject, kNoData), pulsing).light;
    CheckGray(VertexColor(hair, kSide), 0.8F);
    CheckGray(
        VertexColor(DrawingOfMesh(MeshState::Glow, ViewerCharacterLighting(true, 117, 0.8F)).light, kSide),
        0.6F);
    CheckGray(
        VertexColor(DrawingOfMesh(MeshState::Glow, ViewerCharacterLighting(true, 0, 0.0F)).light, kSide),
        0.7F);
    CheckGray(DrawingOfMesh(MeshState::Opaque, pulsing).light.color, 1.0F);
}

} // namespace
