#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/PlatformInfo.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/DrawList.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuBackend.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Dot;
using nexum::core::Image;
using nexum::core::LookAt;
using nexum::core::Mat4;
using nexum::core::Orthographic;
using nexum::core::ProjectPoint;
using nexum::core::Rgba8;
using nexum::core::TransformDirection;
using nexum::core::TransformPoint;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::core::Vec4;
using nexum::platform::CurrentOperatingSystem;
using nexum::platform::VideoSystem;
using nexum::render::Blending;
using nexum::render::Blit;
using nexum::render::ClipRect;
using nexum::render::DrawList;
using nexum::render::FrameStats;
using nexum::render::GpuBackend;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::kFrameStatsEnabled;
using nexum::render::MeshDraw;
using nexum::render::MeshHandle;
using nexum::render::MeshLight;
using nexum::render::MeshMaterial;
using nexum::render::MeshStore;
using nexum::render::MeshVertex;
using nexum::render::OffscreenTarget;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::PaletteBone;
using nexum::render::PassStats;
using nexum::render::PreferredBackends;
using nexum::render::SceneLight;
using nexum::render::SceneList;
using nexum::render::TargetSize;
using nexum::render::TextureHandle;
using nexum::render::TextureStore;
using nexum::render::ToString;
using nexum::render_tests::CheckSameImage;
using nexum::render_tests::CheckSimilarImage;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::StartGpu;
using nexum::render_tests::StartVideo;

