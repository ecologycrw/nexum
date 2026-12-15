// The screen of the model viewer (CA-15 of slice 4): the background alone while a worker reads the model,
// then the model drawn with its textures and playing its first clip; the keys and the mouse of the plan; the
// clips of 0 or 1 key; and a model without keys. The keys were also tried by hand in the real window (the
// report of slice 4). Since slice 5, the keys call the commands of the viewer, which the panels call too
// (CA-12), and the title is fixed (CA-13): what it showed is checked through the getters of the viewer and
// its log. The viewer also starts without a model, and opens one in place of another, giving the meshes and
// the textures of the one before back to the loader (CA-13); a model that cannot be opened leaves it without
// a model, with the name and the reason (CA-11, the decision of the owner in T19). The model of the test and
// the setup are in ViewerSetup.hpp, which the test of the frames of the viewer shares.
#include <doctest/doctest.h>

#include <array>
#include <chrono>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using mu::viewer::ViewerAnswer;
using nexum::animation::ClipEnd;
using nexum::time::Seconds;
using viewer_setup::Bytes;
using viewer_setup::BytesOf;
using viewer_setup::Corner;
using viewer_setup::KeyEvent;
using viewer_setup::kNoTime;
using viewer_setup::kTarget;
using viewer_setup::MouseEvent;
using viewer_setup::MoveEvent;
using viewer_setup::RootClip;
using viewer_setup::RunFrame;
using viewer_setup::TestModel;
using viewer_setup::WaitForTheModel;
using viewer_setup::WheelEvent;

constexpr Seconds kOneTick{0.04};

// The setup of these tests keeps the lines of the log, to check them.
using Setup = viewer_setup::Setup<nexum::test_support::MemoryLogSink>;

[[nodiscard]] std::unique_ptr<Setup> MakeSetup(Bytes model,
                                               std::chrono::milliseconds delay = std::chrono::milliseconds{0},
                                               std::vector<viewer_setup::MemorySource::File> more = {}) {
    return viewer_setup::MakeSetup<nexum::test_support::MemoryLogSink>(std::move(model), delay,
                                                                       std::move(more));
}

// A second model of the cache, in a folder of its own: one bone, a clip of 2 keys and one triangle, whose
// texture, skin.jpg, the cache has in the folder of test/model, but not in the folder of this one.
constexpr std::string_view kOtherName = "other/stand";

[[nodiscard]] assets::Model OtherModel() {
    assets::Model model = TestModel();
    model.clips = {RootClip(2, core::Vec3{})};
    model.materials = {assets::ModelMaterial{.texture = "skin.jpg", .tags = 0}};
    assets::ModelMesh triangle;
    triangle.material = 0;
    triangle.vertices = {Corner(-1.0F, 0.0F, 0.0F), Corner(1.0F, 0.0F, 0.0F), Corner(0.0F, 0.0F, 2.0F)};
    triangle.indices = {0, 1, 2};
    model.meshes = {triangle};
    return model;
}

[[nodiscard]] std::vector<viewer_setup::MemorySource::File> OtherFiles() {
    std::vector<viewer_setup::MemorySource::File> files;
    files.push_back({.name = "models/other/stand.nxmodel", .bytes = BytesOf(OtherModel())});
    return files;
}

// The first half of the bytes of the model of the test: a model that is not valid.
[[nodiscard]] Bytes CutModel() {
    Bytes cut = BytesOf(TestModel());
    cut.resize(cut.size() / 2);
    REQUIRE_FALSE(assets::ParseModel(cut).has_value());
    return cut;
}

