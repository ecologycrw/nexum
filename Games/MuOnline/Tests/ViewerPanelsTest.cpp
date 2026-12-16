// The panels Animations and Controls of slice 5 (CA-12), in a shell with the kinds of a model and of a clip,
// beside the viewer of the tests with the model test/model (three clips: 4 keys, none and 1) and the model
// test/other (one clip of 2 keys): the clips of the model shown, listed; a clip chosen in the list, played as
// the arrows play it and chosen for the Inspector, and taken back when the model changes; and each control of
// the panel Controls, clicked where the panel drew it, calling the command of its key. The viewer, its list
// and the shell are those of ViewerShell.hpp, which reads what the panels show and gives the shell the
// clicks.
#include <doctest/doctest.h>

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/ControlsPanel.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
using mu::viewer::AnimationsPanel;
using mu::viewer::ControlsPanel;
using nexum::animation::ClipCursor;
using nexum::animation::ClipEnd;
using viewer_setup::RunFrame;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;
using Control = ControlsPanel::Control;

// The size of the scene of proof of the slice, where the controls fit under the scene.
constexpr nexum::platform::PixelSize kShellTarget{.width = 1024, .height = 768};
constexpr nexum::time::Seconds kOneTick{0.04};
constexpr std::string_view kOtherName = "test/other";

// The model of the tests with one clip of 2 keys, in the folder of test/model, where its texture is.
[[nodiscard]] CacheFile OtherModelFile() {
    nexum::assets::Model model = viewer_setup::TestModel();
    model.clips = {viewer_setup::RootClip(2, core::Vec3{})};
    return CacheFile{.name = "models/test/other.nxmodel", .bytes = viewer_setup::BytesOf(model)};
}

// The model of the tests of the screen of the viewer (ViewerSetup.hpp), with three clips, as test/model, its
// texture, and test/other. The cache has no index, so the list of models is refused, which the panels of
// these tests do not read.
[[nodiscard]] std::vector<CacheFile> PanelCacheFiles() {
    std::vector<CacheFile> files;
    files.push_back(CacheFile{.name = std::string(viewer_setup::kModelPath),
                              .bytes = viewer_setup::BytesOf(viewer_setup::TestModel())});
    files.push_back(
        CacheFile{.name = std::string(viewer_setup::kSkinPath), .bytes = viewer_setup::SkinBytes()});
    files.push_back(OtherModelFile());
    return files;
}

// A viewer of the tests, and a shell with the kinds of a model and of a clip, without the inspectors, which
// have their own tests (ViewerInspectorsTest.cpp), and the panels Animations and Controls.
struct PanelsFixture : viewer_shell::ViewerShell {
    std::optional<authoring::SelectionKind> modelKind;
    std::optional<authoring::SelectionKind> animationKind;
    AnimationsPanel* animations = nullptr;
    ControlsPanel* controls = nullptr;

    PanelsFixture() : ViewerShell(PanelCacheFiles(), kShellTarget) {
        modelKind = AddKind(mu::viewer::kModelKindTitle);
        animationKind = AddKind(mu::viewer::kAnimationKindTitle);
        auto madeAnimations =
            std::make_unique<AnimationsPanel>(*setup->viewer, shell.Choice(), *animationKind);
        animations = madeAnimations.get();
        AddPanel(AnimationsPanel::kEntry, std::move(madeAnimations));
        auto madeControls = std::make_unique<ControlsPanel>(*setup->viewer);
        controls = madeControls.get();
        AddPanel(ControlsPanel::kEntry, std::move(madeControls));
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] mu::viewer::ModelViewer& Viewer() const { return *setup->viewer; }

    // Opens the model `name` in the viewer, and frames until it is shown.
    void Show(std::string_view name) {
        const core::Result<void> opened = Viewer().Open(name);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        WaitForTheLoading();
        REQUIRE(Viewer().ModelShown());
    }

    // A click in the middle of `control`, where the last frame drew it, which only the shell uses.
    void Press(Control control) {
        const std::optional<core::Vec2> middle = controls->Middle(control);
        REQUIRE(middle.has_value());
        CHECK(Click(*middle) == authoring::EventUse::Shell);
    }

private:
    [[nodiscard]] authoring::SelectionKind AddKind(std::string_view title) {
        auto kind = shell.AddSelectionKind(title, nullptr);
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        return *kind;
    }

    void AddPanel(const authoring::PanelEntry& entry, std::unique_ptr<authoring::Panel> panel) {
        const auto added = shell.AddPanel(entry, std::move(panel));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }
};

} // namespace