namespace {

// Not square, so a swap of width and height shows up.
constexpr TargetSize kTargetSize{.width = 64, .height = 48};
constexpr Rgba8 kBackground{.r = 12, .g = 34, .b = 56, .a = 255};

// The camera of most scenes: one unit of the world is one pixel, with x to the right and y up, from the
// bottom-left corner of the target; the eye looks down -Z from the origin.
Mat4 PixelCamera() {
    return Orthographic(0.0F, static_cast<float>(kTargetSize.width), 0.0F,
                        static_cast<float>(kTargetSize.height), 1.0F, 101.0F) *
           LookAt(Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
}

// The same scale, but the camera turned a quarter turn around the direction it looks: from the center of the
// target, with +X up on the screen and -Y to the right. It sees x from 8 to 56 and y from -8 to 56.
Mat4 TurnedCamera() {
    return Orthographic(-32.0F, 32.0F, -24.0F, 24.0F, 1.0F, 101.0F) *
           LookAt(Vec3{32.0F, 24.0F, 0.0F}, Vec3{32.0F, 24.0F, -1.0F}, Vec3{1.0F, 0.0F, 0.0F});
}

// The order of the corners of a square as seen from +Z, where the camera is: counterclockwise is its front.
enum class Winding : std::uint8_t { Counterclockwise, Clockwise };

// A square in a plane of constant z, with its sides along x and y, filled with one color and drawn as its
// material says. With the corners on whole pixels, every pixel is either inside or outside: no edge passes
// through the center of a pixel.
struct Square {
    float left = 0.0F;
    float bottom = 0.0F;
    float right = 0.0F;
    float top = 0.0F;
    float z = 0.0F;
    Rgba8 color;
    Winding winding = Winding::Counterclockwise;
    MeshMaterial material;
};

// The corners from the bottom-left, counterclockwise seen from +Z, and the corners of its two triangles.
std::vector<Vec3> Corners(const Square& square) {
    return {Vec3{square.left, square.bottom, square.z}, Vec3{square.right, square.bottom, square.z},
            Vec3{square.right, square.top, square.z}, Vec3{square.left, square.top, square.z}};
}

std::vector<std::uint32_t> TriangleCorners(Winding winding) {
    if (winding == Winding::Counterclockwise) {
        return {0, 1, 2, 0, 2, 3};
    }
    return {0, 2, 1, 0, 3, 2};
}

// --- The bones -------------------------------------------------------------------------------------------
// The bones of these tests move and turn by quarter turns, with every value exact, so a square stays aligned
// to the pixels and keeps the side it shows to the camera.

Mat4 Moved(const Vec3& offset) {
    Mat4 matrix{1.0F};
    matrix[3] = Vec4{offset, 1.0F};
    return matrix;
}

// A quarter turn around Z, counterclockwise seen from +Z ((x, y) becomes (-y, x)), and then a move.
Mat4 TurnedAroundZ(const Vec3& offset) {
    Mat4 matrix = Moved(offset);
    matrix[0] = Vec4{0.0F, 1.0F, 0.0F, 0.0F};
    matrix[1] = Vec4{-1.0F, 0.0F, 0.0F, 0.0F};
    return matrix;
}

// A quarter turn around X that takes +Z to +Y and +Y to -Z, and then a move, which a normal never takes.
Mat4 TurnedAroundX(const Vec3& offset) {
    Mat4 matrix = Moved(offset);
    matrix[1] = Vec4{0.0F, 0.0F, -1.0F, 0.0F};
    matrix[2] = Vec4{0.0F, 1.0F, 0.0F, 0.0F};
    return matrix;
}

// The bone of the palette, as Engine/Animation writes it: the three rows of the matrix, one after the other.
PaletteBone ToPaletteBone(const Mat4& matrix) {
    PaletteBone bone;
    constexpr std::size_t kColumns = 4;
    for (std::size_t row = 0; row < 3; ++row) {
        for (std::size_t column = 0; column < kColumns; ++column) {
            bone.rows[(row * kColumns) + column] =
                matrix[static_cast<Mat4::length_type>(column)][static_cast<Mat4::length_type>(row)];
        }
    }
    return bone;
}

// The square where a bone puts it, on the CPU.
Square Placed(const Square& square, const Mat4& bone) {
    const Vec3 corner = TransformPoint(bone, Vec3{square.left, square.bottom, square.z});
    const Vec3 opposite = TransformPoint(bone, Vec3{square.right, square.top, square.z});
    Square placed = square;
    placed.left = std::min(corner.x, opposite.x);
    placed.right = std::max(corner.x, opposite.x);
    placed.bottom = std::min(corner.y, opposite.y);
    placed.top = std::max(corner.y, opposite.y);
    placed.z = corner.z;
    return placed;
}

// --- The light and the texture on the CPU ----------------------------------------------------------------

// The factor of the direction for a normal that its bone has turned: max(scale × (N · L) + offset, minimum).
float LightFactor(const SceneLight& light, const Vec3& normal) {
    return std::max((light.scale * Dot(normal, light.direction)) + light.offset, light.minimum);
}

float Cut(float value) {
    return std::clamp(value, 0.0F, 1.0F);
}

// The color of a vertex: the light of the mesh cut to [0, 1], then times the factor, then cut again.
Vec3 VertexColor(const SceneLight& scene, const MeshLight& mesh, const Vec3& normal) {
    Vec3 color{Cut(mesh.color.x), Cut(mesh.color.y), Cut(mesh.color.z)};
    if (mesh.usesDirection) {
        const float factor = LightFactor(scene, normal);
        color = Vec3{Cut(color.x * factor), Cut(color.y * factor), Cut(color.z * factor)};
    }
    return color;
}

std::uint8_t LitChannel(std::uint8_t texel, float light) {
    return static_cast<std::uint8_t>(std::lround(static_cast<float>(texel) * light));
}

// A texel times the color and the alpha of its vertices.
Rgba8 Lit(Rgba8 texel, const Vec3& color, float alpha) {
    return Rgba8{.r = LitChannel(texel.r, color.x),
                 .g = LitChannel(texel.g, color.y),
                 .b = LitChannel(texel.b, color.z),
                 .a = LitChannel(texel.a, alpha)};
}

// The nearest texel, with the texture repeated beyond 0 and 1; V = 0 is the top row of the image.
Rgba8 Texel(const Image& image, const Vec2& uv) {
    const auto inside = [](float value) { return value - std::floor(value); };
    const auto column = static_cast<std::uint32_t>(inside(uv.x) * static_cast<float>(image.Width()));
    const auto row = static_cast<std::uint32_t>(inside(uv.y) * static_cast<float>(image.Height()));
    return image.At(column, row);
}

// --- The same scene on the CPU ---------------------------------------------------------------------------

// Where a point of the world lands on the target, in pixels from the top-left corner, and its depth.
Vec3 OnTarget(const Mat4& viewProjection, const Vec3& point) {
    const Vec3 clip = ProjectPoint(viewProjection, point);
    return Vec3{(clip.x + 1.0F) / 2.0F * static_cast<float>(kTargetSize.width),
                (1.0F - clip.y) / 2.0F * static_cast<float>(kTargetSize.height), clip.z};
}

// Whether the first triangle turns counterclockwise on the screen, where y goes up and the target's rows go
// down.
bool FacesTheCamera(const Mat4& viewProjection, const Square& square) {
    const std::vector<Vec3> corners = Corners(square);
    const std::vector<std::uint32_t> order = TriangleCorners(square.winding);
    const Vec3 first = OnTarget(viewProjection, corners[order[0]]);
    const Vec3 second = OnTarget(viewProjection, corners[order[1]]);
    const Vec3 third = OnTarget(viewProjection, corners[order[2]]);
    const float turn =
        ((second.x - first.x) * (third.y - first.y)) - ((second.y - first.y) * (third.x - first.x));
    return turn < 0.0F;
}

std::uint8_t MixedChannel(std::uint8_t pixel, std::uint8_t target, float alpha) {
    return static_cast<std::uint8_t>(
        std::lround((static_cast<float>(pixel) * alpha) + (static_cast<float>(target) * (1.0F - alpha))));
}

std::uint8_t AddedChannel(std::uint8_t pixel, std::uint8_t target) {
    return static_cast<std::uint8_t>(std::min(255, int{pixel} + int{target}));
}

// The color a pixel of a mesh leaves on the target. A mesh that blends keeps the alpha of the target.
Rgba8 Blended(Blending blending, Rgba8 pixel, Rgba8 target) {
    switch (blending) {
    case Blending::Alpha: {
        const float alpha = static_cast<float>(pixel.a) / 255.0F;
        return Rgba8{.r = MixedChannel(pixel.r, target.r, alpha),
                     .g = MixedChannel(pixel.g, target.g, alpha),
                     .b = MixedChannel(pixel.b, target.b, alpha),
                     .a = target.a};
    }
    case Blending::Add:
        return Rgba8{.r = AddedChannel(pixel.r, target.r),
                     .g = AddedChannel(pixel.g, target.g),
                     .b = AddedChannel(pixel.b, target.b),
                     .a = target.a};
    case Blending::None:
        break;
    }
    return pixel;
}

// Fills the pixels whose centers are inside each square that faces the camera (or that has both sides), in
// order, where the square is as near as what is there or nearer, blending as its material says; only the
// squares that write their depth change it. The depth starts at the far end, 1. The cut is left to the
// tests: they list only the squares whose pixels it keeps.
Image ExpectedScene(const Mat4& viewProjection, std::span<const Square> squares) {
    Image expected(kTargetSize.width, kTargetSize.height, kBackground);
    std::vector<float> depth(std::size_t{kTargetSize.width} * kTargetSize.height, 1.0F);
    for (const Square& square : squares) {
        REQUIRE(static_cast<float>(square.color.a) / 255.0F > square.material.cut);
        if (!square.material.twoSided && !FacesTheCamera(viewProjection, square)) {
            continue;
        }
        const Vec3 corner = OnTarget(viewProjection, Vec3{square.left, square.bottom, square.z});
        const Vec3 opposite = OnTarget(viewProjection, Vec3{square.right, square.top, square.z});
        for (std::uint32_t y = 0; y < kTargetSize.height; ++y) {
            for (std::uint32_t x = 0; x < kTargetSize.width; ++x) {
                const float centerX = static_cast<float>(x) + 0.5F;
                const float centerY = static_cast<float>(y) + 0.5F;
                const bool inside =
                    centerX > std::min(corner.x, opposite.x) && centerX < std::max(corner.x, opposite.x) &&
                    centerY > std::min(corner.y, opposite.y) && centerY < std::max(corner.y, opposite.y);
                float& nearest = depth[(std::size_t{y} * kTargetSize.width) + x];
                if (inside && corner.z <= nearest) {
                    if (square.material.writesDepth) {
                        nearest = corner.z;
                    }
                    expected.At(x, y) = Blended(square.material.blending, square.color, expected.At(x, y));
                }
            }
        }
    }
    return expected;
}

// --- The scenes of the tests -----------------------------------------------------------------------------

// A square of a mesh: its corners in the space of the bone of its position, its normal in the space of the
// bone of its normal, and the U and V of its bottom-left and top-right corners (each of the other two takes
// the U of one and the V of the other). The color of the square is not used: the texture of its mesh gives
// it.
struct Part {
    Square square;
    std::uint16_t bone = 0;
    Vec3 normal{0.0F, 0.0F, 1.0F};
    std::uint16_t normalBone = 0;
    Vec2 uvBottomLeft{0.0F, 0.0F};
    Vec2 uvTopRight{0.0F, 0.0F};
};

// A mesh of a scene: its squares, its texture, where its bones start in the palette, and its light.
struct TestMesh {
    std::vector<Part> parts;
    Image texture;
    std::uint32_t firstBone = 0;
    MeshLight light;
};

// The bones of the palette as matrices, the light of the scene and its meshes.
struct TestScene {
    std::vector<Mat4> bones;
    SceneLight light;
    std::vector<TestMesh> meshes;
};

Image OneColor(Rgba8 color) {
    return Image(1, 1, color);
}

Part FlatPart(const Square& square, std::uint16_t bone) {
    return Part{.square = square,
                .bone = bone,
                .normal = Vec3{0.0F, 0.0F, 1.0F},
                .normalBone = bone,
                .uvBottomLeft = Vec2{0.0F, 0.0F},
                .uvTopRight = Vec2{0.0F, 0.0F}};
}

// A square with the same U and V at every corner and the given normal, in the space of `normalBone`.
Part LitPart(const Square& square, std::uint16_t bone, const Vec3& normal, std::uint16_t normalBone) {
    return Part{.square = square,
                .bone = bone,
                .normal = normal,
                .normalBone = normalBone,
                .uvBottomLeft = Vec2{0.0F, 0.0F},
                .uvTopRight = Vec2{0.0F, 0.0F}};
}

// The squares of the meshes where their bones put them, each with the color the GPU gives it: the texel at
// its U and V, the same at every corner, times the light of its vertices.
std::vector<Square> ExpectedSquares(const TestScene& scene) {
    std::vector<Square> squares;
    for (const TestMesh& mesh : scene.meshes) {
        for (const Part& part : mesh.parts) {
            REQUIRE(part.uvBottomLeft == part.uvTopRight);
            const Mat4& bone = scene.bones.at(mesh.firstBone + std::uint32_t{part.bone});
            const Mat4& normalBone = scene.bones.at(mesh.firstBone + std::uint32_t{part.normalBone});
            const Vec3 normal = TransformDirection(normalBone, part.normal);
            Square placed = Placed(part.square, bone);
            placed.color = Lit(Texel(mesh.texture, part.uvBottomLeft),
                               VertexColor(scene.light, mesh.light, normal), mesh.light.alpha);
            squares.push_back(placed);
        }
    }
    return squares;
}

// --- The scene on the GPU ---------------------------------------------------------------------------------

// The stores and the target of one test, created in the order the engine requires.
struct SceneSetup {
    MeshStore meshes;
    TextureStore textures;
    OffscreenTarget target;
};

// Room for every scene of the backend test, which draws them all on one target.
constexpr std::uint32_t kStoreRoom = 32;

SceneSetup MakeSetup(GpuDevice& device) {
    auto meshes = MeshStore::Create(device, kStoreRoom);
    REQUIRE_MESSAGE(meshes.has_value(), (meshes ? "" : meshes.error().message));
    auto textures = TextureStore::Create(device, kStoreRoom);
    REQUIRE_MESSAGE(textures.has_value(), (textures ? "" : textures.error().message));
    auto target = OffscreenTarget::Create(device, kTargetSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    return SceneSetup{std::move(*meshes), std::move(*textures), std::move(*target)};
}

// The squares become one mesh, four vertices each.
MeshHandle UploadParts(MeshStore& meshes, std::span<const Part> parts) {
    std::vector<MeshVertex> vertices;
    std::vector<std::uint32_t> indices;
    for (const Part& part : parts) {
        const auto first = static_cast<std::uint32_t>(vertices.size());
        const std::vector<Vec3> corners = Corners(part.square);
        const std::array<Vec2, 4> uvs{part.uvBottomLeft, Vec2{part.uvTopRight.x, part.uvBottomLeft.y},
                                      part.uvTopRight, Vec2{part.uvBottomLeft.x, part.uvTopRight.y}};
        for (std::size_t corner = 0; corner < corners.size(); ++corner) {
            vertices.push_back(MeshVertex{.position = corners[corner],
                                          .normal = part.normal,
                                          .uv = uvs.at(corner),
                                          .positionBone = part.bone,
                                          .normalBone = part.normalBone});
        }
        for (const std::uint32_t index : TriangleCorners(part.square.winding)) {
            indices.push_back(first + index);
        }
    }
    auto mesh = meshes.Upload(vertices, indices);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    return *mesh;
}

MeshHandle UploadSquare(MeshStore& meshes, const Square& square, std::uint16_t bone = 0) {
    const std::array parts{FlatPart(square, bone)};
    return UploadParts(meshes, parts);
}

TextureHandle UploadImage(TextureStore& textures, const Image& image) {
    auto texture = textures.Upload(image);
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    return *texture;
}

TextureHandle UploadColor(TextureStore& textures, Rgba8 color) {
    return UploadImage(textures, OneColor(color));
}

MeshDraw DrawOf(MeshHandle mesh, TextureHandle texture, std::uint32_t firstBone = 0,
                const MeshLight& light = MeshLight{}, const MeshMaterial& material = MeshMaterial{}) {
    return MeshDraw{
        .mesh = mesh, .texture = texture, .firstBone = firstBone, .light = light, .material = material};
}

// The square becomes a mesh at bone 0 of the list, with the texture and the material of the square, after the
// others.
void AddSquare(SceneSetup& setup, SceneList& list, const Square& square, TextureHandle texture,
               const MeshLight& light = MeshLight{}) {
    REQUIRE(
        list.Add(DrawOf(UploadSquare(setup.meshes, square), texture, 0, light, square.material)).has_value());
}

// Adds the bones to the list and checks where they start.
void AddBones(SceneList& list, std::span<const Mat4> matrices, std::uint32_t expectedFirst) {
    std::vector<PaletteBone> bones;
    for (const Mat4& matrix : matrices) {
        bones.push_back(ToPaletteBone(matrix));
    }
    const auto first = list.AddBones(bones);
    REQUIRE_MESSAGE(first.has_value(), (first ? "" : first.error().message));
    CHECK(*first == expectedFirst);
}

void AddIdentityBone(SceneList& list) {
    const std::array identity{Mat4{1.0F}};
    AddBones(list, identity, static_cast<std::uint32_t>(list.Bones().size()));
}

// Each square becomes a mesh with a texture of one pixel in its color, at the one bone of the list, the
// identity.
SceneList MakeScene(SceneSetup& setup, const Mat4& viewProjection, std::span<const Square> squares) {
    SceneList list(kBackground);
    list.SetViewProjection(viewProjection);
    AddIdentityBone(list);
    for (const Square& square : squares) {
        AddSquare(setup, list, square, UploadColor(setup.textures, square.color));
    }
    return list;
}

// The meshes, their textures, the bones and the light of a test scene, in a list.
SceneList MakeScene(SceneSetup& setup, const Mat4& viewProjection, const TestScene& scene) {
    SceneList list(kBackground);
    list.SetViewProjection(viewProjection);
    list.SetLight(scene.light);
    AddBones(list, scene.bones, 0);
    for (const TestMesh& mesh : scene.meshes) {
        const MeshDraw draw = DrawOf(UploadParts(setup.meshes, mesh.parts),
                                     UploadImage(setup.textures, mesh.texture), mesh.firstBone, mesh.light);
        REQUIRE(list.Add(draw).has_value());
    }
    return list;
}

Image DrawAndRead(SceneSetup& setup, const SceneList& list) {
    const auto drawn = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    auto image = setup.target.ReadImage();
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    return std::move(*image);
}

void DrawAndCheck(SceneSetup& setup, const Mat4& viewProjection, std::span<const Square> squares) {
    const SceneList list = MakeScene(setup, viewProjection, squares);
    CheckSameImage(DrawAndRead(setup, list), ExpectedScene(viewProjection, squares));
}

constexpr Rgba8 kRed{.r = 220, .g = 30, .b = 40, .a = 255};
constexpr Rgba8 kGreen{.r = 20, .g = 200, .b = 60, .a = 255};
constexpr Rgba8 kBlue{.r = 30, .g = 70, .b = 230, .a = 255};
constexpr Rgba8 kYellow{.r = 240, .g = 220, .b = 10, .a = 255};

// Four squares that overlap: the far one first, then the near one, then one between them, which hides under
// the near one and covers the far one; the last one goes past the right and bottom edges of the target.
const std::vector<Square> kOverlapping{
    {.left = 4,
     .bottom = 4,
     .right = 40,
     .top = 30,
     .z = -80,
     .color = kRed,
     .winding = Winding::Counterclockwise,
     .material = MeshMaterial{}},
    {.left = 20,
     .bottom = 10,
     .right = 56,
     .top = 40,
     .z = -10,
     .color = kGreen,
     .winding = Winding::Counterclockwise,
     .material = MeshMaterial{}},
    {.left = 10,
     .bottom = 20,
     .right = 30,
     .top = 44,
     .z = -40,
     .color = kBlue,
     .winding = Winding::Counterclockwise,
     .material = MeshMaterial{}},
    {.left = 50,
     .bottom = -6,
     .right = 70,
     .top = 12,
     .z = -60,
     .color = kYellow,
     .winding = Winding::Counterclockwise,
     .material = MeshMaterial{}},
};

Square SquareAt(float left, float bottom, float right, float top, float z) {
    return Square{.left = left,
                  .bottom = bottom,
                  .right = right,
                  .top = top,
                  .z = z,
                  .color = kBackground,
                  .winding = Winding::Counterclockwise,
                  .material = MeshMaterial{}};
}

// Two models in one palette. The first has three bones: its first square stays at the identity, the second is
// moved by bone 1, and the third is turned a quarter turn around Z and moved by bone 2. The second model has
// its own two bones after them, from bone 3 of the palette: its square is on its bone 1, which is bone 4 of
// the palette, and would land elsewhere on bone 1 of the palette.
TestScene BonesScene() {
    return TestScene{.bones = {Mat4{1.0F}, Moved(Vec3{20.0F, 6.0F, 0.0F}),
                               TurnedAroundZ(Vec3{44.0F, 2.0F, 0.0F}), Mat4{1.0F},
                               Moved(Vec3{2.0F, 30.0F, -20.0F})},
                     .light = SceneLight{},
                     .meshes = {TestMesh{.parts = {FlatPart(SquareAt(4, 4, 14, 10, -50), 0),
                                                   FlatPart(SquareAt(4, 4, 14, 10, -40), 1),
                                                   FlatPart(SquareAt(0, 0, 10, 6, -30), 2)},
                                         .texture = OneColor(kRed),
                                         .firstBone = 0,
                                         .light = MeshLight{}},
                                TestMesh{.parts = {FlatPart(SquareAt(10, 4, 30, 12, -60), 1)},
                                         .texture = OneColor(kGreen),
                                         .firstBone = 3,
                                         .light = MeshLight{}}}};
}

void CheckBonesScene(SceneSetup& setup) {
    const TestScene scene = BonesScene();
    const SceneList list = MakeScene(setup, PixelCamera(), scene);
    CheckSameImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), ExpectedSquares(scene)));
}