[[nodiscard]] std::string ErrorOf(const core::Result<void>& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

void Open(Setup& setup, std::string_view name) {
    const auto opened = setup.viewer->Open(name);
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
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
    CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
    CHECK(setup->viewer->Scene().Draws().empty());

    WaitForTheModel(*setup);
    // The first clip, at key 0, 0.25 key per tick, Repeat, without the pause and with the light.
    CHECK(setup->viewer->Clip() == 0);
    CHECK(setup->viewer->Cursor() == nexum::animation::ClipCursor{});
    CHECK(setup->viewer->Speed() == doctest::Approx(0.25F));
    CHECK(setup->viewer->End() == ClipEnd::Repeat);
    CHECK_FALSE(setup->viewer->Paused());
    CHECK(setup->viewer->LightOn());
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

    // The log says what was loaded, which texture is missing and which clip has no keys, but nothing of the
    // hid mesh.
    CHECK(Mentions(*setup, "loaded the model test/model in "));
    CHECK(
        HasLine(*setup, nexum::debug::LogLevel::Warning,
                "the texture missing.jpg of the model test/model is not in the cache, so its meshes show the "
                "checkerboard: looked for textures/test/missing.jpg.ktx2"));
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning,
                  "of the 3 clips of the model test/model, the clip 2 has no keys: the original would close "
                  "when drawing it, so the viewer shows the reference pose"));
    CHECK_FALSE(Mentions(*setup, "hidden"));

    // One tick per frame, at 0.25 key per tick.
    for (int tick = 1; tick <= 6; ++tick) {
        RunFrame(*setup, kOneTick);
        CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.25 * tick));
    }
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
    // The clip of 0 keys, which the log names when the model loads (the first test of this file).
    CHECK(setup->viewer->Clip() == 1);
    CHECK(setup->viewer->Cursor() == nexum::animation::ClipCursor{});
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
    CHECK(setup->viewer->End() == ClipEnd::Repeat);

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

TEST_CASE("[0004-CA-15] a model whose clips have no keys is not drawn, and the log says so") {
    assets::Model model = TestModel();
    model.clips = {RootClip(0, core::Vec3{})};
    auto setup = MakeSetup(BytesOf(model));
    WaitForTheModel(*setup);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Scene().Draws().empty());
    CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning,
                  "no clip of the model test/model has keys, so it is not drawn"));
    // The warning of the model is enough: the log does not name each clip again.
    CHECK_FALSE(Mentions(*setup, "the original would close"));
}

TEST_CASE("[0005-CA-12] the commands of the viewer do what its keys do, and wait for the model") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300});
    // Before the model is shown, a command for the clip or the camera changes nothing.
    setup->viewer->ChooseClip(2);
    setup->viewer->ResetCamera();
    CHECK(setup->viewer->Loading());
    WaitForTheModel(*setup);
    CHECK(setup->viewer->Clip() == 0);

    // A clip by its number starts at key 0, as with the arrows; a clip the model does not have changes
    // nothing.
    RunFrame(*setup, kOneTick);
    RunFrame(*setup, kOneTick);
    setup->viewer->ChooseClip(2);
    CHECK(setup->viewer->Clip() == 2);
    CHECK(setup->viewer->Cursor() == nexum::animation::ClipCursor{});
    setup->viewer->ChooseClip(3);
    CHECK(setup->viewer->Clip() == 2);
    setup->viewer->ChooseClip(0);
    CHECK(setup->viewer->Clip() == 0);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.25F));

    // While paused, one tick moves the clip once; the pause given again forgets a tick asked before.
    setup->viewer->SetPaused(true);
    CHECK(setup->viewer->Paused());
    setup->viewer->StepOneTick();
    RunFrame(*setup, kOneTick);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.5F));
    setup->viewer->StepOneTick();
    setup->viewer->SetPaused(true);
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Cursor().frame == doctest::Approx(0.5F));
    setup->viewer->SetPaused(false);
    CHECK_FALSE(setup->viewer->Paused());

    // The speed in steps of 0.05, never above 5.
    setup->viewer->SetSpeedSteps(7);
    CHECK(setup->viewer->SpeedSteps() == 7);
    CHECK(setup->viewer->Speed() == doctest::Approx(0.35F));
    setup->viewer->SetSpeedSteps(1000);
    CHECK(setup->viewer->SpeedSteps() == mu::viewer::kMostSpeedSteps);
    CHECK(setup->viewer->Speed() == doctest::Approx(5.0F));

    // The end of the clip, the light and the camera.
    setup->viewer->SetEnd(ClipEnd::StopAtEnd);
    CHECK(setup->viewer->End() == ClipEnd::StopAtEnd);
    setup->viewer->SetEnd(ClipEnd::Repeat);
    CHECK(setup->viewer->End() == ClipEnd::Repeat);
    setup->viewer->SetLightOn(false);
    RunFrame(*setup, kNoTime);
    CHECK_FALSE(setup->viewer->LightOn());
    CHECK_FALSE(setup->viewer->Scene().Draws()[0].light.usesDirection);
    const core::Mat4 start = setup->viewer->Scene().ViewProjection();
    CHECK(setup->viewer->OnEvent(MouseEvent(platform::EventKind::MouseButtonPressed)) ==
          ViewerAnswer::Continue);
    CHECK(setup->viewer->OnEvent(MoveEvent(core::Vec2{30.0F, 0.0F})) == ViewerAnswer::Continue);
    CHECK(setup->viewer->OnEvent(MouseEvent(platform::EventKind::MouseButtonReleased)) ==
          ViewerAnswer::Continue);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() != start);
    setup->viewer->ResetCamera();
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() == start);
}