TEST_CASE("[0005-CA-12] the panel Animations lists the clips of the model shown, with their keys") {
    PanelsFixture fixture;
    CHECK(AnimationsPanel::kEntry.name == "Animations");
    CHECK(AnimationsPanel::kEntry.title == "Animações");
    CHECK(fixture.shell.IsPanelOpen("Animations"));
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Nenhum modelo na tela."));
    CHECK_FALSE(Shows(shown, "Animação 1"));

    fixture.Show(viewer_setup::kModelName);
    shown = fixture.ShownText();
    INFO("what ImGui shows with test/model:\n", shown);
    CHECK(Shows(shown, "3 animações"));
    // Counted from 1, as the log of the viewer counts them.
    CHECK(Shows(shown, "Animação 1 (4 chaves)"));
    CHECK(Shows(shown, "Animação 2 (sem chaves)"));
    CHECK(Shows(shown, "Animação 3 (1 chave)"));
    CHECK_FALSE(Shows(shown, "Nenhum modelo"));

    // The list follows the model shown.
    fixture.Show(kOtherName);
    shown = fixture.ShownText();
    INFO("what ImGui shows with test/other:\n", shown);
    CHECK(Shows(shown, "1 animação"));
    CHECK(Shows(shown, "Animação 1 (2 chaves)"));
    CHECK_FALSE(Shows(shown, "Animação 2"));
}

TEST_CASE("[0005-CA-12] a clip chosen in the panel Animations plays as the arrows play it, and is chosen for "
          "the Inspector") {
    PanelsFixture fixture;
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    // Without a model shown, there is nothing to choose.
    fixture.animations->Choose(0);
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());

    fixture.Show(viewer_setup::kModelName);
    RunFrame(*fixture.setup, kOneTick);
    RunFrame(*fixture.setup, kOneTick);
    REQUIRE(viewer.Cursor().frame > 0.0F);
    fixture.animations->Choose(2);
    // The clip starts at its key 0, as with the arrows.
    CHECK(viewer.Clip() == 2);
    CHECK(viewer.Cursor() == ClipCursor{});
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->kind == *fixture.animationKind);
    CHECK(fixture.shell.Choice().Current()->value == 2);
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Sem inspetor para \"Animação\"."));
    CHECK(Shows(shown, "Animação 3 de 3, chave 0.00 de 1"));

    // A tick asked while paused is forgotten, as the arrows forget it.
    fixture.animations->Choose(0);
    viewer.SetPaused(true);
    viewer.StepOneTick();
    fixture.animations->Choose(0);
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor() == ClipCursor{});
    viewer.StepOneTick();
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor().frame == doctest::Approx(0.25F));

    // A clip that the model does not have changes nothing.
    fixture.animations->Choose(3);
    CHECK(viewer.Clip() == 0);
    CHECK(fixture.shell.Choice().Current()->value == 0);
}

TEST_CASE("[0005-CA-12] the choice of a clip is taken back when the viewer opens another model") {
    PanelsFixture fixture;
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    fixture.Show(viewer_setup::kModelName);
    fixture.animations->Choose(1);
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->kind == *fixture.animationKind);

    // Once the viewer opens another model, the clip of the one before is no longer chosen.
    REQUIRE(viewer.Open(kOtherName).has_value());
    fixture.Frame();
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());
    fixture.WaitForTheLoading();
    CHECK(viewer.Clip() == 0);

    // The same when the other model is shown before the panel is drawn again: the frames of the viewer alone
    // show it, and the panel takes the choice back in the next frame of the shell.
    fixture.animations->Choose(0);
    REQUIRE(fixture.shell.Choice().Current().has_value());
    REQUIRE(viewer.Open(viewer_setup::kModelName).has_value());
    viewer_setup::WaitForTheModel(*fixture.setup);
    CHECK(fixture.shell.Choice().Current().has_value());
    fixture.Frame();
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());

    // A clip of the model shown stays chosen, and a choice of another kind stays when the model changes.
    fixture.animations->Choose(2);
    fixture.Frames(2);
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->value == 2);
    fixture.shell.Choice().Choose(*fixture.modelKind, 1);
    fixture.Show(kOtherName);
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->kind == *fixture.modelKind);
    CHECK(fixture.shell.Choice().Current()->value == 1);
}

