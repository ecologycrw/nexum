#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>

#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/DrawList.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::core::Vec3;
using nexum::platform::VideoSystem;
using nexum::platform::Window;
using nexum::platform::WindowOptions;
using nexum::render::Blit;
using nexum::render::DrawList;
using nexum::render::FrameOutcome;
using nexum::render::FrameStats;
using nexum::render::GpuDevice;
using nexum::render::GpuDeviceOptions;
using nexum::render::GroundCounts;
using nexum::render::GroundDraw;
using nexum::render::GroundStore;
using nexum::render::GroundVertex;
using nexum::render::LightGridSize;
using nexum::render::MeshDraw;
using nexum::render::MeshStore;
using nexum::render::MeshVertex;
using nexum::render::OverlayCommand;
using nexum::render::OverlayIndex;
using nexum::render::OverlayList;
using nexum::render::OverlayVertex;
using nexum::render::PaletteBone;
using nexum::render::PassStats;
using nexum::render::SceneList;
using nexum::render::TextureSize;
using nexum::render::TextureStack;
using nexum::render::TextureStore;
using nexum::render::WindowTarget;

TEST_CASE("a window connected to the GPU shows every cleared frame") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    const auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU window test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    MESSAGE("video driver: ", video->DriverName());

    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    constexpr int kFrames = 5;
    for (int frame = 0; frame < kFrames; ++frame) {
        CAPTURE(frame);
        const auto color = static_cast<std::uint8_t>(frame * 50);
        const auto outcome = target->PresentClear(Rgba8{color, 64, 128, 255});
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
        CHECK(*outcome == FrameOutcome::Shown);
    }
}

TEST_CASE("[0000-CA-10] a window shows frames that copy textures, and refuses a texture that is gone") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    const auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU copy test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto store = TextureStore::Create(*device, 2);
    REQUIRE(store.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    const auto texture = store->Upload(Image(32, 16, Rgba8{200, 50, 50, 255}));
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    DrawList list(Rgba8{0, 0, 64, 255});
    // The second copy is mostly outside the window: it is cut, not refused.
    REQUIRE(list.Add(Blit{.texture = *texture, .x = 10, .y = 10}).has_value());
    REQUIRE(list.Add(Blit{.texture = *texture, .x = 300, .y = 230}).has_value());

    constexpr int kFrames = 5;
    for (int frame = 0; frame < kFrames; ++frame) {
        CAPTURE(frame);
        const auto outcome = target->Present(list, *store);
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
        CHECK(*outcome == FrameOutcome::Shown);
    }

    REQUIRE(store->Release(*texture));
    const auto refused = target->Present(list, *store);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the draw list copies a texture that is not in the store");
}

TEST_CASE("a window target can be moved and keeps presenting") {
    auto video = VideoSystem::Start();
    REQUIRE(video.has_value());
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE(device.has_value());
    const auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU window test", .width = 160, .height = 120});
    REQUIRE(window.has_value());
    auto claimed = WindowTarget::Claim(*device, *window);
    REQUIRE(claimed.has_value());

    WindowTarget target = std::move(*claimed);
    const auto outcome = target.PresentClear(Rgba8{0, 0, 0, 255});
    REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
    CHECK(*outcome == FrameOutcome::Shown);
}

namespace {

// The bone of the palette that leaves every vertex where it is.
[[nodiscard]] PaletteBone IdentityBone() {
    return PaletteBone{.rows = {1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F, 0.0F, 0.0F, 0.0F, 1.0F, 0.0F}};
}

// A square of two triangles across the middle of the view, facing the camera.
[[nodiscard]] std::array<MeshVertex, 4> SquareCorners() {
    const auto corner = [](float x, float y) {
        return MeshVertex{.position = Vec3{x, y, 0.0F},
                          .normal = Vec3{0.0F, 0.0F, 1.0F},
                          .uv = Vec2{0.0F, 0.0F},
                          .positionBone = 0,
                          .normalBone = 0};
    };
    return {corner(-0.5F, -0.5F), corner(0.5F, -0.5F), corner(0.5F, 0.5F), corner(-0.5F, 0.5F)};
}

} // namespace