TEST_CASE("[0005-CA-13] the title of the viewer stays the same for 100 ticks of a clip that plays") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300});
    const std::string title(setup->viewer->Title());
    CHECK(title == "Nexum: model viewer");
    WaitForTheModel(*setup);
    CHECK(setup->viewer->Title() == title);

    // Each tick moves the key of the clip, and the title stays.
    int moved = 0;
    int same = 0;
    for (int tick = 0; tick < 100; ++tick) {
        const nexum::animation::ClipCursor before = setup->viewer->Cursor();
        RunFrame(*setup, kOneTick);
        moved += setup->viewer->Cursor() == before ? 0 : 1;
        same += setup->viewer->Title() == title ? 1 : 0;
    }
    CHECK(setup->viewer->Ticks().ElapsedTicks() == 100);
    CHECK(moved == 100);
    CHECK(same == 100);

    // Nor do the keys change it.
    for (const platform::Key key : {platform::Key::Right, platform::Key::Space, platform::Key::Equals,
                                    platform::Key::E, platform::Key::L}) {
        Press(*setup, key);
        RunFrame(*setup, kOneTick);
        CHECK(setup->viewer->Title() == title);
    }
}

TEST_CASE("[0005-CA-13] without a model, the viewer shows only its background until it opens one") {
    auto setup = viewer_setup::MakeEmptySetup<nexum::test_support::MemoryLogSink>(BytesOf(TestModel()));
    CHECK_FALSE(setup->viewer->Loading());
    CHECK_FALSE(setup->viewer->ModelShown());
    CHECK(setup->viewer->ModelName().empty());
    CHECK(setup->viewer->Title() == "Nexum: model viewer");

    // The frames run their ticks and draw only the background; a command for the clip or the camera changes
    // nothing, and nothing goes to the GPU.
    setup->viewer->ChooseClip(2);
    setup->viewer->ResetCamera();
    for (int frame = 0; frame < 5; ++frame) {
        RunFrame(*setup, kOneTick);
        CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
        CHECK(setup->viewer->Scene().Draws().empty());
    }
    CHECK(setup->viewer->Ticks().ElapsedTicks() == 5);
    CHECK(setup->viewer->Clip() == 0);
    CHECK(setup->viewer->Camera() == nullptr);
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);
    CHECK_FALSE(Mentions(*setup, "loading the model"));

    // A name that does not make a path of the cache is refused, with the reason, and changes nothing.
    CHECK(ErrorOf(setup->viewer->Open("")) ==
          "the viewer needs the name of a model, such as monster/monster01, not ''");
    CHECK(ErrorOf(setup->viewer->Open("test/")) ==
          "the viewer needs the name of a model, such as monster/monster01, not 'test/'");
    CHECK(ErrorOf(setup->viewer->Open("../model")) == "the viewer needs the name of a model in the cache: "
                                                      "the model models/../model.nxmodel has the part .. "
                                                      "at its byte 7");
    CHECK_FALSE(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName().empty());

    // The model opened loads on a worker, as at the start of the viewer of slice 4.
    Open(*setup, "test/model");
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == "test/model");
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "loading the model test/model, with its textures looked for in textures/test"));
    WaitForTheModel(*setup);
    CHECK(setup->viewer->Scene().Draws().size() == 2);
    CHECK(setup->viewer->Camera() != nullptr);
    CHECK(setup->viewer->Title() == "Nexum: model viewer");
}

