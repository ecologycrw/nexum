#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>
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
using nexum::render::TextureSampling;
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

// Runs the check with each backend this system offers, on a device, stores and a target of its own. At least
// one backend must start.
void OnEveryBackend(void (*check)(OverlaySetup&)) {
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
        check(setup);
    }
    CHECK(started >= 1);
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

// --- The sampling of each texture (CA-12 of slice 8)
// ----------------------------------------------------------

constexpr Rgba8 kGray{.r = 90, .g = 90, .b = 90, .a = 255};
constexpr Rgba8 kYellow{.r = 255, .g = 255, .b = 0, .a = 255};

// Each card rounds the weights of a mix its own way. At the sizes of these tests, a smooth texture changes by
// up to 32 levels from a pixel to the next one, and a sharp one by up to 255.
constexpr int kMixTolerance = 8;

// Six texels, 3 × 2, each one far from its neighbors in at least one channel.
Image MakePatches() {
    auto image = Image::FromPixels(3, 2, std::vector<Rgba8>{kRed, kGreen, kBlue, kWhite, kBlack, kYellow});
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    return std::move(*image);
}

TextureHandle UploadPatches(TextureStore& textures, TextureSampling sampling) {
    auto texture = textures.Upload(MakePatches(), sampling);
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    return *texture;
}

// Where an overlay draws a whole image: a rectangle of the target, in whole pixels.
struct Place {
    std::uint32_t left = 0;
    std::uint32_t top = 0;
    std::uint32_t width = 0;
    std::uint32_t height = 0;
};

// With the image of 3 × 2 texels: 16 pixels for each texel, so the edges between the texels fall between two
// pixels; and 16.7 × 18.5 pixels for each one, so they fall inside a pixel.
constexpr Place kWholeZoom{.left = 8, .top = 8, .width = 48, .height = 32};
constexpr Place kBrokenZoom{.left = 7, .top = 9, .width = 50, .height = 37};

void AddImage(OverlayList& list, TextureHandle texture, const Place& place) {
    AddQuad(list,
            Quad{.left = static_cast<float>(place.left),
                 .top = static_cast<float>(place.top),
                 .right = static_cast<float>(place.left + place.width),
                 .bottom = static_cast<float>(place.top + place.height),
                 .color = kWhite},
            texture, kWholeTarget);
}

// The texel that holds a point of the image, in texels from its top-left corner.
Rgba8 TexelAt(const Image& image, Vec2 point) {
    return image.At(static_cast<std::uint32_t>(point.x), static_cast<std::uint32_t>(point.y));
}

// The four texels whose centers are around a point of the image, each one weighted by how near it is. Beyond
// the centers of the last texels, the color is theirs.
Rgba8 MixAt(const Image& image, Vec2 point) {
    const auto lastColumn = static_cast<float>(image.Width() - 1);
    const auto lastRow = static_cast<float>(image.Height() - 1);
    const float x = std::clamp(point.x - 0.5F, 0.0F, lastColumn);
    const float y = std::clamp(point.y - 0.5F, 0.0F, lastRow);
    const float left = std::floor(x);
    const float top = std::floor(y);
    const float right = std::min(left + 1.0F, lastColumn);
    const float bottom = std::min(top + 1.0F, lastRow);
    const Rgba8 topLeft = TexelAt(image, Vec2{left, top});
    const Rgba8 topRight = TexelAt(image, Vec2{right, top});
    const Rgba8 bottomLeft = TexelAt(image, Vec2{left, bottom});
    const Rgba8 bottomRight = TexelAt(image, Vec2{right, bottom});
    const auto mix = [&](std::uint8_t Rgba8::* channel) {
        const float above =
            std::lerp(static_cast<float>(topLeft.*channel), static_cast<float>(topRight.*channel), x - left);
        const float below = std::lerp(static_cast<float>(bottomLeft.*channel),
                                      static_cast<float>(bottomRight.*channel), x - left);
        return static_cast<std::uint8_t>(std::lround(std::lerp(above, below, y - top)));
    };
    return Rgba8{.r = mix(&Rgba8::r), .g = mix(&Rgba8::g), .b = mix(&Rgba8::b), .a = mix(&Rgba8::a)};
}

