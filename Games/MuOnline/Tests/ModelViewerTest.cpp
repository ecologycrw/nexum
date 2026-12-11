// The screen of the model viewer (CA-15 of slice 4): the background alone while a worker reads the model,
// then the model drawn with its textures and playing its first clip; the keys and the mouse of the plan; the
// clips of 0 or 1 key; a model without keys; and a model that cannot be loaded. The keys are also tried by
// hand in the real window (the report of the slice).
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
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using mu::viewer::ModelViewer;
using mu::viewer::ViewerAnswer;
using nexum::animation::ClipEnd;
using nexum::time::Seconds;
using Bytes = std::vector<std::byte>;

constexpr std::string_view kModelPath = "models/test/model.nxmodel";
constexpr std::string_view kSkinPath = "textures/test/skin.jpg.ktx2";
// Longer than any test waits for a worker that works.
constexpr Seconds kPatience{60.0};
constexpr Seconds kOneTick{0.04};
constexpr Seconds kNoTime{0.0};
constexpr render::TargetSize kTarget{.width = 64, .height = 48};
constexpr core::Rgba8 kSkinColor{.r = 250, .g = 0, .b = 0, .a = 255};

// A source of the test with its files in memory. The reading of the model waits `delay`.
class MemorySource final : public assets::VfsSource {
public:
    struct File {
        std::string name;
        Bytes bytes;
    };