TEST_CASE("[0005-CA-13] opening another model gives the meshes and the textures of the one shown back") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300}, OtherFiles());
    WaitForTheModel(*setup);
    // The square, the triangle of the prefix hid and the one with the checkerboard; the skin, and the
    // checkerboard, which belongs to the loader.
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->textures.Count() == 2);
    setup->viewer->ChooseClip(2);
    setup->viewer->SetPaused(true);
    setup->viewer->SetSpeedSteps(7);
    setup->viewer->SetEnd(ClipEnd::StopAtEnd);
    setup->viewer->SetLightOn(false);
    RunFrame(*setup, kOneTick);
    REQUIRE(setup->viewer->Scene().Draws().size() == 2);

    // The meshes and the skin go back at once, and the scene no longer names them; the checkerboard stays.
    Open(*setup, kOtherName);
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    CHECK_FALSE(setup->viewer->ModelShown());
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->Scene().Draws().empty());
    CHECK(setup->viewer->Camera() == nullptr);
    // While the worker reads the new model, the frames draw only the background.
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->Scene().Draws().empty());
    CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);

    WaitForTheModel(*setup);
    CHECK(setup->viewer->ModelName() == kOtherName);
    CHECK(setup->meshes.Count() == 1);
    CHECK(setup->textures.Count() == 1);
    const auto draws = setup->viewer->Scene().Draws();
    REQUIRE(draws.size() == 1);
    REQUIRE(setup->loader->MissingTexture().has_value());
    CHECK(draws[0].texture == *setup->loader->MissingTexture());
    // Each model looks for its textures in its own folder.
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "loading the model other/stand, with its textures looked for in textures/other"));
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning,
                  "the texture skin.jpg of the model other/stand is not in the cache, so its meshes show the "
                  "checkerboard: looked for textures/other/skin.jpg.ktx2"));
    CHECK(Mentions(*setup, "loaded the model other/stand in "));
    // The clip starts again from the first one; the pause, the speed, the end and the light stay.
    CHECK(setup->viewer->Clip() == 0);
    CHECK(setup->viewer->Cursor() == nexum::animation::ClipCursor{});
    CHECK(setup->viewer->Paused());
    CHECK(setup->viewer->SpeedSteps() == 7);
    CHECK(setup->viewer->End() == ClipEnd::StopAtEnd);
    CHECK_FALSE(setup->viewer->LightOn());
    CHECK_FALSE(draws[0].light.usesDirection);
    CHECK(setup->viewer->Camera() != nullptr);

    // And back to the first model, with nothing of the second left in the stores.
    Open(*setup, "test/model");
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    WaitForTheModel(*setup);
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->textures.Count() == 2);
    CHECK(setup->viewer->Scene().Draws().size() == 2);
}