// A texture of 4 x 4 texels, each of its own color.
Image FourByFour() {
    Image image(4, 4);
    for (std::uint32_t row = 0; row < 4; ++row) {
        for (std::uint32_t column = 0; column < 4; ++column) {
            image.At(column, row) = Rgba8{.r = static_cast<std::uint8_t>(10 + (column * 60)),
                                          .g = static_cast<std::uint8_t>(10 + (row * 60)),
                                          .b = 128,
                                          .a = 255};
        }
    }
    return image;
}

// Two squares with the same U and V at every corner: (0.30, 0.80), the texel of column 1 and row 3, and
// (1.30, -0.20), the same texel when the texture repeats. A filter that mixes texels, or a texture that stops
// at its edges, gives other colors.
TestScene SampledScene() {
    Part first = FlatPart(SquareAt(4, 4, 12, 12, -50), 0);
    first.uvBottomLeft = first.uvTopRight = Vec2{0.30F, 0.80F};
    Part repeated = FlatPart(SquareAt(16, 4, 24, 12, -50), 0);
    repeated.uvBottomLeft = repeated.uvTopRight = Vec2{1.30F, -0.20F};
    return TestScene{
        .bones = {Mat4{1.0F}},
        .light = SceneLight{},
        .meshes = {TestMesh{
            .parts = {first, repeated}, .texture = FourByFour(), .firstBone = 0, .light = MeshLight{}}}};
}