    MemorySource(std::vector<File> files, std::chrono::milliseconds delay)
        : m_files(std::move(files)), m_delay(delay) {
        for (const File& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] core::Result<Bytes> Read(std::size_t index, std::size_t limit) const override {
        const File& file = m_files.at(index);
        if (file.name == kModelPath) {
            std::this_thread::sleep_for(m_delay);
        }
        if (file.bytes.size() > limit) {
            return core::MakeError("the test file is larger than the limit");
        }
        return file.bytes;
    }

private:
    std::vector<File> m_files;
    std::vector<std::string> m_names;
    std::chrono::milliseconds m_delay;
};

[[nodiscard]] assets::ModelVertex Corner(float x, float y, float z) {
    return assets::ModelVertex{.position = core::Vec3{x, y, z},
                               .normal = core::Vec3{0.0F, -1.0F, 0.0F},
                               .uv = core::Vec2{0.0F, 0.0F},
                               .positionBone = 0,
                               .normalBone = 0};
}

// A clip of the root: `keys` keys, the key k at `start` plus 0.1 k in Z.
[[nodiscard]] assets::ModelClip RootClip(std::uint16_t keys, core::Vec3 start) {
    assets::ModelClip clip;
    clip.keyCount = keys;
    for (std::uint16_t key = 0; key < keys; ++key) {
        clip.positions.push_back(start + core::Vec3{0.0F, 0.0F, 0.1F * static_cast<float>(key)});
        // The identity.
        clip.rotations.push_back(core::Quat{});
        clip.eulerAngles.push_back(core::Vec3{0.0F, 0.0F, 0.0F});
    }
    return clip;
}

// One bone, and three clips: 4 keys, none and 1. A square 2 wide and 2 tall that faces −Y, where the front of
// a MU model looks; a triangle hidden by the prefix hid; a triangle whose texture is not in the cache, a
// little in front of the square; and a mesh with nothing to draw.
[[nodiscard]] assets::Model TestModel() {
    assets::Model model;
    model.conversionVersion = 1;
    model.source = core::Sha256Of(std::as_bytes(std::span(std::string_view("viewer"))));
    model.bones = {assets::ModelBone{.name = "root", .parent = -1, .empty = false}};
    model.clips = {RootClip(4, core::Vec3{0.25F, 0.0F, 0.0F}), RootClip(0, core::Vec3{}),
                   RootClip(1, core::Vec3{0.0F, 0.0F, 3.0F})};
    model.materials = {assets::ModelMaterial{.texture = "skin.jpg", .tags = 0},
                       assets::ModelMaterial{.texture = "hidden", .tags = mu::assets::kMaterialHiddenMesh},
                       assets::ModelMaterial{.texture = "missing.jpg", .tags = 0}};
    assets::ModelMesh square;
    square.material = 0;
    square.vertices = {Corner(-1.0F, 0.0F, 0.0F), Corner(1.0F, 0.0F, 0.0F), Corner(1.0F, 0.0F, 2.0F),
                       Corner(-1.0F, 0.0F, 2.0F)};
    square.indices = {0, 1, 2, 0, 2, 3};
    assets::ModelMesh hidden;
    hidden.material = 1;
    hidden.vertices = {Corner(0.0F, 0.0F, 0.0F), Corner(0.5F, 0.0F, 0.0F), Corner(0.0F, 0.0F, 0.5F)};
    hidden.indices = {0, 1, 2};
    assets::ModelMesh missing;
    missing.material = 2;
    missing.vertices = {Corner(-1.0F, -0.01F, 0.0F), Corner(-0.5F, -0.01F, 0.0F),
                        Corner(-1.0F, -0.01F, 0.5F)};
    missing.indices = {0, 1, 2};
    assets::ModelMesh empty;
    empty.material = 0;
    model.meshes = {square, hidden, missing, empty};
    return model;
}

[[nodiscard]] Bytes BytesOf(const assets::Model& model) {
    auto bytes = assets::WriteModel(model);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

[[nodiscard]] Bytes SkinBytes() {
    const assets::Texture texture{.image = core::Image(4, 4, kSkinColor),
                                  .original = assets::TextureSize{.width = 4, .height = 4},
                                  .logical = assets::TextureSize{.width = 4, .height = 4},
                                  .hasAlpha = false,
                                  .hasHoles = false,
                                  .conversionVersion = 1,
                                  .source =
                                      core::Sha256Of(std::as_bytes(std::span(std::string_view("skin"))))};
    auto bytes = assets::WriteTexture(texture);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return std::move(*bytes);
}

// Each texture is looked for in the folder of the model, with the ending of the cache.
[[nodiscard]] std::vector<std::string> NamesOf(std::string_view texture) {
    return {"textures/test/" + std::string(texture) + ".ktx2"};
}

// Everything a viewer needs, destroyed in the right order: the viewer, the loader, the workers, the VFS that
// they read, the stores and the device.
struct Setup {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    platform::VideoSystem video;
    render::GpuDevice device;
    render::MeshStore meshes;
    render::TextureStore textures;
    assets::Vfs vfs;
    std::unique_ptr<nexum::jobs::JobSystem> workers;
    std::unique_ptr<assets::ModelLoader> loader;
    std::unique_ptr<ModelViewer> viewer;

    Setup(platform::VideoSystem startedVideo, render::GpuDevice createdDevice, render::MeshStore meshStore,
          render::TextureStore textureStore)
        : video(std::move(startedVideo)), device(std::move(createdDevice)), meshes(std::move(meshStore)),
          textures(std::move(textureStore)) {}
};

[[nodiscard]] std::unique_ptr<Setup>
MakeSetup(Bytes model, std::chrono::milliseconds delay = std::chrono::milliseconds{0}) {
    auto video = platform::VideoSystem::Start();
    REQUIRE_MESSAGE(video.has_value(), (video ? "" : video.error().message));
    auto device = render::GpuDevice::Create(*video, render::GpuDeviceOptions{});
    REQUIRE_MESSAGE(device.has_value(), (device ? "" : device.error().message));
    auto meshes = render::MeshStore::Create(*device, 8);
    REQUIRE(meshes.has_value());
    auto textures = render::TextureStore::Create(*device, 8);
    REQUIRE(textures.has_value());
    auto setup = std::make_unique<Setup>(std::move(*video), std::move(*device), std::move(*meshes),
                                         std::move(*textures));
    std::vector<MemorySource::File> files{{.name = std::string(kModelPath), .bytes = std::move(model)},
                                          {.name = std::string(kSkinPath), .bytes = SkinBytes()}};
    const auto mounted = setup->vfs.Mount(std::make_unique<MemorySource>(std::move(files), delay), 0);
    REQUIRE_MESSAGE(mounted.has_value(), (mounted ? "" : mounted.error().message));
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));
    setup->workers = std::move(*workers);
    setup->loader =
        std::make_unique<assets::ModelLoader>(*setup->workers, setup->vfs, setup->meshes, setup->textures);
    auto viewer =
        ModelViewer::Start(*setup->workers, *setup->loader,
                           assets::ModelRequest{.model = std::string(kModelPath), .textureNames = NamesOf},
                           "test/model", setup->log, Seconds{0.0});
    REQUIRE_MESSAGE(viewer.has_value(), (viewer ? "" : viewer.error().message));
    setup->viewer = std::move(*viewer);
    return setup;
}

void RunFrame(Setup& setup, Seconds frameTime) {
    const auto framed = setup.viewer->Frame(Seconds{0.0}, frameTime, kTarget);
    REQUIRE_MESSAGE(framed.has_value(), (framed ? "" : framed.error().message));
}