// Whether the edge between two texels is less than one pixel away, in a row or a column of an image with
// `texels` drawn over `pixels`. `point` is in texels.
bool NearAnEdge(float point, std::uint32_t texels, std::uint32_t pixels) {
    const float edge = std::round(point);
    const bool between = edge > 0.0F && edge < static_cast<float>(texels);
    const float pixelsForEach = static_cast<float>(pixels) / static_cast<float>(texels);
    return between && std::abs(point - edge) * pixelsForEach < 1.0F;
}

// Writes on `expected` the image as its sampling draws it at the place, worked out on the CPU for the center
// of each pixel. Beside an edge between two texels, each card rounds a sharp texture its own way: those
// pixels keep what the card drew, in `drawn`, and so are not compared.
void PaintExpected(Image& expected, const Image& drawn, const Image& image, TextureSampling sampling,
                   const Place& place) {
    for (std::uint32_t row = 0; row < place.height; ++row) {
        for (std::uint32_t column = 0; column < place.width; ++column) {
            const Vec2 point{(static_cast<float>(column) + 0.5F) * static_cast<float>(image.Width()) /
                                 static_cast<float>(place.width),
                             (static_cast<float>(row) + 0.5F) * static_cast<float>(image.Height()) /
                                 static_cast<float>(place.height)};
            Rgba8& pixel = expected.At(place.left + column, place.top + row);
            if (sampling == TextureSampling::Smooth) {
                pixel = MixAt(image, point);
            } else if (NearAnEdge(point.x, image.Width(), place.width) ||
                       NearAnEdge(point.y, image.Height(), place.height)) {
                pixel = drawn.At(place.left + column, place.top + row);
            } else {
                pixel = TexelAt(image, point);
            }
        }
    }
}

// Draws the patches alone at the place, and returns the target.
Image DrawPatches(OverlaySetup& setup, TextureHandle texture, const Place& place) {
    OverlayList overlay;
    AddImage(overlay, texture, place);
    return DrawAndRead(setup, kGray, overlay);
}

// The pixels of a sharp texture have the whole color of their texel, with no tolerance, up to one pixel from
// each edge.
void CheckSharp(OverlaySetup& setup) {
    const TextureHandle sharp = UploadPatches(setup.textures, TextureSampling::Sharp);
    for (const Place& place : {kWholeZoom, kBrokenZoom}) {
        CAPTURE(place.width);
        const Image drawn = DrawPatches(setup, sharp, place);
        Image expected(kTargetSize.width, kTargetSize.height, kGray);
        PaintExpected(expected, drawn, MakePatches(), TextureSampling::Sharp, place);
        CheckSameImage(drawn, expected);
    }
}

// Drawn smaller than it is, a sharp texture does not mix either: over 2 pixels, the centers of the pixels
// fall at 1.25 and 3.75 of the 5 texels, a quarter of a texel from an edge.
void CheckSharpWhenSmaller(OverlaySetup& setup) {
    auto image = Image::FromPixels(5, 1, std::vector<Rgba8>{kWhite, kRed, kWhite, kBlue, kWhite});
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    const auto sharp = setup.textures.Upload(*image, TextureSampling::Sharp);
    REQUIRE_MESSAGE(sharp.has_value(), (sharp ? "" : sharp.error().message));
    OverlayList overlay;
    AddImage(overlay, *sharp, Place{.left = 20, .top = 20, .width = 2, .height = 2});

    Image expected(kTargetSize.width, kTargetSize.height, kGray);
    Fill(expected, 20, 20, 21, 22, kRed);
    Fill(expected, 21, 20, 22, 22, kBlue);
    CheckSameImage(DrawAndRead(setup, kGray, overlay), expected);
}

