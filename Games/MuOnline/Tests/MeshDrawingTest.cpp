// The state of each mesh (CA-13) and the light of the models (CA-21) in the Classic look, with the vectors of
// the knowledge center: its spec of the light and materials of the models (luz-e-materiais-dos-modelos.md,
// section "Vetores", and the tables of sections 5 to 7) and the tables of the plan of slice 4 ("O estado de
// cada malha" and "A luz do modelo"). The colors follow the formula of the engine for a vertex
// (Nexum/Render/SceneList.hpp), worked out on the CPU; Engine/Render/Tests/SceneDrawTest.cpp proves that the
// GPU draws the same.
#include <algorithm>
#include <cmath>
#include <cstdint>

#include <doctest/doctest.h>

#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Assets/MeshDrawing.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace {

using mu::assets::AsksForSecondCopy;
using mu::assets::DrawingOfMesh;
using mu::assets::kCutAlpha;
using mu::assets::kModelLight;
using mu::assets::kViewerBodyLight;
using mu::assets::MeshDrawing;
using mu::assets::MeshState;
using mu::assets::MeshTexture;
using mu::assets::ModelLighting;
using mu::assets::StateOfMesh;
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
    CHECK(StateOfMesh(tags::kMaterialHiddenMesh, kMissingTexture, kWholeObject) == MeshState::LeftOut);
    CHECK(StateOfMesh(tags::kMaterialHiddenInSomeDrawings, kNoAlphaChannel, kWholeObject) ==
          MeshState::LeftOut);
    CHECK(StateOfMesh(tags::kMaterialHiddenInSomeDrawings, kAlphaChannel, kWholeObject) ==
          MeshState::LeftOut);
    // hid_R.jpg has both marks, and the glow does not bring the mesh back.
    CHECK(StateOfMesh(tags::kMaterialHiddenMesh | tags::kMaterialMayGlow, kMissingTexture, kWholeObject) ==
          MeshState::LeftOut);
    CHECK(StateOfMesh(tags::kMaterialHiddenInSomeDrawings | tags::kMaterialMayGlow, kNoAlphaChannel,
                      kWholeObject) == MeshState::LeftOut);
}

TEST_CASE(
    "[0004-CA-13] the state comes from the alpha channel of the texture, never from the mark of the holes") {
    // A texture with an alpha channel, all opaque and without holes, still cuts and blends.
    CHECK(StateOfMesh(0U, kAlphaChannel, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateOfMesh(0U, kAlphaChannelWithHoles, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateOfMesh(0U, kNoAlphaChannel, kWholeObject) == MeshState::Opaque);
    CHECK(StateOfMesh(0U, kMissingTexture, kWholeObject) == MeshState::Opaque);
}

TEST_CASE("[0004-CA-13] the letter R makes the mesh glow, whatever its texture and the alpha of the object") {
    CHECK(StateOfMesh(tags::kMaterialMayGlow, kNoAlphaChannel, kWholeObject) == MeshState::Glow);
    CHECK(StateOfMesh(tags::kMaterialMayGlow, kAlphaChannel, kWholeObject) == MeshState::Glow);
    CHECK(StateOfMesh(tags::kMaterialMayGlow, kNoAlphaChannel, 0.5F) == MeshState::Glow);
}

TEST_CASE("[0004-CA-13] an object below 0.99 of alpha cuts and blends every mesh that does not glow") {
    CHECK(StateOfMesh(0U, kNoAlphaChannel, 0.98F) == MeshState::CutAndBlend);
    CHECK(StateOfMesh(0U, kNoAlphaChannel, 0.2F) == MeshState::CutAndBlend);
    CHECK(StateOfMesh(0U, kNoAlphaChannel, 0.99F) == MeshState::Opaque);
    CHECK(StateOfMesh(0U, kAlphaChannel, 0.99F) == MeshState::CutAndBlend);
}

TEST_CASE("the marks N, S, DC and DT do not change the state, and DC and DT ask for a second copy") {
    constexpr std::uint32_t kOtherMarks = tags::kMaterialNoReflections | tags::kMaterialMovingTexture |
                                          tags::kMaterialBlackCopy | tags::kMaterialTexturedCopy;
    CHECK(StateOfMesh(kOtherMarks, kNoAlphaChannel, kWholeObject) == MeshState::Opaque);
    CHECK(StateOfMesh(kOtherMarks, kAlphaChannel, kWholeObject) == MeshState::CutAndBlend);
    CHECK(StateOfMesh(kOtherMarks | tags::kMaterialMayGlow, kNoAlphaChannel, kWholeObject) ==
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
        DrawingOfMesh(StateOfMesh(0U, kAlphaChannel, kWholeObject), ObjectAlpha(kWholeObject));
    CHECK_FALSE(PixelStays(63, whole));
    CHECK(PixelStays(64, whole));
    CHECK(PixelStays(255, whole));

    const MeshDrawing half = DrawingOfMesh(StateOfMesh(0U, kAlphaChannel, 0.5F), ObjectAlpha(0.5F));
    CHECK_FALSE(PixelStays(127, half));
    CHECK(PixelStays(255, half));

    // A model without an alpha channel disappears whole with the object at 0.2.
    const MeshDrawing faded = DrawingOfMesh(StateOfMesh(0U, kNoAlphaChannel, 0.2F), ObjectAlpha(0.2F));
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

} // namespace
