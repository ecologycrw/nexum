#pragma once

// The model of the test and everything a model viewer needs, for the tests of its screen
// (ModelViewerTest.cpp, CA-15 of slice 4 and CA-12 and CA-13 of slice 5), of its list of models and its
// panels and inspectors (ModelListTest.cpp, ViewerPanelsTest.cpp and ViewerInspectorsTest.cpp, CA-11 and
// CA-12 of slice 5) and of its frames (ViewerFrameAllocationTest.cpp, CA-17), and, without the viewer, for
// the tests of the opening of its figures (FigureOpeningTest.cpp, CA-08 of slice 6), only in the development
// build. The setup takes the output of its log, because the frame test needs one that asks for no memory.

#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Assets/MaterialTags.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Assets/Texture.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Core/Sha256.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerTestCache.hpp"

namespace viewer_setup {

using Bytes = std::vector<std::byte>;

// The model of the test, by its name and by its path in the cache, and its texture.
inline constexpr std::string_view kModelName = "test/model";
inline constexpr std::string_view kModelPath = "models/test/model.nxmodel";
inline constexpr std::string_view kSkinPath = "textures/test/skin.jpg.ktx2";
// Longer than any test waits for a worker that works.
inline constexpr nexum::time::Seconds kPatience{60.0};
inline constexpr nexum::time::Seconds kNoTime{0.0};
inline constexpr nexum::render::TargetSize kTarget{.width = 64, .height = 48};
inline constexpr nexum::core::Rgba8 kSkinColor{.r = 250, .g = 0, .b = 0, .a = 255};

// A source of the test with its files in memory. The reading of each model waits `delay`.
class MemorySource final : public nexum::assets::VfsSource {
public:
    using File = viewer_test_cache::CacheFile;

    MemorySource(std::vector<File> files, std::chrono::milliseconds delay)
        : m_files(std::move(files)), m_delay(delay) {
        for (const File& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] nexum::core::Result<Bytes> Read(std::size_t index, std::size_t limit) const override {
        const File& file = m_files.at(index);
        if (file.name.starts_with("models/")) {
            std::this_thread::sleep_for(m_delay);
        }
        if (file.bytes.size() > limit) {
            return nexum::core::MakeError("the test file is larger than the limit");
        }
        return file.bytes;
    }

private:
    std::vector<File> m_files;
    std::vector<std::string> m_names;
    std::chrono::milliseconds m_delay;
};

[[nodiscard]] inline nexum::assets::ModelVertex Corner(float x, float y, float z) {
    return nexum::assets::ModelVertex{.position = nexum::core::Vec3{x, y, z},
                                      .normal = nexum::core::Vec3{0.0F, -1.0F, 0.0F},
                                      .uv = nexum::core::Vec2{0.0F, 0.0F},
                                      .positionBone = 0,
                                      .normalBone = 0};
}

// A clip of the root: `keys` keys, the key k at `start` plus 0.1 k in Z.
[[nodiscard]] inline nexum::assets::ModelClip RootClip(std::uint16_t keys, nexum::core::Vec3 start) {
    nexum::assets::ModelClip clip;
    clip.keyCount = keys;
    for (std::uint16_t key = 0; key < keys; ++key) {
        clip.positions.push_back(start + nexum::core::Vec3{0.0F, 0.0F, 0.1F * static_cast<float>(key)});
        // The identity.
        clip.rotations.push_back(nexum::core::Quat{});
        clip.eulerAngles.push_back(nexum::core::Vec3{0.0F, 0.0F, 0.0F});
    }
    return clip;
}

// One bone, and three clips: 4 keys, none and 1. A square 2 wide and 2 tall that faces −Y, where the front of
// a MU model looks; a triangle hidden by the prefix hid; a triangle whose texture is not in the cache, a
// little in front of the square; and a mesh with nothing to draw.
[[nodiscard]] inline nexum::assets::Model TestModel() {
    nexum::assets::Model model;
    model.conversionVersion = 1;
    model.source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("viewer"))));
    model.bones = {nexum::assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    model.clips = {RootClip(4, nexum::core::Vec3{0.25F, 0.0F, 0.0F}), RootClip(0, nexum::core::Vec3{}),
                   RootClip(1, nexum::core::Vec3{0.0F, 0.0F, 3.0F})};
    model.materials = {
        nexum::assets::ModelMaterial{.texture = "skin.jpg", .tags = 0},
        nexum::assets::ModelMaterial{.texture = "hidden", .tags = mu::assets::kMaterialHiddenMesh},
        nexum::assets::ModelMaterial{.texture = "missing.jpg", .tags = 0}};
    nexum::assets::ModelMesh square;
    square.material = 0;
    square.vertices = {Corner(-1.0F, 0.0F, 0.0F), Corner(1.0F, 0.0F, 0.0F), Corner(1.0F, 0.0F, 2.0F),
                       Corner(-1.0F, 0.0F, 2.0F)};
    square.indices = {0, 1, 2, 0, 2, 3};
    nexum::assets::ModelMesh hidden;
    hidden.material = 1;
    hidden.vertices = {Corner(0.0F, 0.0F, 0.0F), Corner(0.5F, 0.0F, 0.0F), Corner(0.0F, 0.0F, 0.5F)};
    hidden.indices = {0, 1, 2};
    nexum::assets::ModelMesh missing;
    missing.material = 2;
    missing.vertices = {Corner(-1.0F, -0.01F, 0.0F), Corner(-0.5F, -0.01F, 0.0F),
                        Corner(-1.0F, -0.01F, 0.5F)};
    missing.indices = {0, 1, 2};
    nexum::assets::ModelMesh empty;
    empty.material = 0;
    model.meshes = {square, hidden, missing, empty};
    return model;
}