TEST_CASE("[0005-CA-13] the folders of textures of the viewer serve every model it opens") {
    auto setup = viewer_setup::MakeEmptySetup<nexum::test_support::MemoryLogSink>(
        BytesOf(TestModel()), std::chrono::milliseconds{0}, OtherFiles(), {"textures/test"});
    Open(*setup, kOtherName);
    WaitForTheModel(*setup);
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "loading the model other/stand, with its textures looked for in textures/test"));
    // The skin, found in the folder given; no checkerboard.
    CHECK(setup->textures.Count() == 1);
    CHECK_FALSE(setup->loader->MissingTexture().has_value());
    REQUIRE(setup->viewer->Scene().Draws().size() == 1);
}

TEST_CASE("[0005-CA-13] a model asked while another loads waits for that load to end") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300}, OtherFiles());
    // test/model is still on the worker, so other/stand waits for its turn.
    Open(*setup, kOtherName);
    CHECK(setup->viewer->Loading());
    CHECK(setup->viewer->ModelName() == kOtherName);
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "the model other/stand waits for the loading of the model test/model to end"));
    CHECK_FALSE(Mentions(*setup, "loading the model other/stand"));

    // test/model loads, and goes back to the loader without being shown; other/stand loads after it.
    WaitForTheModel(*setup);
    CHECK(
        HasLine(*setup, nexum::debug::LogLevel::Info,
                "gave the model test/model back without showing it, for the model other/stand asked while it "
                "loaded"));
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "loading the model other/stand, with its textures looked for in textures/other"));
    CHECK_FALSE(Mentions(*setup, "loaded the model test/model"));
    CHECK(Mentions(*setup, "loaded the model other/stand in "));
    CHECK(setup->viewer->ModelName() == kOtherName);
    // Only other/stand is in the stores, with the checkerboard of the loader.
    CHECK(setup->meshes.Count() == 1);
    CHECK(setup->textures.Count() == 1);
    CHECK(setup->viewer->Scene().Draws().size() == 1);
}

TEST_CASE("[0005-CA-13] a model asked while another waits takes its place") {
    auto setup = MakeSetup(BytesOf(TestModel()), std::chrono::milliseconds{300}, OtherFiles());
    Open(*setup, kOtherName);
    Open(*setup, "test/model");
    CHECK(setup->viewer->ModelName() == "test/model");
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "the model test/model waits for the loading of the model test/model to end"));

    WaitForTheModel(*setup);
    // other/stand never loads.
    CHECK_FALSE(Mentions(*setup, "loading the model other/stand"));
    CHECK_FALSE(Mentions(*setup, "loaded the model other/stand"));
    CHECK(
        HasLine(*setup, nexum::debug::LogLevel::Info,
                "gave the model test/model back without showing it, for the model test/model asked while it "
                "loaded"));
    CHECK(setup->viewer->ModelName() == "test/model");
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->textures.Count() == 2);
    CHECK(setup->viewer->Scene().Draws().size() == 2);
}

TEST_CASE("[0005-CA-11] a model that is not valid leaves the viewer open without a model, with its name and "
          "the reason") {
    const Bytes cut = CutModel();
    const std::string reason =
        "the model models/test/model.nxmodel is not valid: " + assets::ParseModel(cut).error().message;
    auto setup = MakeSetup(cut, std::chrono::milliseconds{0}, OtherFiles());
    viewer_setup::WaitForTheLoading(*setup);

    // Since the decision of the owner in slice 5 (T19), the frames go on, with only the background.
    CHECK_FALSE(setup->viewer->ModelShown());
    CHECK(setup->viewer->ModelName() == "test/model");
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "test/model");
    CHECK(setup->viewer->Failure()->reason == reason);
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning, "could not open the model test/model: " + reason));
    for (int frame = 0; frame < 5; ++frame) {
        RunFrame(*setup, kOneTick);
        CHECK(setup->viewer->Scene().Draws().empty());
        CHECK(setup->viewer->Scene().ClearColor() == mu::viewer::kBackground);
    }
    CHECK(setup->viewer->Camera() == nullptr);
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 0);

    // Another model opens, and the failure goes.
    Open(*setup, kOtherName);
    CHECK_FALSE(setup->viewer->Failure().has_value());
    WaitForTheModel(*setup);
    CHECK(setup->viewer->Scene().Draws().size() == 1);
    CHECK_FALSE(setup->viewer->Failure().has_value());
}