// A smooth texture mixes its texels, and so does one uploaded without a sampling, pixel by pixel the same.
void CheckSmoothIsTheDefault(OverlaySetup& setup) {
    const TextureHandle smooth = UploadPatches(setup.textures, TextureSampling::Smooth);
    const TextureHandle unsaid = UploadImage(setup.textures, MakePatches());
    for (const Place& place : {kWholeZoom, kBrokenZoom}) {
        CAPTURE(place.width);
        const Image drawn = DrawPatches(setup, unsaid, place);
        Image expected(kTargetSize.width, kTargetSize.height, kGray);
        PaintExpected(expected, drawn, MakePatches(), TextureSampling::Smooth, place);
        CheckSimilarImage(drawn, expected, kMixTolerance);
        CheckSameImage(DrawPatches(setup, smooth, place), drawn);
    }
}

// The same image twice in the store, smooth and sharp, in one overlay: the sampling changes with the texture,
// both ways, and two commands in a row with the same texture bind it once.
void CheckBothInOneOverlay(OverlaySetup& setup) {
    const TextureHandle smooth = UploadPatches(setup.textures, TextureSampling::Smooth);
    const TextureHandle sharp = UploadPatches(setup.textures, TextureSampling::Sharp);
    struct Drawn {
        TextureHandle texture;
        TextureSampling sampling;
        Place place;
    };
    const std::array commands{
        Drawn{smooth, TextureSampling::Smooth, Place{.left = 2, .top = 4, .width = 24, .height = 16}},
        Drawn{sharp, TextureSampling::Sharp, Place{.left = 34, .top = 4, .width = 24, .height = 16}},
        Drawn{sharp, TextureSampling::Sharp, Place{.left = 2, .top = 36, .width = 24, .height = 16}},
        Drawn{smooth, TextureSampling::Smooth, Place{.left = 34, .top = 36, .width = 24, .height = 16}}};
    OverlayList overlay;
    for (const Drawn& command : commands) {
        AddImage(overlay, command.texture, command.place);
    }
    const Image drawn = DrawAndRead(setup, kGray, overlay);
    const FrameStats stats = setup.target.LastFrameStats();

    Image expected(kTargetSize.width, kTargetSize.height, kGray);
    for (const Drawn& command : commands) {
        PaintExpected(expected, drawn, MakePatches(), command.sampling, command.place);
    }
    CheckSimilarImage(drawn, expected, kMixTolerance);
    CHECK(stats.overlay == (kFrameStatsEnabled
                                ? PassStats{.samplers = 3, .draws = 4, .triangles = 8, .pipelineChanges = 1}
                                : PassStats{}));
}

} // namespace

TEST_CASE(
    "[0005-CA-05] every backend this system offers draws the overlay over the scene as the plan computes "
    "it") {
    OnEveryBackend([](OverlaySetup& setup) {
        CheckTextureTimesColor(setup);
        CheckAlphaMix(setup);
        CheckClip(setup);
    });
}

TEST_CASE(
    "[0008-CA-12] in every backend, each pixel of a sharp texture has the whole color of its texel up to "
    "near the edges, drawn larger or smaller") {
    OnEveryBackend([](OverlaySetup& setup) {
        CheckSharp(setup);
        CheckSharpWhenSmaller(setup);
    });
}

TEST_CASE(
    "[0008-CA-12] in every backend, a smooth texture mixes its texels, and a texture is smooth when its "
    "upload says nothing") {
    OnEveryBackend(CheckSmoothIsTheDefault);
}

TEST_CASE(
    "[0008-CA-12] in every backend, a smooth and a sharp texture are drawn in one overlay, each with its "
    "own sampling, and each texture bound counts one sampler") {
    OnEveryBackend(CheckBothInOneOverlay);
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