// A square of 8 x 8 pixels with U from 0 to 2 left to right and V from 0 to 2 top to bottom: the texture
// twice in each direction, upright, one texel per pixel.
constexpr std::uint32_t kTiledLeft = 40;
constexpr std::uint32_t kTiledTop = 28;
constexpr std::uint32_t kTiledSide = 8;

Part TiledPart() {
    Part tiled =
        FlatPart(SquareAt(static_cast<float>(kTiledLeft), static_cast<float>(kTiledTop - kTiledSide),
                          static_cast<float>(kTiledLeft + kTiledSide), static_cast<float>(kTiledTop), -50),
                 0);
    tiled.uvBottomLeft = Vec2{0.0F, 2.0F};
    tiled.uvTopRight = Vec2{2.0F, 0.0F};
    return tiled;
}

void CheckSampledScene(SceneSetup& setup) {
    const TestScene scene = SampledScene();
    SceneList list = MakeScene(setup, PixelCamera(), scene);
    const std::array tiled{TiledPart()};
    REQUIRE(list.Add(DrawOf(UploadParts(setup.meshes, tiled), UploadImage(setup.textures, FourByFour())))
                .has_value());

    Image expected = ExpectedScene(PixelCamera(), ExpectedSquares(scene));
    // The pixel camera puts the row of the target 48 - y at the height y of the world.
    const std::uint32_t firstRow = kTargetSize.height - kTiledTop;
    const Image texture = FourByFour();
    for (std::uint32_t row = 0; row < kTiledSide; ++row) {
        for (std::uint32_t column = 0; column < kTiledSide; ++column) {
            expected.At(kTiledLeft + column, firstRow + row) = texture.At(column % 4, row % 4);
        }
    }
    CheckSameImage(DrawAndRead(setup, list), expected);
}

// The light of a scene, from above and to the side, and a gray light of 0.7 for most meshes.
constexpr SceneLight kSceneLight{
    .direction = Vec3{1.3F, 0.0F, 2.0F}, .scale = 0.8F, .offset = 0.4F, .minimum = 0.2F};
constexpr Rgba8 kTexel{.r = 200, .g = 180, .b = 120, .a = 255};

MeshLight Gray(float value, bool usesDirection) {
    return MeshLight{.color = Vec3{value, value, value}, .alpha = 1.0F, .usesDirection = usesDirection};
}

// The light of each vertex from its normal: a mesh of six squares, one for each normal (the last one is not
// normalized), with the gray light of 0.7; a light of 1.1, cut to 1 before the factor; the factor off; a
// light of three colors with an alpha of 0.5; and a square moved by bone 1 whose normal is on bone 2, which
// turns +Z to +Y and also moves, which a normal never does.
TestScene LightScene() {
    const std::array<Vec3, 6> normals{Vec3{0.0F, 0.0F, 1.0F}, Vec3{1.0F, 0.0F, 0.0F},
                                      Vec3{0.0F, 1.0F, 0.0F}, Vec3{0.0F, 0.0F, -1.0F},
                                      Vec3{0.6F, 0.0F, 0.8F}, Vec3{0.5F, 0.0F, 0.0F}};
    std::vector<Part> facing;
    for (std::size_t index = 0; index < normals.size(); ++index) {
        const float left = 10.0F + (7.0F * static_cast<float>(index));
        facing.push_back(LitPart(SquareAt(left, 32, left + 6, 38, -50), 0, normals.at(index), 0));
    }
    const Vec3 up{0.0F, 1.0F, 0.0F};
    return TestScene{
        .bones = {Mat4{1.0F}, Moved(Vec3{2.0F, 0.0F, 0.0F}), TurnedAroundX(Vec3{30.0F, 40.0F, 50.0F})},
        .light = kSceneLight,
        .meshes = {
            TestMesh{.parts = facing, .texture = OneColor(kTexel), .firstBone = 0, .light = Gray(0.7F, true)},
            TestMesh{.parts = {LitPart(SquareAt(10, 20, 16, 26, -50), 0, up, 0)},
                     .texture = OneColor(kTexel),
                     .firstBone = 0,
                     .light = Gray(1.1F, true)},
            TestMesh{.parts = {LitPart(SquareAt(17, 20, 23, 26, -50), 0, up, 0)},
                     .texture = OneColor(kTexel),
                     .firstBone = 0,
                     .light = Gray(0.7F, false)},
            TestMesh{.parts = {LitPart(SquareAt(24, 20, 30, 26, -50), 0, up, 0)},
                     .texture = OneColor(kTexel),
                     .firstBone = 0,
                     .light =
                         MeshLight{.color = Vec3{0.9F, 0.5F, 0.2F}, .alpha = 0.5F, .usesDirection = true}},
            TestMesh{.parts = {LitPart(SquareAt(29, 20, 35, 26, -50), 1, Vec3{0.0F, 0.0F, 1.0F}, 2)},
                     .texture = OneColor(kTexel),
                     .firstBone = 0,
                     .light = Gray(0.7F, true)}}};
}