TEST_CASE("[0005-CA-11] a model that waited for one that is not valid loads after it") {
    auto setup = MakeSetup(CutModel(), std::chrono::milliseconds{300}, OtherFiles());
    // test/model is still on the worker, so other/stand waits for its turn.
    Open(*setup, kOtherName);
    WaitForTheModel(*setup);

    CHECK(setup->viewer->ModelName() == kOtherName);
    CHECK(setup->viewer->Scene().Draws().size() == 1);
    CHECK(Mentions(*setup, "could not open the model test/model: the model models/test/model.nxmodel is not "
                           "valid: "));
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Info,
                  "loading the model other/stand, with its textures looked for in textures/other"));
    // The failure of the model that went before stays, so the panel still says it.
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "test/model");
}

TEST_CASE("[0005-CA-11] a model whose loading the workers refuse leaves the viewer without a model") {
    auto setup = viewer_setup::MakeEmptySetup<nexum::test_support::MemoryLogSink>(BytesOf(TestModel()));
    setup->workers->RequestStop();

    // The name is taken, so Open does not refuse; the model fails at once.
    Open(*setup, "test/model");
    CHECK_FALSE(setup->viewer->Loading());
    CHECK_FALSE(setup->viewer->ModelShown());
    REQUIRE(setup->viewer->Failure().has_value());
    CHECK(setup->viewer->Failure()->name == "test/model");
    CHECK(setup->viewer->Failure()->reason ==
          "could not start loading the model models/test/model.nxmodel: the "
          "job system is stopping and starts no new job");
    CHECK(HasLine(*setup, nexum::debug::LogLevel::Warning,
                  "could not open the model test/model: could not start loading the model "
                  "models/test/model.nxmodel: the job system is stopping and starts no new job"));
    RunFrame(*setup, kOneTick);
    CHECK(setup->viewer->Scene().Draws().empty());
}

TEST_CASE(
    "[0005-CA-15] the viewer frames the model in its scene area, cut to the target, or in the whole target") {
    auto setup = MakeSetup(BytesOf(TestModel()));
    WaitForTheModel(*setup);
    REQUIRE(setup->viewer->Camera() != nullptr);
    const mu::viewer::ViewerCamera& camera = *setup->viewer->Camera();
    const core::Mat4 whole =
        camera.ViewProjection(static_cast<float>(kTarget.width) / static_cast<float>(kTarget.height));
    CHECK_FALSE(setup->viewer->SceneArea().has_value());
    CHECK(setup->viewer->Scene().ViewProjection() == whole);

    constexpr render::ClipRect kArea{.x = 10, .y = 4, .width = 30, .height = 20};
    setup->viewer->SetSceneArea(kArea);
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() == camera.ViewProjection(kTarget, kArea));

    // Only the part inside the target of the frame counts.
    setup->viewer->SetSceneArea(render::ClipRect{.x = 40, .y = -8, .width = 100, .height = 30});
    RunFrame(*setup, kNoTime);
    CHECK(setup->viewer->Scene().ViewProjection() ==
          camera.ViewProjection(kTarget, render::ClipRect{.x = 40, .y = 0, .width = 24, .height = 22}));

    // An area with nothing inside the target, an empty one, and none at all are the whole target.
    const std::array<std::optional<render::ClipRect>, 3> wholeTarget{
        render::ClipRect{.x = 64, .y = 0, .width = 10, .height = 10},
        render::ClipRect{.x = 5, .y = 5, .width = 0, .height = 10}, std::nullopt};
    for (const std::optional<render::ClipRect>& area : wholeTarget) {
        setup->viewer->SetSceneArea(area);
        RunFrame(*setup, kNoTime);
        CHECK(setup->viewer->Scene().ViewProjection() == whole);
    }
}