// Frames without ticks until the model is shown.
void WaitForTheModel(Setup& setup) {
    const nexum::time::MonotonicClock clock;
    while (setup.viewer->Loading() && clock.Elapsed() < kPatience) {
        RunFrame(setup, kNoTime);
        if (setup.viewer->Loading()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    REQUIRE_FALSE(setup.viewer->Loading());
}

[[nodiscard]] platform::Event KeyEvent(platform::Key key, bool repeated = false) {
    platform::Event event;
    event.kind = platform::EventKind::KeyPressed;
    event.key = key;
    event.repeated = repeated;
    return event;
}

[[nodiscard]] platform::Event MouseEvent(platform::EventKind kind) {
    platform::Event event;
    event.kind = kind;
    event.button = platform::MouseButton::Left;
    return event;
}

[[nodiscard]] platform::Event MoveEvent(core::Vec2 motion) {
    platform::Event event;
    event.kind = platform::EventKind::PointerMoved;
    event.motion = motion;
    return event;
}

[[nodiscard]] platform::Event WheelEvent(float steps) {
    platform::Event event;
    event.kind = platform::EventKind::WheelTurned;
    event.wheel = core::Vec2{0.0F, steps};
    return event;
}

void Press(Setup& setup, platform::Key key, bool repeated = false) {
    CHECK(setup.viewer->OnEvent(KeyEvent(key, repeated)) == ViewerAnswer::Continue);
}

[[nodiscard]] bool HasLine(const Setup& setup, nexum::debug::LogLevel level, std::string_view text) {
    for (const auto& entry : setup.sink.Entries()) {
        if (entry.level == level && entry.message == text) {
            return true;
        }
    }
    return false;
}

[[nodiscard]] bool Mentions(const Setup& setup, std::string_view text) {
    for (const auto& entry : setup.sink.Entries()) {
        if (entry.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// The pixel in the middle of the scene of the viewer, drawn without a window.
[[nodiscard]] core::Rgba8 MiddlePixel(Setup& setup) {
    auto target = render::OffscreenTarget::Create(setup.device, kTarget);
    REQUIRE_MESSAGE(target.has_value(), (target ? "" : target.error().message));
    const auto drawn = target->DrawScene(setup.viewer->Scene(), setup.meshes, setup.textures);
    REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    const auto image = target->ReadImage();
    REQUIRE_MESSAGE(image.has_value(), (image ? "" : image.error().message));
    return image->At(kTarget.width / 2, kTarget.height / 2);
}

} // namespace

TEST_CASE("[0004-CA-15] the viewer shows only its background while the model loads, then draws it playing") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300});
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->Title() == "MuClient - test/model - loading");
    CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
    CHECK(setup->viewer->Scene().Draws().empty());

    WaitForTheModel(*setup);
    CHECK(setup->viewer->Title() == "MuClient - test/model - clip 1 of 3 (4 keys) - key 0.00 - 0.25 keys per "
                                    "tick (not the game's) - Repeat");
    // The square with its texture, and the triangle with the checkerboard; the hid mesh and the empty one
    // stay out.
    const auto draws = setup->viewer->Scene().Draws();
    REQUIRE(draws.size() == 2);
    REQUIRE(setup->loader->MissingTexture().has_value());
    CHECK(draws[0].texture != *setup->loader->MissingTexture());
    CHECK(draws[1].texture == *setup->loader->MissingTexture());
    // Opaque, lit by the light of the body of the viewer with the factor of the direction.
    CHECK(draws[0].material == render::MeshMaterial{});
    CHECK(draws[0].light.usesDirection);
    CHECK(draws[0].light.color.x == doctest::Approx(mu::assets::kViewerBodyLight));
    CHECK(setup->viewer->Scene().Light() == mu::assets::kModelLight);
    CHECK(setup->viewer->Scene().Bones().size() == 1);

    // The log says what was loaded, and which texture is missing, but nothing of the hid mesh.
    CHECK(Mentions(*setup, "loaded the model test/model in "));
    CHECK(
        HasLine(*setup, nexum::debug::LogLevel::Warning,
                "the texture missing.jpg of the model test/model is not in the cache, so its meshes show the "
                "checkerboard: looked for textures/test/missing.jpg.ktx2"));
    CHECK_FALSE(Mentions(*setup, "hidden"));

    // One tick per frame, at 0.25 key per tick.
    for (int tick = 1; tick <= 6; ++tick) {
        RunFrame(*setup, kOneTick);
        CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.25 * tick));
    }
    CHECK(setup->viewer->Title() == "MuClient - test/model - clip 1 of 3 (4 keys) - key 1.50 - 0.25 keys per "
                                    "tick (not the game's) - Repeat");
}

