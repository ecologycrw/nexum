// The screen of the model viewer (CA-15 of slice 4): the background alone while a worker reads the model,
// then the model drawn with its textures and playing its first clip; the keys and the mouse of the plan; the
// clips of 0 or 1 key; a model without keys; and a model that cannot be loaded. The keys were also tried by
// hand in the real window (the report of slice 4). Since slice 5, the keys call the commands of the viewer,
// which the panels call too (CA-12), and the title is fixed (CA-13): what it showed is checked through the
// getters of the viewer and its log. The model of the test and the setup are in ViewerSetup.hpp, which the
// test of the frames of the viewer shares.
#include <doctest/doctest.h>

#include <chrono>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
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
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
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
using viewer_setup::KeyEvent;
using viewer_setup::kNoTime;
using viewer_setup::kPatience;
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

[[nodiscard]] std::unique_ptr<Setup>
MakeSetup(Bytes model, std::chrono::milliseconds delay = std::chrono::milliseconds{0}) {
    return viewer_setup::MakeSetup<nexum::test_support::MemoryLogSink>(std::move(model), delay);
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