void CheckNear(float actual, float expected) {
    CHECK_MESSAGE(std::abs(actual - expected) <= 0.001F, actual, " instead of ", expected);
}

// The pixels of the light take a tolerance of 1 level for each channel: the GPU may round the product of the
// texel and the light the other way.
constexpr int kLightTolerance = 1;

void CheckLightScene(SceneSetup& setup, const Mat4& camera) {
    const TestScene scene = LightScene();
    const SceneList list = MakeScene(setup, camera, scene);
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(camera, ExpectedSquares(scene)),
                      kLightTolerance);
}

// --- The three states of the meshes ----------------------------------------------------------------------
// The states of the central (specs/0004-visualizador/plan.md, "A luz e os materiais"), in the words of the
// engine; the game makes them from its own marks.

constexpr MeshMaterial kOpaque{};
constexpr MeshMaterial kCutAndBlend{
    .blending = Blending::Alpha, .twoSided = true, .writesDepth = true, .cut = 0.25F};
constexpr MeshMaterial kGlow{.blending = Blending::Add, .twoSided = true, .writesDepth = false, .cut = -1.0F};

// The blended pixels take a tolerance of 1 level for each channel: the GPU may round the mix the other way.
constexpr int kBlendTolerance = 1;

constexpr Rgba8 kHalfGreen{.r = 20, .g = 200, .b = 60, .a = 128};
constexpr Rgba8 kHalfBlue{.r = 30, .g = 70, .b = 230, .a = 128};
constexpr Rgba8 kDimGlow{.r = 60, .g = 50, .b = 40, .a = 255};
constexpr Rgba8 kBrightGlow{.r = 250, .g = 250, .b = 250, .a = 255};

Square StateSquare(const Square& place, Rgba8 color, const MeshMaterial& material) {
    Square square = place;
    square.color = color;
    square.material = material;
    return square;
}

// One square of each state, in the order they are drawn: a red opaque one far away, a green one at half alpha
// in front of it, and two glows nearer still, the second bright enough to reach 255 in a channel.
std::vector<Square> StatesScene() {
    return {StateSquare(SquareAt(4, 4, 40, 30, -80), kRed, kOpaque),
            StateSquare(SquareAt(20, 10, 56, 40, -40), kHalfGreen, kCutAndBlend),
            StateSquare(SquareAt(10, 20, 30, 44, -20), kDimGlow, kGlow),
            StateSquare(SquareAt(44, 30, 60, 46, -30), kBrightGlow, kGlow)};
}

void CheckStatesScene(SceneSetup& setup) {
    const std::vector<Square> squares = StatesScene();
    const SceneList list = MakeScene(setup, PixelCamera(), squares);
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), squares), kBlendTolerance);
}

} // namespace

TEST_CASE("[0004-CA-12] squares aligned to the pixels are drawn as on the CPU, the nearest in front whatever "
          "the order") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    DrawAndCheck(setup, PixelCamera(), kOverlapping);
}

TEST_CASE("[0004-CA-12] the camera of the scene places the meshes on the target") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    // Two pixels for each unit, with the eye moved 6 to the left and 5 up: the bottom-left corner of the
    // target is (-6, 5) in the world, and the squares move and grow. A transposed or ignored camera puts them
    // elsewhere.
    const Mat4 camera = Orthographic(0.0F, 32.0F, 0.0F, 24.0F, 1.0F, 101.0F) *
                        LookAt(Vec3{-6.0F, 5.0F, 0.0F}, Vec3{-6.0F, 5.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
    DrawAndCheck(setup, camera, kOverlapping);
}

TEST_CASE(
    "[0004-CA-12] the back of a triangle is not drawn: the front turns counterclockwise on the screen") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    // The near square turns its back to the camera, so the far one shows through it.
    const std::vector<Square> squares{
        {.left = 8,
         .bottom = 8,
         .right = 40,
         .top = 36,
         .z = -80,
         .color = kRed,
         .winding = Winding::Counterclockwise,
         .material = MeshMaterial{}},
        {.left = 24,
         .bottom = 16,
         .right = 56,
         .top = 44,
         .z = -10,
         .color = kGreen,
         .winding = Winding::Clockwise,
         .material = MeshMaterial{}},
    };
    REQUIRE_FALSE(FacesTheCamera(PixelCamera(), squares[1]));
    DrawAndCheck(setup, PixelCamera(), squares);
}

TEST_CASE("[0004-CA-12] each vertex is placed by its bone, and each mesh by its own bones of the palette") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    CheckBonesScene(setup);
}

TEST_CASE("[0004-CA-12] the bones of each frame move the meshes of that frame") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const Square square = SquareAt(4, 4, 14, 12, -50);
    const std::array parts{FlatPart(square, 1)};
    const MeshHandle mesh = UploadParts(setup.meshes, parts);
    const TextureHandle red = UploadColor(setup.textures, kRed);

    // The square moves one pixel to the right and one up in each frame, by its bone; the first frame and the
    // last one are read.
    constexpr int kFrames = 20;
    SceneList list(kBackground);
    list.SetViewProjection(PixelCamera());
    for (int frame = 0; frame < kFrames; ++frame) {
        CAPTURE(frame);
        const auto step = static_cast<float>(frame);
        const std::array bones{Mat4{1.0F}, Moved(Vec3{step, step, 0.0F})};
        list.Reset(kBackground);
        AddBones(list, bones, 0);
        REQUIRE(list.Add(DrawOf(mesh, red)).has_value());
        Square expected = Placed(square, bones[1]);
        expected.color = kRed;
        const std::array squares{expected};
        if (frame == 0 || frame + 1 == kFrames) {
            CheckSameImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), squares));
        } else {
            REQUIRE(setup.target.DrawScene(list, setup.meshes, setup.textures).has_value());
        }
    }
}

TEST_CASE("[0004-CA-12] a texture is sampled at the nearest texel, repeats beyond 0 and 1, and has V = 0 at "
          "its top row") {
    // The examples of the plan, on the CPU that the image is compared with.
    const Image texture = FourByFour();
    CHECK(Texel(texture, Vec2{0.30F, 0.80F}) == texture.At(1, 3));
    CHECK(Texel(texture, Vec2{1.30F, -0.20F}) == texture.At(1, 3));

    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    CheckSampledScene(setup);
}

TEST_CASE("[0004-CA-21] the color of each vertex follows the light of the scene and of its mesh, as on the "
          "CPU") {
    // The light on the CPU gives the numbers that a game was checked with, within 0.001: the factor of five
    // normals, and the color with a light of 0.7, and of 1.1, which is cut to 1 before the factor.
    CheckNear(LightFactor(kSceneLight, Vec3{0.0F, 0.0F, 1.0F}), 2.0F);
    CheckNear(LightFactor(kSceneLight, Vec3{1.0F, 0.0F, 0.0F}), 1.44F);
    CheckNear(LightFactor(kSceneLight, Vec3{0.0F, 1.0F, 0.0F}), 0.4F);
    CheckNear(LightFactor(kSceneLight, Vec3{0.0F, 0.0F, -1.0F}), 0.2F);
    CheckNear(LightFactor(kSceneLight, Vec3{0.6F, 0.0F, 0.8F}), 2.304F);
    CheckNear(VertexColor(kSceneLight, Gray(0.7F, true), Vec3{1.0F, 0.0F, 0.0F}).x, 1.0F);
    CheckNear(VertexColor(kSceneLight, Gray(0.7F, true), Vec3{0.0F, 1.0F, 0.0F}).x, 0.28F);
    CheckNear(VertexColor(kSceneLight, Gray(0.7F, true), Vec3{0.0F, 0.0F, -1.0F}).x, 0.14F);
    CheckNear(VertexColor(kSceneLight, Gray(1.1F, true), Vec3{0.0F, 1.0F, 0.0F}).x, 0.40F);
    CheckNear(VertexColor(kSceneLight, Gray(0.7F, false), Vec3{0.0F, 1.0F, 0.0F}).x, 0.7F);

    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    CheckLightScene(setup, PixelCamera());
}