TEST_CASE(
    "[0004-CA-15] the viewer frames the model from its front, and L turns the factor of the light off") {
    auto setup = MakeSetup(BytesOf(TestModel()));
    WaitForTheModel(*setup);
    // The middle of the image is the square: the texture times 0.7 times the factor 0.4 of a normal across
    // the light, max(0.8 × 0 + 0.4, 0.2).
    const core::Rgba8 lit = MiddlePixel(*setup);
    CHECK(static_cast<int>(lit.r) == doctest::Approx(250 * 0.7 * 0.4).epsilon(0.03));
    CHECK(lit.g == 0);
    CHECK(lit.b == 0);

    Press(*setup, platform::Key::L);
    RunFrame(*setup, kNoTime);
    CHECK_FALSE(setup->viewer->LightOn());
    CHECK_FALSE(setup->viewer->Scene().Draws()[0].light.usesDirection);
    CHECK(setup->viewer->Title().ends_with(" - Repeat - light off"));
    // Without the factor, the color is flat: the texture times 0.7.
    const core::Rgba8 flat = MiddlePixel(*setup);
    CHECK(static_cast<int>(flat.r) == doctest::Approx(250 * 0.7).epsilon(0.02));

    Press(*setup, platform::Key::L);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->LightOn());
}

TEST_CASE("[0004-CA-15] the arrows change the clip, and a clip of 0 keys shows the reference pose") {
    auto setup = MakeSetup(BytesOf(TestModel()));
    WaitForTheModel(*setup);
    // Key 0 of clip 1 is the reference pose: the root at X 0.25, never at the identity.
    const std::vector<render::PaletteBone> reference(setup->viewer->Scene().Bones().begin(),
                                                     setup->viewer->Scene().Bones().end());
    REQUIRE(reference.size() == 1);
    CHECK(reference[0].rows[3] == doctest::Approx(0.25F));
    // Before the first tick, the clip shows key 0, and not the jump of a tick at the speed 0 to key N − 1.
    CHECK(reference[0].rows[11] == 0.0F);

    RunFrame(*setup, kOneTick);
    RunFrame(*setup, kOneTick);
    Press(*setup, platform::Key::Right);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Clip() == 1);
    CHECK(setup->viewer->Title() ==
          "MuClient - test/model - clip 2 of 3 (0 keys: the original would close when "
          "drawing it) - 0.25 keys per tick (not the game's) - Repeat");
    CHECK(setup->viewer->Scene().Bones()[0] == reference[0]);
    CHECK(setup->viewer->Scene().Draws().size() == 2);

    // A clip of 1 key shows its key 0, and does not move.
    Press(*setup, platform::Key::Right);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Clip() == 2);
    CHECK(setup->viewer->Cursor().frame == 0.0F);
    CHECK(setup->viewer->Scene().Bones()[0].rows[11] == doctest::Approx(3.0F));

    // Past the last clip comes the first, which starts again at key 0, and before the first comes the last.
    Press(*setup, platform::Key::Right);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Clip() == 0);
    CHECK(setup->viewer->Cursor() == nexum::animation::ClipCursor{});
    Press(*setup, platform::Key::Left);
    CHECK(setup->viewer->Clip() == 2);
    // A held arrow goes on changing the clip.
    Press(*setup, platform::Key::Left, true);
    CHECK(setup->viewer->Clip() == 1);
}

