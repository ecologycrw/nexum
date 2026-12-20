#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/PlatformInfo.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuBackend.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::platform::CurrentOperatingSystem;
using nexum::platform::VideoSystem;
using nexum::render::ClipRect;
using nexum::render::FrameStats;
using nexum::render::GpuBackend;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::kFrameStatsEnabled;
using nexum::render::MeshStore;
using nexum::render::OffscreenTarget;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::PassStats;
using nexum::render::PreferredBackends;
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

// The target of the examples of the plan (specs/0005-imgui/plan.md, "A lista 2D do Engine/Render").
constexpr TargetSize kTargetSize{.width = 64, .height = 64};
constexpr ClipRect kWholeTarget{.x = 0, .y = 0, .width = 64, .height = 64};

constexpr Rgba8 kBlack{.r = 0, .g = 0, .b = 0, .a = 255};
constexpr Rgba8 kWhite{.r = 255, .g = 255, .b = 255, .a = 255};
constexpr Rgba8 kRed{.r = 255, .g = 0, .b = 0, .a = 255};
constexpr Rgba8 kGreen{.r = 0, .g = 255, .b = 0, .a = 255};
constexpr Rgba8 kBlue{.r = 0, .g = 0, .b = 255, .a = 255};

// The scenes of these tests are only their clear color: the stores have room for the textures of a test, and
// no mesh is drawn.
struct OverlaySetup {
    MeshStore meshes;
    TextureStore textures;
    OffscreenTarget target;
};

constexpr std::uint32_t kStoreRoom = 8;

OverlaySetup MakeSetup(GpuDevice& device) {
    auto meshes = MeshStore::Create(device, kStoreRoom);
    REQUIRE_MESSAGE(meshes.has_value(), (meshes ? "" : meshes.error().message));
    auto textures = TextureStore::Create(device, kStoreRoom);
    REQUIRE_MESSAGE(textures.has_value(), (textures ? "" : textures.error().message));
    auto target = OffscreenTarget::Create(device, kTargetSize);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    return OverlaySetup{std::move(*meshes), std::move(*textures), std::move(*target)};
}

TextureHandle UploadImage(TextureStore& textures, const Image& image) {
    auto texture = textures.Upload(image);
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    return *texture;
}

TextureHandle UploadWhite(TextureStore& textures) {
    return UploadImage(textures, Image(1, 1, kWhite));
}

// A rectangle of the overlay, from its top-left corner to its bottom-right one, in pixels of the target, with
// one color in its four vertices.
struct Quad {
    float left = 0.0F;
    float top = 0.0F;
    float right = 0.0F;
    float bottom = 0.0F;
    Rgba8 color;
};

// The rectangle becomes four vertices, with the texture from corner to corner, and a command of two
// triangles, after the others. The indices of each rectangle are 0 to 3, and the vertex offset of its command
// places them on its own vertices.
void AddQuad(OverlayList& list, const Quad& quad, TextureHandle texture, const ClipRect& clip) {
    const std::array vertices{
        OverlayVertex{.position = Vec2{quad.left, quad.top}, .uv = Vec2{0.0F, 0.0F}, .color = quad.color},
        OverlayVertex{.position = Vec2{quad.right, quad.top}, .uv = Vec2{1.0F, 0.0F}, .color = quad.color},
        OverlayVertex{.position = Vec2{quad.right, quad.bottom}, .uv = Vec2{1.0F, 1.0F}, .color = quad.color},
        OverlayVertex{.position = Vec2{quad.left, quad.bottom}, .uv = Vec2{0.0F, 1.0F}, .color = quad.color}};
    constexpr std::array<OverlayIndex, 6> kCorners{0, 1, 2, 0, 2, 3};
    const auto firstVertex = list.AddVertices(vertices);
    REQUIRE_MESSAGE(firstVertex.has_value(), (firstVertex ? "" : firstVertex.error().message));
    const auto firstIndex = list.AddIndices(kCorners);
    REQUIRE_MESSAGE(firstIndex.has_value(), (firstIndex ? "" : firstIndex.error().message));
    const auto added =
        list.AddCommand(OverlayCommand{.texture = texture,
                                       .clip = clip,
                                       .firstIndex = *firstIndex,
                                       .indexCount = static_cast<std::uint32_t>(kCorners.size()),
                                       .vertexOffset = *firstVertex});
    REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
}

// Draws a scene of only its clear color, the background, with the overlay over it, and reads the target.
Image DrawAndRead(OverlaySetup& setup, Rgba8 background, const OverlayList& overlay) {
    const SceneList scene(background);
    const auto drawn = setup.target.DrawScene(scene, setup.meshes, setup.textures, overlay);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    auto image = setup.target.ReadImage();
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    return std::move(*image);
}

Image ReadTarget(OverlaySetup& setup) {
    auto image = setup.target.ReadImage();
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    return std::move(*image);
}

