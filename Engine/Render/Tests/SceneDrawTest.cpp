#include <doctest/doctest.h>

#include <algorithm>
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
#include "Nexum/Render/GpuBackend.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Image;
using nexum::core::LookAt;
using nexum::core::Mat4;
using nexum::core::Orthographic;
using nexum::core::ProjectPoint;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::platform::CurrentOperatingSystem;
using nexum::platform::VideoSystem;
using nexum::render::Blit;
using nexum::render::DrawList;
using nexum::render::GpuBackend;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::MeshDraw;
using nexum::render::MeshHandle;
using nexum::render::MeshStore;
using nexum::render::MeshVertex;
using nexum::render::OffscreenTarget;
using nexum::render::PreferredBackends;
using nexum::render::SceneList;
using nexum::render::TargetSize;
using nexum::render::TextureHandle;
using nexum::render::TextureStore;
using nexum::render::ToString;
using nexum::render_tests::CheckSameImage;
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

// The order of the corners of a square as seen from +Z, where the camera is: counterclockwise is its front.
enum class Winding : std::uint8_t { Counterclockwise, Clockwise };

// A square in a plane of constant z, with its sides along x and y, filled with one color. With the corners on
// whole pixels, every pixel is either inside or outside: no edge passes through the center of a pixel.
struct Square {
    float left = 0.0F;
    float bottom = 0.0F;
    float right = 0.0F;
    float top = 0.0F;
    float z = 0.0F;
    Rgba8 color;
    Winding winding = Winding::Counterclockwise;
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

// Fills the pixels whose centers are inside each square that faces the camera, in order, where the square is
// as near as what is there or nearer. The depth starts at the far end, 1.
Image ExpectedScene(const Mat4& viewProjection, std::span<const Square> squares) {
    Image expected(kTargetSize.width, kTargetSize.height, kBackground);
    std::vector<float> depth(std::size_t{kTargetSize.width} * kTargetSize.height, 1.0F);
    for (const Square& square : squares) {
        if (!FacesTheCamera(viewProjection, square)) {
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
                    nearest = corner.z;
                    expected.At(x, y) = square.color;
                }
            }
        }
    }
    return expected;
}

// --- The scene on the GPU ---------------------------------------------------------------------------------

// The stores and the target of one test, created in the order the engine requires.
struct SceneSetup {
    MeshStore meshes;
    TextureStore textures;
    OffscreenTarget target;
};

SceneSetup MakeSetup(GpuDevice& device) {
    auto meshes = MeshStore::Create(device, 16);
    REQUIRE_MESSAGE(meshes.has_value(), (meshes ? "" : meshes.error().message));
    auto textures = TextureStore::Create(device, 16);
    REQUIRE_MESSAGE(textures.has_value(), (textures ? "" : textures.error().message));
    auto target = OffscreenTarget::Create(device, kTargetSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    return SceneSetup{std::move(*meshes), std::move(*textures), std::move(*target)};
}

MeshHandle UploadSquare(MeshStore& meshes, const Square& square, std::uint16_t bone = 0) {
    std::vector<MeshVertex> vertices;
    for (const Vec3& corner : Corners(square)) {
        vertices.push_back(MeshVertex{.position = corner,
                                      .normal = Vec3{0.0F, 0.0F, 1.0F},
                                      .uv = Vec2{0.0F, 0.0F},
                                      .positionBone = bone,
                                      .normalBone = bone});
    }
    auto mesh = meshes.Upload(vertices, TriangleCorners(square.winding));
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    return *mesh;
}

TextureHandle UploadColor(TextureStore& textures, Rgba8 color) {
    auto texture = textures.Upload(Image(1, 1, color));
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    return *texture;
}

// Each square becomes a mesh with a texture of one pixel in its color.
SceneList MakeScene(SceneSetup& setup, const Mat4& viewProjection, std::span<const Square> squares) {
    SceneList list(kBackground);
    list.SetViewProjection(viewProjection);
    for (const Square& square : squares) {
        const MeshDraw draw{.mesh = UploadSquare(setup.meshes, square),
                            .texture = UploadColor(setup.textures, square.color)};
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
     .winding = Winding::Counterclockwise},
    {.left = 20,
     .bottom = 10,
     .right = 56,
     .top = 40,
     .z = -10,
     .color = kGreen,
     .winding = Winding::Counterclockwise},
    {.left = 10,
     .bottom = 20,
     .right = 30,
     .top = 44,
     .z = -40,
     .color = kBlue,
     .winding = Winding::Counterclockwise},
    {.left = 50,
     .bottom = -6,
     .right = 70,
     .top = 12,
     .z = -60,
     .color = kYellow,
     .winding = Winding::Counterclockwise},
};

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
         .winding = Winding::Counterclockwise},
        {.left = 24,
         .bottom = 16,
         .right = 56,
         .top = 44,
         .z = -10,
         .color = kGreen,
         .winding = Winding::Clockwise},
    };
    REQUIRE_FALSE(FacesTheCamera(PixelCamera(), squares[1]));
    DrawAndCheck(setup, PixelCamera(), squares);
}

TEST_CASE("[0004-CA-12] every backend this system offers draws the scene as on the CPU") {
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
        REQUIRE(scene.Add(MeshDraw{.mesh = mesh, .texture = red}).has_value());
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
    REQUIRE(list.Add(MeshDraw{.mesh = mesh, .texture = texture}).has_value());
    REQUIRE(list.Add(MeshDraw{.mesh = released, .texture = texture}).has_value());
    const auto withoutMesh = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutMesh.has_value());
    CHECK(withoutMesh.error().message == "the scene draws a mesh that is not in the store");

    list.Reset(kBackground);
    REQUIRE(list.Add(MeshDraw{.mesh = mesh, .texture = releasedTexture}).has_value());
    const auto withoutTexture = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(withoutTexture.has_value());
    CHECK(withoutTexture.error().message == "the scene draws a texture that is not in the store");

    const auto image = setup.target.ReadImage();
    REQUIRE(image.has_value());
    CheckSameImage(*image, Image(kTargetSize.width, kTargetSize.height, kGreen));
}

TEST_CASE("a scene with a mesh beyond the palette of bones is refused") {
    GpuFixture gpu = StartGpu();
    SceneSetup setup = MakeSetup(gpu.device);
    const MeshHandle mesh = UploadSquare(setup.meshes, kOverlapping[0], 1);
    SceneList list(kBackground);
    REQUIRE(list.Add(MeshDraw{.mesh = mesh, .texture = UploadColor(setup.textures, kRed)}).has_value());

    const auto refused = setup.target.DrawScene(list, setup.meshes, setup.textures);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the scene draws a mesh with 2 bones, but the palette has 1");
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