TEST_CASE(
    "[0004-CA-15] Space pauses, the point moves one tick, + and - change the speed, E changes the end") {
    auto setup = MakeSetup(BytesOf(TestModel()));
    WaitForTheModel(*setup);

    Press(*setup, platform::Key::Space);
    CHECK(setup->viewer->Paused());
    RunFrame(*setup, kOneTick);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == 0.0F);
    // The paused clip stays at key 0, where the root is at Z 0.
    CHECK(setup->viewer->Scene().Bones()[0].rows[11] == 0.0F);
    CHECK(setup->viewer->Title().ends_with(" - Repeat - paused"));
    // While paused, the point moves the clip one tick, and only one.
    Press(*setup, platform::Key::Period);
    RunFrame(*setup, kOneTick);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.25F));
    // A held Space does not switch the pause again.
    Press(*setup, platform::Key::Space, true);
    CHECK(setup->viewer->Paused());
    Press(*setup, platform::Key::Space);
    CHECK_FALSE(setup->viewer->Paused());
    // Without the pause, the point does nothing.
    Press(*setup, platform::Key::Period);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.5F));

    // Steps of 0.05, with the + of the keypad and the = key, where the + of the keyboard is; from 0 to 5.
    Press(*setup, platform::Key::Equals);
    CHECK(setup->viewer->Speed() == doctest::Approx(0.30F));
    Press(*setup, platform::Key::Minus);
    Press(*setup, platform::Key::KeypadMinus);
    CHECK(setup->viewer->Speed() == doctest::Approx(0.20F));
    for (int press = 0; press < 200; ++press) {
        Press(*setup, platform::Key::KeypadPlus, press > 0);
    }
    CHECK(setup->viewer->Speed() == doctest::Approx(5.0F));
    for (int press = 0; press < 200; ++press) {
        Press(*setup, platform::Key::Minus, press > 0);
    }
    CHECK(setup->viewer->Speed() == 0.0F);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.5F));
    CHECK(setup->viewer->Title() == "MuClient - test/model - clip 1 of 3 (4 keys) - key 0.50 - 0.00 keys per "
                                    "tick (not the game's) - Repeat");

    // The end of the clip: Stop at the end holds the clip just before its last key ends.
    Press(*setup, platform::Key::E);
    CHECK(setup->viewer->End() == ClipEnd::StopAtEnd);
    for (int press = 0; press < 20; ++press) {
        Press(*setup, platform::Key::Equals, true);
    }
    for (int tick = 0; tick < 5; ++tick) {
        RunFrame(*setup, kOneTick);
    }
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(3.99F));
    CHECK(setup->viewer->Title().ends_with(" - Stop at the end"));
    Press(*setup, platform::Key::E, true);
    CHECK(setup->viewer->End() == ClipEnd::StopAtEnd);
    Press(*setup, platform::Key::E);
    CHECK(setup->viewer->End() == ClipEnd::Repeat);
}

TEST_CASE("[0004-CA-15] dragging and the wheel move the camera, Home brings it back, and Esc closes") {
    auto setup = MakeSetup(BytesOf(TestModel()));
    WaitForTheModel(*setup);
    const core::Mat4 start = setup->viewer->Scene().ViewProjection();

    // The pointer turns the camera only while the left button is held.
    CHECK(setup->viewer->OnEvent(MoveEvent(core::Vec2{30.0F, 0.0F})) == ViewerAnswer::Continue);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() == start);
    CHECK(setup->viewer->OnEvent(MouseEvent(platform::EventKind::MouseButtonPressed)) ==
          ViewerAnswer::Continue);
    CHECK(setup->viewer->OnEvent(MoveEvent(core::Vec2{30.0F, 0.0F})) == ViewerAnswer::Continue);
    CHECK(setup->viewer->OnEvent(MouseEvent(platform::EventKind::MouseButtonReleased)) ==
          ViewerAnswer::Continue);
    RunFrame(*setup, kNoTime);
    const core::Mat4 turned = setup->viewer->Scene().ViewProjection();
    CHECK(turned != start);
    CHECK(setup->viewer->OnEvent(MoveEvent(core::Vec2{30.0F, 0.0F})) == ViewerAnswer::Continue);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() == turned);

    REQUIRE(setup->viewer->Camera() != nullptr);
    const float distance = setup->viewer->Camera()->Distance();
    CHECK(setup->viewer->OnEvent(WheelEvent(1.0F)) == ViewerAnswer::Continue);
    CHECK(setup->viewer->Camera()->Distance() == doctest::Approx(distance * 0.9F));

    Press(*setup, platform::Key::Home);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() == start);

    CHECK(setup->viewer->OnEvent(KeyEvent(platform::Key::Escape)) == ViewerAnswer::Close);
}

TEST_CASE("[0004-CA-15] a model whose clips have no keys is not drawn, and the title and the log say so") {
    assets::Model model = TestModel();
    model.clips = {RootClip(0, core::Vec3{})};
    auto setup = MakeSetup(BytesOf(model));
    WaitForTheModel(*setup);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Scene().Draws().empty());
    CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
    CHECK(setup->viewer->Title() == "MuClient - test/model - no clip has keys: the model is not drawn");
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning,
                  "no clip of the model test/model has keys, so it is not drawn"));
}

TEST_CASE("[0004-CA-15] a model that is not valid ends the viewer with its name and the reason") {
    Bytes cut = BytesOf(TestModel());
    cut.resize(cut.size() / 2);
    const auto reason = assets::ParseModel(cut);
    REQUIRE_FALSE(reason.has_value());
    auto setup = MakeSetup(cut);

    const nexum::time::MonotonicClock clock;
    core::Result<void> framed;
    while (framed && clock.Elapsed() < kPatience) {
        framed = setup->viewer->Frame(Seconds{0.0}, kNoTime, kTarget);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE_FALSE(framed.has_value());
    CHECK(framed.error().message ==
          "the model models/test/model.nxmodel is not valid: " + reason.error().message);
}