TEST_CASE("[0004-CA-21] turning the camera does not change the color of the meshes") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const TestScene scene = LightScene();
    SceneList list = MakeScene(setup, PixelCamera(), scene);
    const std::vector<Square> squares = ExpectedSquares(scene);
    for (const Mat4& camera : {PixelCamera(), TurnedCamera()}) {
        list.SetViewProjection(camera);
        CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(camera, squares), kLightTolerance);
    }
}

TEST_CASE(
    "[0004-CA-13] an opaque mesh takes the place of the color: a cut and blended one mixes by its alpha "
    "and a glow adds to it") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    CheckStatesScene(setup);
    // The second time, the pipelines come from the cache.
    CheckStatesScene(setup);
}

TEST_CASE("[0004-CA-13] a cut and blended mesh writes its depth and a glow only tests it") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    // The red square is far. The green one is near, and the glow behind it is hidden where they meet, even
    // with the green at half alpha. The glow writes no depth, so the blue square behind it is mixed over it.
    // The last glow is behind the red square: hidden there, and added to the background past its right edge.
    const std::vector<Square> squares{StateSquare(SquareAt(4, 4, 60, 44, -80), kRed, kOpaque),
                                      StateSquare(SquareAt(8, 8, 28, 28, -20), kHalfGreen, kCutAndBlend),
                                      StateSquare(SquareAt(18, 18, 40, 38, -50), kDimGlow, kGlow),
                                      StateSquare(SquareAt(30, 24, 50, 42, -60), kHalfBlue, kCutAndBlend),
                                      StateSquare(SquareAt(50, 0, 64, 14, -90), kDimGlow, kGlow)};
    const SceneList list = MakeScene(setup, PixelCamera(), squares);
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), squares), kBlendTolerance);
}

TEST_CASE(
    "[0004-CA-13] the cut takes a pixel whose alpha is at most 0.25: 63 goes and 64 stays mixed and 127 "
    "with a vertex alpha of 0.5 goes") {
    // The examples of the plan: the alpha of the texel times the alpha of the vertex.
    CheckNear(63.0F / 255.0F, 0.247F);
    CheckNear(64.0F / 255.0F, 0.251F);
    CheckNear(127.0F / 255.0F * 0.5F, 0.249F);
    CHECK(63.0F / 255.0F <= kCutAndBlend.cut);
    CHECK(64.0F / 255.0F > kCutAndBlend.cut);
    CHECK(127.0F / 255.0F * 0.5F <= kCutAndBlend.cut);

    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const Square base = StateSquare(SquareAt(4, 4, 60, 44, -80), kBlue, kOpaque);
    const Square alpha63 =
        StateSquare(SquareAt(8, 10, 20, 30, -30), Rgba8{.r = 200, .g = 180, .b = 120, .a = 63}, kCutAndBlend);
    const Square alpha64 = StateSquare(SquareAt(24, 10, 36, 30, -30),
                                       Rgba8{.r = 200, .g = 180, .b = 120, .a = 64}, kCutAndBlend);
    const Square alpha127 = StateSquare(SquareAt(40, 10, 52, 30, -30),
                                        Rgba8{.r = 200, .g = 180, .b = 120, .a = 127}, kCutAndBlend);
    // Behind the three, and drawn after them: it shows only where the cut took the pixels, which then wrote
    // no depth.
    const Square glow = StateSquare(SquareAt(6, 16, 56, 24, -50), kDimGlow, kGlow);

    const std::array cut{base, alpha63, alpha64};
    SceneList list = MakeScene(setup, PixelCamera(), cut);
    AddSquare(setup, list, alpha127, UploadColor(setup.textures, alpha127.color),
              MeshLight{.color = Vec3{1.0F, 1.0F, 1.0F}, .alpha = 0.5F, .usesDirection = false});
    AddSquare(setup, list, glow, UploadColor(setup.textures, glow.color));

    const std::array kept{base, alpha64, glow};
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), kept), kBlendTolerance);
}

TEST_CASE(
    "[0004-CA-13] the back of a triangle is hidden on an opaque mesh and shown on a cut and blended one "
    "and on a glow") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    std::vector<Square> squares{StateSquare(SquareAt(4, 4, 20, 20, -50), kRed, kOpaque),
                                StateSquare(SquareAt(24, 4, 40, 20, -50), kGreen, kCutAndBlend),
                                StateSquare(SquareAt(44, 4, 60, 20, -50), kDimGlow, kGlow)};
    for (Square& square : squares) {
        square.winding = Winding::Clockwise;
        REQUIRE_FALSE(FacesTheCamera(PixelCamera(), square));
    }
    const SceneList list = MakeScene(setup, PixelCamera(), squares);
    // Only the opaque square is missing.
    const std::span<const Square> shown = std::span(squares).last(2);
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), shown), kBlendTolerance);
}

TEST_CASE(
    "[0004-CA-13] the meshes that blend are drawn after the others and in the order they were added: the "
    "example of the plan") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    // Added: the glow A, the opaque B, the cut and blended C and the opaque D, with the texture of B. Drawn:
    // B and D, then A and C. With A before B, B would cover the glow; with C before A, C would hide A behind
    // it.
    const TextureHandle red = UploadColor(setup.textures, kRed);
    const Square glowA = StateSquare(SquareAt(20, 10, 50, 30, -40), kDimGlow, kGlow);
    const Square opaqueB = StateSquare(SquareAt(4, 4, 36, 40, -80), kRed, kOpaque);
    const Square blendedC = StateSquare(SquareAt(28, 16, 44, 36, -20), kHalfGreen, kCutAndBlend);
    const Square opaqueD = StateSquare(SquareAt(40, 4, 60, 20, -80), kRed, kOpaque);

    SceneList list(kBackground);
    list.SetViewProjection(PixelCamera());
    AddIdentityBone(list);
    AddSquare(setup, list, glowA, UploadColor(setup.textures, glowA.color));
    AddSquare(setup, list, opaqueB, red);
    AddSquare(setup, list, blendedC, UploadColor(setup.textures, blendedC.color));
    AddSquare(setup, list, opaqueD, red);

    const std::array drawn{opaqueB, opaqueD, glowA, blendedC};
    CheckSimilarImage(DrawAndRead(setup, list), ExpectedScene(PixelCamera(), drawn), kBlendTolerance);
}

TEST_CASE("[0004-CA-12] [0004-CA-13] every backend this system offers draws the scenes as on the CPU") {
    const VideoSystem video = StartVideo();
    int started = 0;
    for (const GpuBackend backend : PreferredBackends(CurrentOperatingSystem())) {
        CAPTURE(ToString(backend));
        auto device = GpuDevice::Create(video, GpuDeviceOptions{.forcedBackend = backend});
        if (!device) {
            MESSAGE("not available here: ", device.error().message);
            continue;
        }
        ++started;
        MESSAGE("drawing a scene with ", ToString(backend), " on ", device->Description().adapterName);
        SceneSetup setup = MakeSetup(*device);
        DrawAndCheck(setup, PixelCamera(), kOverlapping);
        CheckBonesScene(setup);
        CheckSampledScene(setup);
        CheckLightScene(setup, TurnedCamera());
        CheckStatesScene(setup);
    }
    CHECK(started >= 1);
}