[[nodiscard]] inline Bytes BytesOf(const nexum::assets::Model& model) {
    auto bytes = nexum::assets::WriteModel(model);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

[[nodiscard]] inline Bytes SkinBytes() {
    const nexum::assets::Texture texture{
        .image = nexum::core::Image(4, 4, kSkinColor),
        .original = nexum::assets::TextureSize{.width = 4, .height = 4},
        .logical = nexum::assets::TextureSize{.width = 4, .height = 4},
        .hasAlpha = false,
        .hasHoles = false,
        .conversionVersion = 1,
        .source = nexum::core::Sha256Of(std::as_bytes(std::span(std::string_view("skin"))))};
    auto bytes = nexum::assets::WriteTexture(texture);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

// Everything a viewer needs, destroyed in the right order: the viewer (none from MakeLoaderSetup), the
// loader, the workers, the VFS that they read, the stores, the device and, last, the log, which `Sink` writes
// to.
template <typename Sink>
struct Setup {
    Sink sink;
    nexum::debug::Logger log{sink};
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;
    nexum::render::MeshStore meshes;
    nexum::render::TextureStore textures;
    nexum::assets::Vfs vfs;
    std::unique_ptr<nexum::jobs::JobSystem> workers;
    std::unique_ptr<nexum::assets::ModelLoader> loader;
    std::unique_ptr<mu::viewer::ModelViewer> viewer;

    Setup(nexum::platform::VideoSystem startedVideo, nexum::render::GpuDevice createdDevice,
          nexum::render::MeshStore meshStore, nexum::render::TextureStore textureStore)
        : video(std::move(startedVideo)), device(std::move(createdDevice)), meshes(std::move(meshStore)),
          textures(std::move(textureStore)) {}
};

// Everything a viewer needs but the viewer, with the cache that `source` has: for the tests of the opening of
// the figures (FigureOpeningTest.cpp), which use the loader without a viewer.
template <typename Sink>
[[nodiscard]] std::unique_ptr<Setup<Sink>> MakeLoaderSetup(std::unique_ptr<nexum::assets::VfsSource> source) {
    auto video = nexum::platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = nexum::render::GpuDevice::Create(*video, nexum::render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto meshes = nexum::render::MeshStore::Create(*device, 8);
    REQUIRE(meshes.has_value());
    auto textures = nexum::render::TextureStore::Create(*device, 8);
    REQUIRE(textures.has_value());
    auto setup = std::make_unique<Setup<Sink>>(std::move(*video), std::move(*device), std::move(*meshes),
                                               std::move(*textures));
    const auto mounted = setup->vfs.Mount(std::move(source), 0);
    REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));
    setup->workers = std::move(*workers);
    setup->loader = std::make_unique<nexum::assets::ModelLoader>(*setup->workers, setup->vfs, setup->meshes,
                                                                 setup->textures);
    return setup;
}

// A viewer without a model, with a cache in memory that has `files`. The models opened look for their
// textures in `textureFolders`, or in their own folder.
template <typename Sink>
[[nodiscard]] std::unique_ptr<Setup<Sink>> MakeSetupOf(std::vector<MemorySource::File> files,
                                                       std::chrono::milliseconds delay,
                                                       std::vector<std::string> textureFolders) {
    auto setup = MakeLoaderSetup<Sink>(std::make_unique<MemorySource>(std::move(files), delay));
    setup->viewer = mu::viewer::ModelViewer::Start(*setup->workers, *setup->loader, std::move(textureFolders),
                                                   setup->log, nexum::time::Seconds{0.0});
    return setup;
}

// A viewer without a model, with a cache in memory that has `model` as test/model, the texture skin.jpg in
// its folder, and the files of `more`. The models opened look for their textures in `textureFolders`, or in
// their own folder.
template <typename Sink>
[[nodiscard]] std::unique_ptr<Setup<Sink>>
MakeEmptySetup(Bytes model, std::chrono::milliseconds delay = std::chrono::milliseconds{0},
               std::vector<MemorySource::File> more = {}, std::vector<std::string> textureFolders = {}) {
    std::vector<MemorySource::File> files{{.name = std::string(kModelPath), .bytes = std::move(model)},
                                          {.name = std::string(kSkinPath), .bytes = SkinBytes()}};
    for (MemorySource::File& file : more) {
        files.push_back(std::move(file));
    }
    return MakeSetupOf<Sink>(std::move(files), delay, std::move(textureFolders));
}

// A viewer that starts loading the model test/model, `model`, from the cache of MakeEmptySetup.
template <typename Sink>
[[nodiscard]] std::unique_ptr<Setup<Sink>>
MakeSetup(Bytes model, std::chrono::milliseconds delay = std::chrono::milliseconds{0},
          std::vector<MemorySource::File> more = {}) {
    auto setup = MakeEmptySetup<Sink>(std::move(model), delay, std::move(more));
    const auto opened = setup->viewer->Open(kModelName);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
    return setup;
}

template <typename Sink>
void RunFrame(Setup<Sink>& setup, nexum::time::Seconds frameTime) {
    const auto framed = setup.viewer->Frame(nexum::time::Seconds{0.0}, frameTime, kTarget);
    REQUIRE_MESSAGE(framed.has_value(), (framed ? "" : framed.error().message));
}

// Frames without ticks until no model loads or waits: the model asked is shown, or it could not be opened.
template <typename Sink>
void WaitForTheLoading(Setup<Sink>& setup) {
    const nexum::time::MonotonicClock clock;
    while (setup.viewer->Loading() && clock.Elapsed() < kPatience) {
        RunFrame(setup, kNoTime);
        if (setup.viewer->Loading()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    REQUIRE_FALSE(setup.viewer->Loading());
}

// Frames without ticks until the model is shown.
template <typename Sink>
void WaitForTheModel(Setup<Sink>& setup) {
    WaitForTheLoading(setup);
    REQUIRE(setup.viewer->ModelShown());
}

[[nodiscard]] inline nexum::platform::Event KeyEvent(nexum::platform::Key key, bool repeated = false) {
    nexum::platform::Event event;
    event.kind = nexum::platform::EventKind::KeyPressed;
    event.key = key;
    event.repeated = repeated;
    return event;
}

[[nodiscard]] inline nexum::platform::Event MouseEvent(nexum::platform::EventKind kind) {
    nexum::platform::Event event;
    event.kind = kind;
    event.button = nexum::platform::MouseButton::Left;
    return event;
}

[[nodiscard]] inline nexum::platform::Event MoveEvent(nexum::core::Vec2 motion) {
    nexum::platform::Event event;
    event.kind = nexum::platform::EventKind::PointerMoved;
    event.motion = motion;
    return event;
}

[[nodiscard]] inline nexum::platform::Event WheelEvent(float steps) {
    nexum::platform::Event event;
    event.kind = nexum::platform::EventKind::WheelTurned;
    event.wheel = nexum::core::Vec2{0.0F, steps};
    return event;
}

} // namespace viewer_setup