TEST_CASE("[0005-CA-12] each control of the panel Controls calls the command of its key") {
    PanelsFixture fixture;
    CHECK(ControlsPanel::kEntry.name == "Controls");
    CHECK(ControlsPanel::kEntry.title == "Controles");
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    fixture.Show(viewer_setup::kModelName);
    fixture.Frame();
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Animação 1 de 3, chave 0.00 de 4"));
    CHECK(Shows(shown, "Velocidade: 0.25 (chaves por tick)"));
    for (const std::string_view label : {"Pausa", "Um tick", "Fim da animação:", "Repetir", "Parar no fim",
                                         "Luz pela direção", "Câmera ao começo"}) {
        CHECK_MESSAGE(Shows(shown, label), label);
    }

    // The pause, as Space; and, while paused, one tick and only that one, as the dot.
    fixture.Press(Control::Pause);
    CHECK(viewer.Paused());
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor() == ClipCursor{});
    fixture.Press(Control::OneTick);
    RunFrame(*fixture.setup, kOneTick);
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor().frame == doctest::Approx(0.25F));
    shown = fixture.ShownText();
    CHECK(Shows(shown, "Animação 1 de 3, chave 0.25 de 4"));
    fixture.Press(Control::Pause);
    CHECK_FALSE(viewer.Paused());

    // The speed one step higher and lower, as + and -, never below 0 nor above 5.
    fixture.Press(Control::Faster);
    CHECK(viewer.SpeedSteps() == mu::viewer::kStartSpeedSteps + 1);
    fixture.Press(Control::Slower);
    fixture.Press(Control::Slower);
    CHECK(viewer.SpeedSteps() == mu::viewer::kStartSpeedSteps - 1);
    shown = fixture.ShownText();
    CHECK(Shows(shown, "Velocidade: 0.20 (chaves por tick)"));
    viewer.SetSpeedSteps(0);
    fixture.Press(Control::Slower);
    CHECK(viewer.SpeedSteps() == 0);
    viewer.SetSpeedSteps(mu::viewer::kMostSpeedSteps);
    fixture.Press(Control::Faster);
    CHECK(viewer.SpeedSteps() == mu::viewer::kMostSpeedSteps);

    // The end of the clip, as E.
    fixture.Press(Control::StopAtEnd);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    fixture.Press(Control::Repeat);
    CHECK(viewer.End() == ClipEnd::Repeat);

    // The factor of the direction of the light, as L.
    fixture.Press(Control::Light);
    CHECK_FALSE(viewer.LightOn());
    RunFrame(*fixture.setup, viewer_setup::kNoTime);
    CHECK_FALSE(viewer.Scene().Draws()[0].light.usesDirection);
    fixture.Press(Control::Light);
    CHECK(viewer.LightOn());

    // The camera back to where it started, as Home, after a drag over the scene turned it.
    RunFrame(*fixture.setup, viewer_setup::kNoTime);
    const core::Mat4 start = viewer.Scene().ViewProjection();
    CHECK(viewer.OnEvent(viewer_setup::MouseEvent(nexum::platform::EventKind::MouseButtonPressed)) ==
          mu::viewer::ViewerAnswer::Continue);
    CHECK(viewer.OnEvent(viewer_setup::MoveEvent(core::Vec2{30.0F, 0.0F})) ==
          mu::viewer::ViewerAnswer::Continue);
    CHECK(viewer.OnEvent(viewer_setup::MouseEvent(nexum::platform::EventKind::MouseButtonReleased)) ==
          mu::viewer::ViewerAnswer::Continue);
    RunFrame(*fixture.setup, viewer_setup::kNoTime);
    REQUIRE(viewer.Scene().ViewProjection() != start);
    fixture.Press(Control::Camera);
    RunFrame(*fixture.setup, viewer_setup::kNoTime);
    CHECK(viewer.Scene().ViewProjection() == start);
}

TEST_CASE(
    "[0005-CA-12] without a model, the panel Controls says so, and keeps the pause and the speed for the "
    "model that comes") {
    PanelsFixture fixture;
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Nenhum modelo na tela."));
    // The pause and the speed are of the viewer, as their keys are, with a model or without one.
    fixture.Press(Control::Pause);
    fixture.Press(Control::Faster);
    fixture.Press(Control::StopAtEnd);
    CHECK(viewer.Paused());
    CHECK(viewer.SpeedSteps() == mu::viewer::kStartSpeedSteps + 1);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    // The camera has nothing to bring back.
    fixture.Press(Control::Camera);
    CHECK(viewer.Camera() == nullptr);

    fixture.Show(viewer_setup::kModelName);
    CHECK(viewer.Paused());
    CHECK(viewer.SpeedSteps() == mu::viewer::kStartSpeedSteps + 1);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    // A clip without keys shows the reference pose.
    viewer.ChooseClip(1);
    const std::string keyless = fixture.ShownText();
    INFO("what ImGui shows with the clip without keys:\n", keyless);
    CHECK(Shows(keyless, "Animação 2 de 3, sem chaves: a pose de referência"));
}