TEST_CASE("a target mixes frames of 3D and frames of copies and keeps the last one") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const MeshHandle mesh = UploadSquare(setup.meshes, kOverlapping[0]);
    const TextureHandle red = UploadColor(setup.textures, kRed);
    const TextureHandle copied = UploadColor(setup.textures, kBlue);

    // The square moves one pixel to the right in each scene, and a copy comes between two scenes.
    constexpr int kScenes = 20;
    SceneList scene(kBackground);
    DrawList copies(kBackground);
    REQUIRE(copies.Add(Blit{.texture = copied, .x = 3, .y = 3}).has_value());
    for (int frame = 0; frame < kScenes; ++frame) {
        const Mat4 moved =
            PixelCamera() * LookAt(Vec3{static_cast<float>(-frame), 0.0F, 0.0F},
                                   Vec3{static_cast<float>(-frame), 0.0F, -1.0F}, Vec3{0.0F, 1.0F, 0.0F});
        scene.Reset(kBackground);
        scene.SetViewProjection(moved);
        AddIdentityBone(scene);
        REQUIRE(scene.Add(DrawOf(mesh, red)).has_value());
        const auto drawn = setup.target.DrawScene(scene, setup.meshes, setup.textures);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        if (frame + 1 < kScenes) {
            REQUIRE(setup.target.Draw(copies, setup.textures).has_value());
        }
    }

    const auto image = setup.target.ReadImage();
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    const std::vector<Square> last{kOverlapping[0]};
    CheckSameImage(*image, ExpectedScene(scene.ViewProjection(), last));
}

TEST_CASE("a scene with a released mesh or texture is refused and draws nothing") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    REQUIRE(setup.target.Clear(kGreen).has_value());
    const MeshHandle mesh = UploadSquare(setup.meshes, kOverlapping[0]);
    const TextureHandle texture = UploadColor(setup.textures, kRed);
    const MeshHandle released = UploadSquare(setup.meshes, kOverlapping[1]);
    const TextureHandle releasedTexture = UploadColor(setup.textures, kBlue);
    REQUIRE(setup.meshes.Release(released));
    REQUIRE(setup.textures.Release(releasedTexture));

    SceneList list(kBackground);
    AddIdentityBone(list);
    REQUIRE(list.Add(DrawOf(mesh, texture)).has_value());
    REQUIRE(list.Add(DrawOf(released, texture)).has_value());
    const auto withoutMesh = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutMesh.has_value());
    CHECK(withoutMesh.error().message == "the scene draws a mesh that is not in the store");

    list.Reset(kBackground);
    AddIdentityBone(list);
    REQUIRE(list.Add(DrawOf(mesh, releasedTexture)).has_value());
    const auto withoutTexture = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutTexture.has_value());
    CHECK(withoutTexture.error().message == "the scene draws a texture that is not in the store");

    const auto image = setup.target.ReadImage();
    REQUIRE(image.has_value());
    CheckSameImage(*image, Image(kTargetSize.width, kTargetSize.height, kGreen));
}

TEST_CASE("a scene with a mesh beyond the bones of the list is refused and draws nothing") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    REQUIRE(setup.target.Clear(kGreen).has_value());
    const MeshHandle twoBones = UploadSquare(setup.meshes, kOverlapping[0], 1);
    const MeshHandle oneBone = UploadSquare(setup.meshes, kOverlapping[1], 0);
    const TextureHandle texture = UploadColor(setup.textures, kRed);

    SceneList list(kBackground);
    AddIdentityBone(list);
    REQUIRE(list.Add(DrawOf(twoBones, texture)).has_value());
    const auto beyondTheEnd = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(beyondTheEnd.has_value());
    CHECK(beyondTheEnd.error().message ==
          "the scene draws a mesh that reaches bone 1 of the palette, but the list has 1 bone");

    // The one bone of the mesh is after the bones of the list.
    list.Reset(kBackground);
    AddIdentityBone(list);
    REQUIRE(list.Add(DrawOf(oneBone, texture, 1)).has_value());
    const auto afterTheEnd = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(afterTheEnd.has_value());
    CHECK(afterTheEnd.error().message ==
          "the scene draws a mesh that reaches bone 1 of the palette, but the list has 1 bone");

    list.Reset(kBackground);
    REQUIRE(list.Add(DrawOf(oneBone, texture)).has_value());
    const auto withoutBones = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutBones.has_value());
    CHECK(withoutBones.error().message ==
          "the scene draws a mesh that reaches bone 0 of the palette, but the list has 0 bones");

    const auto image = setup.target.ReadImage();
    REQUIRE(image.has_value());
    CheckSameImage(*image, Image(kTargetSize.width, kTargetSize.height, kGreen));
}

TEST_CASE("a scene with a mesh of an unknown blending is refused and draws nothing") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    REQUIRE(setup.target.Clear(kGreen).has_value());
    const MeshHandle mesh = UploadSquare(setup.meshes, kOverlapping[0]);
    const TextureHandle texture = UploadColor(setup.textures, kRed);

    SceneList list(kBackground);
    AddIdentityBone(list);
    REQUIRE(list.Add(DrawOf(mesh, texture)).has_value());
    MeshMaterial unknown;
    unknown.blending = static_cast<Blending>(3);
    REQUIRE(list.Add(DrawOf(mesh, texture, 0, MeshLight{}, unknown)).has_value());
    const auto refused = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the scene draws a mesh with an unknown blending (3)");

    const auto image = setup.target.ReadImage();
    REQUIRE(image.has_value());
    CheckSameImage(*image, Image(kTargetSize.width, kTargetSize.height, kGreen));
}

TEST_CASE("a scene with the meshes or the textures of another device is refused") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    auto otherDevice = GpuDevice::Create(gpu.video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(otherDevice.has_value(), (otherDevice ? "" : otherDevice.error().message));
    auto otherMeshes = MeshStore::Create(*otherDevice, 1);
    REQUIRE(otherMeshes.has_value());
    auto otherTextures = TextureStore::Create(*otherDevice, 1);
    REQUIRE(otherTextures.has_value());
    const SceneList list(kBackground);

    const auto meshesRefused = setup.target.DrawScene(list, *otherMeshes, setup.textures);
    REQUIRE_FALSE(meshesRefused.has_value());
    CHECK(meshesRefused.error().message == "the meshes of the scene belong to another GPU device");

    const auto texturesRefused = setup.target.DrawScene(list, setup.meshes, *otherTextures);
    REQUIRE_FALSE(texturesRefused.has_value());
    CHECK(texturesRefused.error().message == "the textures of the scene belong to another GPU device");
}

// --- The statistics of each frame (CA-14) ----------------------------------------------------------------