TEST_CASE("[0004-CA-15] a window shows scenes of 3D at the size it has, and refuses a mesh that is gone") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU scene test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto meshes = MeshStore::Create(*device, 1);
    REQUIRE(meshes.has_value());
    auto textures = TextureStore::Create(*device, 1);
    REQUIRE(textures.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    const std::array<MeshVertex, 4> corners = SquareCorners();
    const std::array<std::uint32_t, 6> indices{0, 1, 2, 0, 2, 3};
    const auto mesh = meshes->Upload(corners, indices);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    const auto texture = textures->Upload(Image(1, 1, Rgba8{.r = 200, .g = 50, .b = 50, .a = 255}));
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));

    SceneList list(Rgba8{.r = 0, .g = 0, .b = 64, .a = 255});
    list.SetViewProjection(
        nexum::core::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 3.0F) *
        nexum::core::LookAt(Vec3{0.0F, 0.0F, 2.0F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}));
    const std::array<PaletteBone, 1> bones{IdentityBone()};
    const auto firstBone = list.AddBones(bones);
    REQUIRE(firstBone.has_value());
    // Field by field: GCC warns about a designated initializer that leaves members out.
    MeshDraw draw;
    draw.mesh = *mesh;
    draw.texture = *texture;
    draw.firstBone = *firstBone;
    REQUIRE(list.Add(draw).has_value());

    // In the development build, each frame counts its one mesh in the scene part; the player build counts
    // nothing.
    const FrameStats expected =
        nexum::render::kFrameStatsEnabled
            ? FrameStats{.scene = PassStats{.samplers = 1, .draws = 1, .triangles = 2, .pipelineChanges = 1},
                         .overlay = PassStats{}}
            : FrameStats{};
    constexpr int kFrames = 3;
    const auto presentFrames = [&] {
        for (int frame = 0; frame < kFrames; ++frame) {
            CAPTURE(frame);
            const auto outcome = target->PresentScene(list, *meshes, *textures);
            REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
            CHECK(*outcome == FrameOutcome::Shown);
            CHECK(target->LastFrameStats() == expected);
        }
    };
    CHECK(target->SceneSize() == TextureSize{});
    presentFrames();
    const TextureSize first = target->SceneSize();
    CHECK(first.width > 0);
    CHECK(first.height > 0);
    // The depth follows the image of the window, which grows past the first depth: the window may take a few
    // frames to change its size.
    REQUIRE(window->Resize(640, 480).has_value());
    constexpr int kPatience = 300;
    for (int frame = 0; frame < kPatience && target->SceneSize() == first; ++frame) {
        const auto outcome = target->PresentScene(list, *meshes, *textures);
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
    }
    CHECK(target->SceneSize().width > first.width);
    CHECK(target->SceneSize().height > first.height);
    presentFrames();

    // A clear counts nothing.
    const auto cleared = target->PresentClear(Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
    REQUIRE_MESSAGE(cleared.has_value(), (cleared ? "" : cleared.error().message));
    CHECK(target->LastFrameStats() == FrameStats{});

    // A refused scene draws nothing, and changes nothing of the counts.
    presentFrames();
    REQUIRE(meshes->Release(*mesh));
    const auto refused = target->PresentScene(list, *meshes, *textures);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the scene draws a mesh that is not in the store");
    CHECK(target->LastFrameStats() == expected);
}