// The pixels of the image from (left, top) up to (right, bottom), not included, become one color.
void Fill(Image& image, std::uint32_t left, std::uint32_t top, std::uint32_t right, std::uint32_t bottom,
          Rgba8 color) {
    for (std::uint32_t y = top; y < bottom; ++y) {
        for (std::uint32_t x = left; x < right; ++x) {
            image.At(x, y) = color;
        }
    }
}

// --- The three examples of the plan
// --------------------------------------------------------------------------

// 1. Each pixel is its texel times the color of the vertices. The square of 2 × 2 pixels at (4, 4) has the
// texture of 2 × 2 texels from corner to corner, so the center of each pixel falls on the center of a texel.
void CheckTextureTimesColor(OverlaySetup& setup) {
    auto image = Image::FromPixels(2, 2, std::vector<Rgba8>{kRed, kGreen, kBlue, kWhite});
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    OverlayList overlay;
    AddQuad(overlay,
            Quad{.left = 4.0F,
                 .top = 4.0F,
                 .right = 6.0F,
                 .bottom = 6.0F,
                 .color = Rgba8{.r = 255, .g = 255, .b = 128, .a = 255}},
            UploadImage(setup.textures, *image), kWholeTarget);

    Image expected(kTargetSize.width, kTargetSize.height, kBlack);
    expected.At(4, 4) = Rgba8{.r = 255, .g = 0, .b = 0, .a = 255};
    expected.At(5, 4) = Rgba8{.r = 0, .g = 255, .b = 0, .a = 255};
    expected.At(4, 5) = Rgba8{.r = 0, .g = 0, .b = 128, .a = 255};
    expected.At(5, 5) = Rgba8{.r = 255, .g = 255, .b = 128, .a = 255};
    CheckSimilarImage(DrawAndRead(setup, kBlack, overlay), expected, 1);
}

// 2. The color is mixed by its alpha with the background, whose alpha does not change: with an alpha of
// 128/255, 255 × 0.502 + 0 × 0.498 = 128 in red and green, and 255 in blue.
void CheckAlphaMix(OverlaySetup& setup) {
    constexpr Rgba8 kBackground{.r = 0, .g = 0, .b = 255, .a = 200};
    OverlayList overlay;
    AddQuad(overlay,
            Quad{.left = 10.0F,
                 .top = 10.0F,
                 .right = 20.0F,
                 .bottom = 20.0F,
                 .color = Rgba8{.r = 255, .g = 255, .b = 255, .a = 128}},
            UploadWhite(setup.textures), kWholeTarget);

    Image expected(kTargetSize.width, kTargetSize.height, kBackground);
    Fill(expected, 10, 10, 20, 20, Rgba8{.r = 128, .g = 128, .b = 255, .a = 200});
    CheckSimilarImage(DrawAndRead(setup, kBackground, overlay), expected, 1);
}

// 3. A square over the whole target is drawn only inside the clip rectangle (8, 8, 16, 16).
void CheckClip(OverlaySetup& setup) {
    OverlayList overlay;
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 64.0F, .bottom = 64.0F, .color = kGreen},
            UploadWhite(setup.textures), ClipRect{.x = 8, .y = 8, .width = 16, .height = 16});

    Image expected(kTargetSize.width, kTargetSize.height, kBlack);
    Fill(expected, 8, 8, 24, 24, kGreen);
    CheckSameImage(DrawAndRead(setup, kBlack, overlay), expected);
}

} // namespace

TEST_CASE(
    "[0005-CA-05] every backend this system offers draws the overlay over the scene as the plan computes "
    "it") {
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
        MESSAGE("drawing an overlay with ", ToString(backend), " on ", device->Description().adapterName);
        OverlaySetup setup = MakeSetup(*device);
        CheckTextureTimesColor(setup);
        CheckAlphaMix(setup);
        CheckClip(setup);
    }
    CHECK(started >= 1);
}