namespace {

// What a pass counts: the numbers in the development build, and 0 in the player build.
PassStats Counted(const PassStats& stats) {
    return kFrameStatsEnabled ? stats : PassStats{};
}

void CheckPass(const PassStats& actual, const PassStats& expected) {
    CHECK(actual.samplers == expected.samplers);
    CHECK(actual.draws == expected.draws);
    CHECK(actual.triangles == expected.triangles);
    CHECK(actual.pipelineChanges == expected.pipelineChanges);
}

// The scene part of the frame, and the overlay part, which is empty for a frame without an overlay.
void CheckStats(const FrameStats& actual, const PassStats& scene, const PassStats& overlay = PassStats{}) {
    {
        INFO("the scene part");
        CheckPass(actual.scene, scene);
    }
    INFO("the overlay part");
    CheckPass(actual.overlay, overlay);
}

// Added: the cut and blended A, the opaque B, the glow C, the opaque D, of two squares, and the cut and
// blended E. Drawn: B and D with the opaque pipeline, then A, C and E in the order they were added, each with
// the pipeline of its state. So 5 meshes, each with its sampler, 12 triangles and 4 pipelines bound: the
// opaque one, the cut and blended one, the glow and the cut and blended one again.
SceneList CountedScene(SceneSetup& setup) {
    const TextureHandle red = UploadColor(setup.textures, kRed);
    const MeshHandle square = UploadSquare(setup.meshes, SquareAt(4, 4, 20, 20, -50));
    const std::array twoSquares{FlatPart(SquareAt(24, 4, 40, 20, -50), 0),
                                FlatPart(SquareAt(44, 4, 60, 20, -50), 0)};
    const MeshHandle pair = UploadParts(setup.meshes, twoSquares);
    const std::array<std::pair<MeshHandle, MeshMaterial>, 5> meshes{{{square, kCutAndBlend},
                                                                     {square, kOpaque},
                                                                     {square, kGlow},
                                                                     {pair, kOpaque},
                                                                     {square, kCutAndBlend}}};
    SceneList list(kBackground);
    list.SetViewProjection(PixelCamera());
    AddIdentityBone(list);
    for (const auto& [mesh, material] : meshes) {
        REQUIRE(list.Add(DrawOf(mesh, red, 0, MeshLight{}, material)).has_value());
    }
    return list;
}

constexpr PassStats kCountedScene{.samplers = 5, .draws = 5, .triangles = 12, .pipelineChanges = 4};

// One square, with one pipeline.
constexpr PassStats kOneSquare{.samplers = 1, .draws = 1, .triangles = 2, .pipelineChanges = 1};

// Three squares of two triangles each over the bottom-left corner of the target: the first two share
// `first`, which the overlay binds once, and the third has `second`. So 3 commands, 2 samplers, 6 triangles
// and the pipeline of the overlay.
void AddCountedOverlay(OverlayList& overlay, TextureHandle first, TextureHandle second) {
    constexpr Rgba8 kWhite{.r = 255, .g = 255, .b = 255, .a = 255};
    constexpr std::array<OverlayIndex, 6> kCorners{0, 1, 2, 0, 2, 3};
    const std::array vertices{
        OverlayVertex{.position = Vec2{0.0F, 40.0F}, .uv = Vec2{0.0F, 0.0F}, .color = kWhite},
        OverlayVertex{.position = Vec2{8.0F, 40.0F}, .uv = Vec2{1.0F, 0.0F}, .color = kWhite},
        OverlayVertex{.position = Vec2{8.0F, 48.0F}, .uv = Vec2{1.0F, 1.0F}, .color = kWhite},
        OverlayVertex{.position = Vec2{0.0F, 48.0F}, .uv = Vec2{0.0F, 1.0F}, .color = kWhite}};
    for (const TextureHandle texture : {first, first, second}) {
        const auto firstVertex = overlay.AddVertices(vertices);
        REQUIRE_MESSAGE(firstVertex.has_value(), (firstVertex ? "" : firstVertex.error().message));
        const auto firstIndex = overlay.AddIndices(kCorners);
        REQUIRE_MESSAGE(firstIndex.has_value(), (firstIndex ? "" : firstIndex.error().message));
        const auto added =
            overlay.AddCommand(OverlayCommand{.texture = texture,
                                              .clip = ClipRect{.x = 0, .y = 0, .width = 64, .height = 48},
                                              .firstIndex = *firstIndex,
                                              .indexCount = static_cast<std::uint32_t>(kCorners.size()),
                                              .vertexOffset = *firstVertex});
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }
}

constexpr PassStats kCountedOverlay{.samplers = 2, .draws = 3, .triangles = 6, .pipelineChanges = 1};

void DrawScene(SceneSetup& setup, const SceneList& list) {
    const auto drawn = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
}

void DrawScene(SceneSetup& setup, const SceneList& list, const OverlayList& overlay) {
    const auto drawn = setup.target.DrawScene(list, setup.meshes, setup.textures, overlay);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
}

} // namespace

TEST_CASE("[0004-CA-14] the frame of a scene counts its samplers, draws, triangles and pipeline changes") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    DrawScene(setup, CountedScene(setup));
    CheckStats(setup.target.LastFrameStats(), Counted(kCountedScene));
}

TEST_CASE("[0004-CA-14] each frame of a target counts only its own work") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    CheckStats(setup.target.LastFrameStats(), PassStats{});

    DrawScene(setup, CountedScene(setup));
    CheckStats(setup.target.LastFrameStats(), Counted(kCountedScene));

    // The next scene does not add to the counts of the one before.
    const std::vector<Square> one{kOverlapping[0]};
    const SceneList oneSquare = MakeScene(setup, PixelCamera(), one);
    DrawScene(setup, oneSquare);
    CheckStats(setup.target.LastFrameStats(), Counted(kOneSquare));

    // A refused scene is not a frame: the counts stay those of the last frame.
    SceneList refused(kBackground);
    REQUIRE(
        refused.Add(DrawOf(UploadSquare(setup.meshes, kOverlapping[1]), UploadColor(setup.textures, kRed)))
            .has_value());
    const auto withoutBones = setup.target.DrawScene(refused, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutBones.has_value());
    CheckStats(setup.target.LastFrameStats(), Counted(kOneSquare));

    // A scene without meshes, a frame of copies and a clear count nothing.
    DrawScene(setup, SceneList(kBackground));
    CheckStats(setup.target.LastFrameStats(), PassStats{});

    DrawScene(setup, oneSquare);
    DrawList copies(kBackground);
    REQUIRE(copies.Add(Blit{.texture = UploadColor(setup.textures, kBlue), .x = 3, .y = 3}).has_value());
    REQUIRE(setup.target.Draw(copies, setup.textures).has_value());
    CheckStats(setup.target.LastFrameStats(), PassStats{});

    DrawScene(setup, oneSquare);
    REQUIRE(setup.target.Clear(kGreen).has_value());
    CheckStats(setup.target.LastFrameStats(), PassStats{});
}

TEST_CASE("[0006-CA-11] the frame of a scene with an overlay counts the scene and the overlay apart") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const SceneList scene = CountedScene(setup);
    OverlayList overlay;
    AddCountedOverlay(overlay, UploadColor(setup.textures, kGreen), UploadColor(setup.textures, kBlue));

    // The meshes of the scene are counted only in its part, and the commands of the overlay only in theirs.
    DrawScene(setup, scene, overlay);
    CheckStats(setup.target.LastFrameStats(), Counted(kCountedScene), Counted(kCountedOverlay));
    CHECK(setup.target.LastFrameStats().Total() ==
          Counted(PassStats{.samplers = 7, .draws = 8, .triangles = 18, .pipelineChanges = 5}));

    // The same scene without the overlay keeps its part, and the overlay part is empty.
    DrawScene(setup, scene);
    CheckStats(setup.target.LastFrameStats(), Counted(kCountedScene));

    // An empty overlay draws nothing over the scene.
    const OverlayList empty;
    DrawScene(setup, scene, empty);
    CheckStats(setup.target.LastFrameStats(), Counted(kCountedScene));

    // A scene without meshes, with the overlay over it.
    DrawScene(setup, SceneList(kBackground), overlay);
    CheckStats(setup.target.LastFrameStats(), PassStats{}, Counted(kCountedOverlay));
}