TEST_CASE("[0005-CA-05] a window shows a scene with an overlay, and refuses an overlay with a texture that "
          "is gone") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU overlay test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto meshes = MeshStore::Create(*device, 1);
    REQUIRE(meshes.has_value());
    auto textures = TextureStore::Create(*device, 1);
    REQUIRE(textures.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    const auto texture = textures->Upload(Image(1, 1, Rgba8{.r = 255, .g = 255, .b = 255, .a = 255}));
    REQUIRE_MESSAGE(texture.has_value(), (texture ? "" : texture.error().message));
    // A square of two triangles in the top-left corner of the window, half transparent.
    constexpr Rgba8 kColor{.r = 200, .g = 120, .b = 40, .a = 160};
    const std::array<OverlayVertex, 4> corners{
        OverlayVertex{.position = Vec2{10.0F, 10.0F}, .uv = Vec2{0.0F, 0.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{60.0F, 10.0F}, .uv = Vec2{1.0F, 0.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{60.0F, 60.0F}, .uv = Vec2{1.0F, 1.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{10.0F, 60.0F}, .uv = Vec2{0.0F, 1.0F}, .color = kColor}};
    const std::array<OverlayIndex, 6> indices{0, 1, 2, 0, 2, 3};
    OverlayList overlay;
    REQUIRE(overlay.AddVertices(corners).has_value());
    REQUIRE(overlay.AddIndices(indices).has_value());
    REQUIRE(overlay
                .AddCommand(OverlayCommand{.texture = *texture,
                                           .clip = {.x = 0, .y = 0, .width = 320, .height = 240},
                                           .firstIndex = 0,
                                           .indexCount = 6,
                                           .vertexOffset = 0})
                .has_value());
    const SceneList list(Rgba8{.r = 0, .g = 0, .b = 64, .a = 255});

    // In the development build, each frame counts the one command of the overlay in the overlay part, and the
    // scene without meshes counts nothing; the player build counts nothing.
    const FrameStats expected =
        nexum::render::kFrameStatsEnabled
            ? FrameStats{.scene = PassStats{},
                         .overlay =
                             PassStats{.samplers = 1, .draws = 1, .triangles = 2, .pipelineChanges = 1}}
            : FrameStats{};
    constexpr int kFrames = 3;
    for (int frame = 0; frame < kFrames; ++frame) {
        CAPTURE(frame);
        const auto outcome = target->PresentScene(list, *meshes, *textures, overlay);
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
        CHECK(*outcome == FrameOutcome::Shown);
        CHECK(target->LastFrameStats() == expected);
    }

    // A refused overlay draws nothing, and changes nothing of the counts.
    REQUIRE(textures->Release(*texture));
    const auto refused = target->PresentScene(list, *meshes, *textures, overlay);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the overlay draws a texture that is not in the store");
    CHECK(target->LastFrameStats() == expected);
}

TEST_CASE("[0006-CA-11] a window counts the scene of a frame apart from the overlay over it") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto window = Window::Open(
        *video, WindowOptions{.title = "Nexum GPU frame parts test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto meshes = MeshStore::Create(*device, 1);
    REQUIRE(meshes.has_value());
    auto textures = TextureStore::Create(*device, 2);
    REQUIRE(textures.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    // The scene: the square across the middle of the view, one mesh of two triangles.
    const std::array<MeshVertex, 4> squareCorners = SquareCorners();
    const std::array<std::uint32_t, 6> squareIndices{0, 1, 2, 0, 2, 3};
    const auto mesh = meshes->Upload(squareCorners, squareIndices);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    const auto red = textures->Upload(Image(1, 1, Rgba8{.r = 200, .g = 50, .b = 50, .a = 255}));
    REQUIRE_MESSAGE(red.has_value(), (red ? "" : red.error().message));
    const auto white = textures->Upload(Image(1, 1, Rgba8{.r = 255, .g = 255, .b = 255, .a = 255}));
    REQUIRE_MESSAGE(white.has_value(), (white ? "" : white.error().message));
    SceneList list(Rgba8{.r = 0, .g = 0, .b = 64, .a = 255});
    list.SetViewProjection(
        nexum::core::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 3.0F) *
        nexum::core::LookAt(Vec3{0.0F, 0.0F, 2.0F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}));
    const std::array<PaletteBone, 1> bones{IdentityBone()};
    const auto firstBone = list.AddBones(bones);
    REQUIRE(firstBone.has_value());
    // Field by field: GCC warns about a designated initializer that leaves members out.
    MeshDraw draw;
    draw.mesh = *mesh;
    draw.texture = *red;
    draw.firstBone = *firstBone;
    REQUIRE(list.Add(draw).has_value());

    // The overlay: two squares in the top-left corner of the window, each with its own texture, so the
    // overlay binds two textures.
    constexpr Rgba8 kColor{.r = 200, .g = 120, .b = 40, .a = 160};
    const std::array<OverlayVertex, 4> corners{
        OverlayVertex{.position = Vec2{10.0F, 10.0F}, .uv = Vec2{0.0F, 0.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{60.0F, 10.0F}, .uv = Vec2{1.0F, 0.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{60.0F, 60.0F}, .uv = Vec2{1.0F, 1.0F}, .color = kColor},
        OverlayVertex{.position = Vec2{10.0F, 60.0F}, .uv = Vec2{0.0F, 1.0F}, .color = kColor}};
    const std::array<OverlayIndex, 6> indices{0, 1, 2, 0, 2, 3};
    OverlayList overlay;
    REQUIRE(overlay.AddVertices(corners).has_value());
    REQUIRE(overlay.AddIndices(indices).has_value());
    for (const auto texture : {*white, *red}) {
        REQUIRE(overlay
                    .AddCommand(OverlayCommand{.texture = texture,
                                               .clip = {.x = 0, .y = 0, .width = 320, .height = 240},
                                               .firstIndex = 0,
                                               .indexCount = 6,
                                               .vertexOffset = 0})
                    .has_value());
    }

    // In the development build, the mesh is counted only in the scene part, and the two commands only in the
    // overlay part; the player build counts nothing.
    const FrameStats expected =
        nexum::render::kFrameStatsEnabled
            ? FrameStats{.scene = PassStats{.samplers = 1, .draws = 1, .triangles = 2, .pipelineChanges = 1},
                         .overlay =
                             PassStats{.samplers = 2, .draws = 2, .triangles = 4, .pipelineChanges = 1}}
            : FrameStats{};
    constexpr int kFrames = 3;
    for (int frame = 0; frame < kFrames; ++frame) {
        CAPTURE(frame);
        const auto outcome = target->PresentScene(list, *meshes, *textures, overlay);
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
        CHECK(*outcome == FrameOutcome::Shown);
        const FrameStats stats = target->LastFrameStats();
        CHECK(stats.scene == expected.scene);
        CHECK(stats.overlay == expected.overlay);
    }

    // The same scene without the overlay keeps its part, and the overlay part is empty.
    const auto alone = target->PresentScene(list, *meshes, *textures);
    REQUIRE_MESSAGE(alone.has_value(), (alone ? "" : alone.error().message));
    CHECK(*alone == FrameOutcome::Shown);
    CHECK(target->LastFrameStats() == FrameStats{.scene = expected.scene, .overlay = PassStats{}});
}

TEST_CASE(
    "[0010-CA-16] a window shows a scene with a ground, alone and under an overlay, and refuses it without "
    "its store") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU ground test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto meshes = MeshStore::Create(*device, 1);
    REQUIRE(meshes.has_value());
    auto textures = TextureStore::Create(*device, 1);
    REQUIRE(textures.has_value());
    auto grounds = GroundStore::Create(*device, GroundCounts{.meshes = 1, .textures = 1, .lights = 1});
    REQUIRE(grounds.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    // One cell across the middle of the view, with one texture and the same light at its corners.
    const std::array<MeshVertex, 4> corners = SquareCorners();
    std::array<GroundVertex, 4> cell;
    for (std::size_t corner = 0; corner < cell.size(); ++corner) {
        cell.at(corner).position = corners.at(corner).position;
    }
    const std::array images{Image(1, 1, Rgba8{.r = 90, .g = 150, .b = 60, .a = 255})};
    const auto stack = TextureStack::Create(images);
    REQUIRE(stack.has_value());
    const std::array light{Rgba8{.r = 200, .g = 200, .b = 200, .a = 255}};
    const auto part = grounds->UploadMesh(cell);
    REQUIRE_MESSAGE(part.has_value(), (part ? "" : part.error().message));
    const auto pile = grounds->UploadTextures(*stack);
    REQUIRE_MESSAGE(pile.has_value(), (pile ? "" : pile.error().message));
    const auto lit = grounds->UploadLight(LightGridSize{.columns = 1, .rows = 1}, light);
    REQUIRE_MESSAGE(lit.has_value(), (lit ? "" : lit.error().message));
    SceneList list(Rgba8{.r = 0, .g = 0, .b = 64, .a = 255});
    list.SetViewProjection(
        nexum::core::Orthographic(-1.0F, 1.0F, -1.0F, 1.0F, 1.0F, 3.0F) *
        nexum::core::LookAt(Vec3{0.0F, 0.0F, 2.0F}, Vec3{0.0F, 0.0F, 0.0F}, Vec3{0.0F, 1.0F, 0.0F}));
    list.SetGround(GroundDraw{.textures = *pile, .light = *lit});
    REQUIRE(list.AddGroundPart(*part).has_value());

    const FrameStats expected =
        nexum::render::kFrameStatsEnabled
            ? FrameStats{.ground = PassStats{.samplers = 1, .draws = 1, .triangles = 2, .pipelineChanges = 1},
                         .scene = PassStats{},
                         .overlay = PassStats{}}
            : FrameStats{};
    const OverlayList empty;
    for (int frame = 0; frame < 3; ++frame) {
        CAPTURE(frame);
        const auto alone = target->PresentScene(list, *meshes, *textures, *grounds);
        REQUIRE_MESSAGE(alone.has_value(), (alone ? "" : alone.error().message));
        CHECK(*alone == FrameOutcome::Shown);
        CHECK(target->LastFrameStats() == expected);
        const auto under = target->PresentScene(list, *meshes, *textures, *grounds, empty);
        REQUIRE_MESSAGE(under.has_value(), (under ? "" : under.error().message));
        CHECK(*under == FrameOutcome::Shown);
        CHECK(target->LastFrameStats() == expected);
    }

    const auto refused = target->PresentScene(list, *meshes, *textures);
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the scene draws a ground, but it came without a store of grounds");
    const auto refusedUnder = target->PresentScene(list, *meshes, *textures, empty);
    REQUIRE_FALSE(refusedUnder.has_value());
    CHECK(refusedUnder.error().message == refused.error().message);
    CHECK(target->LastFrameStats() == expected);
}

TEST_CASE("a window says how long each frame waited for the screen") {
    auto video = VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = GpuDevice::Create(*video, GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    const auto window =
        Window::Open(*video, WindowOptions{.title = "Nexum GPU wait test", .width = 320, .height = 240});
    REQUIRE_MESSAGE(window.has_value(), (window ? "" : window.error().message));
    auto meshes = MeshStore::Create(*device, 1);
    REQUIRE(meshes.has_value());
    auto textures = TextureStore::Create(*device, 1);
    REQUIRE(textures.has_value());
    auto target = WindowTarget::Claim(*device, *window);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));

    // The three ways of showing a frame.
    const DrawList copies;
    const SceneList scene;
    std::function<nexum::core::Result<FrameOutcome>()> show;
    SUBCASE("a clear") {
        show = [&] { return target->PresentClear(Rgba8{0, 64, 128, 255}); };
    }
    SUBCASE("copies") {
        show = [&] { return target->Present(copies, *textures); };
    }
    SUBCASE("a scene") {
        show = [&] { return target->PresentScene(scene, *meshes, *textures); };
    }
    CHECK(target->LastScreenWait() == std::chrono::nanoseconds{0});
    for (int frame = 0; frame < 5; ++frame) {
        CAPTURE(frame);
        const nexum::time::MonotonicClock clock;
        const auto outcome = show();
        const nexum::time::Seconds took = clock.Elapsed();
        REQUIRE_MESSAGE(outcome.has_value(), (outcome ? "" : outcome.error().message));
        // The image never comes in no time at all, and the wait is a part of the time of its own frame.
        CHECK(target->LastScreenWait() > std::chrono::nanoseconds{0});
        CHECK(nexum::time::Seconds{target->LastScreenWait()} < took);
    }

    // A frame that is refused never asks for the image, and changes nothing of the wait.
    const std::chrono::nanoseconds last = target->LastScreenWait();
    DrawList refused;
    REQUIRE(refused.Add(Blit{}).has_value());
    CHECK_FALSE(target->Present(refused, *textures).has_value());
    CHECK(target->LastScreenWait() == last);
}