TEST_CASE(
    "[0005-CA-05] the commands of an overlay are drawn in their order, each with its texture, its vertices "
    "and its clip rectangle cut to the target") {
    GpuFixture gpu = StartGpu();
    OverlaySetup setup = MakeSetup(gpu.device);
    const TextureHandle red = UploadImage(setup.textures, Image(1, 1, kRed));
    const TextureHandle blue = UploadImage(setup.textures, Image(1, 1, kBlue));
    const TextureHandle white = UploadWhite(setup.textures);

    OverlayList overlay;
    // The second square covers a corner of the first.
    AddQuad(overlay, Quad{.left = 8.0F, .top = 8.0F, .right = 24.0F, .bottom = 24.0F, .color = kWhite}, red,
            kWholeTarget);
    AddQuad(overlay, Quad{.left = 16.0F, .top = 16.0F, .right = 32.0F, .bottom = 32.0F, .color = kWhite},
            blue, kWholeTarget);
    // A clip rectangle that starts left of the target and ends below it keeps the part inside.
    AddQuad(overlay, Quad{.left = 0.0F, .top = 40.0F, .right = 64.0F, .bottom = 64.0F, .color = kGreen},
            white, ClipRect{.x = -8, .y = 40, .width = 24, .height = 100});
    // Clip rectangles outside the target, or empty, draw nothing.
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 64.0F, .bottom = 64.0F, .color = kWhite}, white,
            ClipRect{.x = 64, .y = 0, .width = 10, .height = 64});
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 64.0F, .bottom = 64.0F, .color = kWhite}, white,
            ClipRect{.x = -20, .y = -20, .width = 20, .height = 84});
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 64.0F, .bottom = 64.0F, .color = kWhite}, white,
            ClipRect{.x = 30, .y = 30, .width = 0, .height = 10});

    Image expected(kTargetSize.width, kTargetSize.height, kBlack);
    Fill(expected, 8, 8, 24, 24, kRed);
    Fill(expected, 16, 16, 32, 32, kBlue);
    Fill(expected, 0, 40, 16, 64, kGreen);
    CheckSameImage(DrawAndRead(setup, kBlack, overlay), expected);
}

TEST_CASE("[0005-CA-05] an overlay with a texture that is not in the store is refused and draws nothing") {
    GpuFixture gpu = StartGpu();
    OverlaySetup setup = MakeSetup(gpu.device);
    const TextureHandle white = UploadWhite(setup.textures);
    const TextureHandle released = UploadWhite(setup.textures);
    REQUIRE(setup.textures.Release(released));
    constexpr Rgba8 kBefore{.r = 40, .g = 90, .b = 140, .a = 255};
    REQUIRE(setup.target.Clear(kBefore).has_value());
    const FrameStats before = setup.target.LastFrameStats();

    // The first command could be drawn; the second refuses the whole frame.
    OverlayList overlay;
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 32.0F, .bottom = 32.0F, .color = kWhite}, white,
            kWholeTarget);
    AddQuad(overlay, Quad{.left = 32.0F, .top = 32.0F, .right = 64.0F, .bottom = 64.0F, .color = kWhite},
            released, kWholeTarget);
    const auto refused = setup.target.DrawScene(SceneList(kBlack), setup.meshes, setup.textures, overlay);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the overlay draws a texture that is not in the store");

    CheckSameImage(ReadTarget(setup), Image(kTargetSize.width, kTargetSize.height, kBefore));
    CHECK(setup.target.LastFrameStats() == before);
}

TEST_CASE("a frame with an empty overlay, or with none, draws only its scene") {
    GpuFixture gpu = StartGpu();
    OverlaySetup setup = MakeSetup(gpu.device);
    OverlayList overlay;
    AddQuad(overlay, Quad{.left = 0.0F, .top = 0.0F, .right = 64.0F, .bottom = 64.0F, .color = kWhite},
            UploadWhite(setup.textures), kWholeTarget);
    CheckSameImage(DrawAndRead(setup, kBlack, overlay), Image(kTargetSize.width, kTargetSize.height, kWhite));

    overlay.Reset();
    CheckSameImage(DrawAndRead(setup, kBlue, overlay), Image(kTargetSize.width, kTargetSize.height, kBlue));

    REQUIRE(setup.target.DrawScene(SceneList(kRed), setup.meshes, setup.textures).has_value());
    CheckSameImage(ReadTarget(setup), Image(kTargetSize.width, kTargetSize.height, kRed));
}

TEST_CASE(
    "the frame of a scene with an overlay counts each texture bound, each command drawn, its triangles and "
    "the pipeline") {
    GpuFixture gpu = StartGpu();
    OverlaySetup setup = MakeSetup(gpu.device);
    const TextureHandle first = UploadWhite(setup.textures);
    const TextureHandle second = UploadImage(setup.textures, Image(1, 1, kRed));

    // Two commands share the first texture; a command outside the target is not drawn and binds nothing.
    OverlayList overlay;
    const Quad quad{.left = 0.0F, .top = 0.0F, .right = 8.0F, .bottom = 8.0F, .color = kWhite};
    AddQuad(overlay, quad, first, kWholeTarget);
    AddQuad(overlay, quad, first, kWholeTarget);
    AddQuad(overlay, quad, second, ClipRect{.x = 70, .y = 0, .width = 8, .height = 8});
    AddQuad(overlay, quad, second, kWholeTarget);
    REQUIRE(setup.target.DrawScene(SceneList(kBlack), setup.meshes, setup.textures, overlay).has_value());

    // The scene has no meshes: everything counted is in the part of the overlay.
    const FrameStats expected =
        kFrameStatsEnabled
            ? FrameStats{.scene = PassStats{},
                         .overlay =
                             PassStats{.samplers = 2, .draws = 3, .triangles = 6, .pipelineChanges = 1}}
            : FrameStats{};
    CHECK(setup.target.LastFrameStats() == expected);
}
