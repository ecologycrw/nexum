// The states of a figure in the panels Animations and Controls of slice 6 (CA-08 and CA-09): the states of a
// character, of a monster and of a body, each with the number of its action, in the panel Animations; the
// figure that starts in its idle; a click on a state, given to the shell where the panel drew it, which plays
// its action at the speed and with the end of the game; a state whose action the model does not have; the
// arrows that go through the states; and, in the panel Controls, the speed and the end of the game with their
// sources, the speed and the end changed by hand, "Voltar à do jogo", and a loose model, which keeps the
// panel of slice 5. The viewer, with the cache of the tests of the viewer (ViewerTestCache.hpp) and the data
// of its figures, whose speeds are not steps of the speed chosen by hand, and the shell are those of
// ViewerShell.hpp, which reads what the panels show and gives the shell the clicks.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/ControlsPanel.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
namespace platform = nexum::platform;
using mu::characters::CharactersData;
using mu::characters::ClassState;
using mu::characters::MonsterState;
using mu::viewer::AnimationsPanel;
using mu::viewer::ControlsPanel;
using mu::viewer::ModelViewer;
using nexum::animation::ClipCursor;
using nexum::animation::ClipEnd;
using viewer_setup::RunFrame;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;
using Control = ControlsPanel::Control;

// A target where the panels have room for their lines, as in the tests of slice 5.
constexpr platform::PixelSize kShellTarget{.width = 1024, .height = 768};
constexpr nexum::time::Seconds kOneTick{0.04};

// The places of the classes and of the forms of the data of the tests (TestCharactersData).
constexpr std::size_t kPlainClass = 0;
constexpr std::size_t kPlainForm = 0;
constexpr std::size_t kPulseClass = 1;

[[nodiscard]] std::size_t Of(ClassState state) {
    return static_cast<std::size_t>(state);
}

[[nodiscard]] std::size_t Of(MonsterState state) {
    return static_cast<std::size_t>(state);
}

[[nodiscard]] std::vector<CacheFile> TestCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

// Whether `shown` has each of `texts`, in their order.
void CheckInOrder(std::string_view shown, const std::vector<std::string>& texts) {
    std::size_t from = 0;
    for (const std::string& text : texts) {
        CAPTURE(text);
        const std::size_t at = shown.find(text, from);
        CHECK(at != std::string_view::npos);
        if (at != std::string_view::npos) {
            from = at + text.size();
        }
    }
}

// A viewer of the tests with the cache of the tests of the viewer, and a shell with the kinds of a model and
// of a clip, without the inspectors, and the panels Animations, on the left, and Controls, at the bottom, as
// the tools put them.
struct StatesFixture : viewer_shell::ViewerShell {
    CharactersData data = viewer_test_cache::TestCharactersData();
    std::optional<authoring::SelectionKind> animationKind;
    AnimationsPanel* animations = nullptr;
    ControlsPanel* controls = nullptr;

    StatesFixture() : ViewerShell(TestCacheFiles(), kShellTarget) {
        REQUIRE(shell.AddSelectionKind(mu::viewer::kModelKindTitle, nullptr).has_value());
        auto kind = shell.AddSelectionKind(mu::viewer::kAnimationKindTitle, nullptr);
        REQUIRE(kind.has_value());
        animationKind = *kind;
        auto madeAnimations = std::make_unique<AnimationsPanel>(*setup->viewer, shell.Choice(), *kind);
        animations = madeAnimations.get();
        AddPanel(AnimationsPanel::kEntry, std::move(madeAnimations));
        auto madeControls = std::make_unique<ControlsPanel>(*setup->viewer);
        controls = madeControls.get();
        AddPanel(ControlsPanel::kEntry, std::move(madeControls));
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] ModelViewer& Viewer() const { return *setup->viewer; }

    // Opens a figure, and frames until it is shown.
    void ShowCharacter(std::size_t characterClass, std::size_t form = kPlainForm) {
        const core::Result<void> opened = Viewer().OpenCharacter(data, characterClass, form);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        Shown();
    }
    void ShowMonster(std::size_t monster) {
        const core::Result<void> opened = Viewer().OpenMonster(data, monster);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        Shown();
    }
    void ShowModel(std::string_view name) {
        const core::Result<void> opened = Viewer().Open(name);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        Shown();
    }

    // A click in the middle of the line of the state at `state`, where the last frame drew it, which only the
    // shell uses.
    void ClickState(std::size_t state) {
        Frame();
        const std::optional<core::Vec2> middle = animations->StateMiddle(state);
        REQUIRE(middle.has_value());
        CHECK(Click(*middle) == authoring::EventUse::Shell);
    }

    // A click in the middle of `control`, where the last frame drew it, which only the shell uses.
    void Press(Control control) {
        Frame();
        const std::optional<core::Vec2> middle = controls->Middle(control);
        REQUIRE(middle.has_value());
        CHECK(Click(*middle) == authoring::EventUse::Shell);
    }

    // A key pressed, as the platform sends it, given to the viewer.
    void Key(platform::Key key) {
        platform::Event event;
        event.kind = platform::EventKind::KeyPressed;
        event.key = key;
        CHECK(Viewer().OnEvent(event) == mu::viewer::ViewerAnswer::Continue);
    }

    [[nodiscard]] std::size_t WarningsWith(std::string_view text) const {
        std::size_t count = 0;
        for (const auto& entry : setup->sink.Entries()) {
            if (entry.level == nexum::debug::LogLevel::Warning && Shows(entry.message, text)) {
                ++count;
            }
        }
        return count;
    }

private:
    void Shown() {
        WaitForTheLoading();
        REQUIRE(Viewer().ModelShown());
        Frame();
    }

    void AddPanel(const authoring::PanelEntry& entry, std::unique_ptr<authoring::Panel> panel) {
        const auto added = shell.AddPanel(entry, std::move(panel));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }
};

} // namespace

TEST_CASE(
    "[0006-CA-08] the panel Animações lists the states of a character, of a monster and of a body, with "
    "the number of the action, and each figure starts in its idle") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();

    fixture.ShowCharacter(kPlainClass);
    // The idle of the class, its action 1, at the speed and with the end of the game.
    REQUIRE(viewer.States().size() == mu::characters::kClassStateCount);
    CHECK(viewer.State() == Of(ClassState::Idle));
    CHECK(viewer.Clip() == 1);
    CHECK(viewer.Speed() == doctest::Approx(0.3F));
    CHECK(viewer.End() == ClipEnd::Repeat);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the character:\n", shown);
    CHECK(Shows(shown, "6 estados"));
    CheckInOrder(shown, {"Parado (ação 1)", "Andar (ação 2)", "Correr (ação 3)", "Soco (ação 0)",
                         "Dano (ação 4)", "Morte (ação 5)"});
    // The states take the place of the list of the clips of the model of the player.
    CHECK_FALSE(Shows(shown, "animações"));
    CHECK_FALSE(Shows(shown, "Animação 1 (2 chaves)"));
    CHECK_FALSE(fixture.animations->StateMiddle(mu::characters::kClassStateCount).has_value());

    fixture.ShowMonster(viewer_test_cache::kBeast);
    REQUIRE(viewer.States().size() == mu::characters::kMonsterActionCount);
    CHECK(viewer.State() == Of(MonsterState::Idle));
    CHECK(viewer.Clip() == 0);
    CHECK(viewer.Speed() == doctest::Approx(0.3F));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the monster:\n", shown);
    CHECK(Shows(shown, "7 estados"));
    CheckInOrder(shown, {"Parado (ação 0)", "Parado 2 (ação 1)", "Andar (ação 2)", "Ataque 1 (ação 3)",
                         "Ataque 2 (ação 4)", "Dano (ação 5)", "Morte (ação 6)"});
    CHECK_FALSE(Shows(shown, "Correr"));

    // The body of the Skeleton of the tests plays the actions of the player that its data give its states.
    fixture.ShowMonster(viewer_test_cache::kBones);
    REQUIRE(viewer.States().size() == mu::characters::kBodyStateCount);
    CHECK(viewer.State() == std::size_t{0});
    CHECK(viewer.Clip() == 1);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the body:\n", shown);
    CHECK(Shows(shown, "8 estados"));
    CheckInOrder(shown,
                 {"Parado (ação 1)", "Parado na zona segura (ação 1)", "Andar (ação 2)", "Correr (ação 3)",
                  "Ataque 1 (ação 0)", "Ataque 2 (ação 0)", "Dano (ação 4)", "Aparecer (ação 5)"});

    // A loose model has no states: the panel lists its clips, as in slice 5.
    fixture.ShowModel(viewer_test_cache::kModelName);
    CHECK(viewer.States().empty());
    CHECK_FALSE(viewer.State().has_value());
    CHECK(viewer.Clip() == 0);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the loose model:\n", shown);
    CHECK(Shows(shown, "1 animação"));
    CHECK(Shows(shown, "Animação 1 (4 chaves)"));
    CHECK_FALSE(Shows(shown, "estados"));
    CHECK_FALSE(fixture.animations->StateMiddle(0).has_value());
}

TEST_CASE("[0006-CA-08] a click on a state plays its action at the speed and with the end of the game, and "
          "chooses its clip for the Inspector") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    fixture.ShowCharacter(kPlainClass);
    RunFrame(*fixture.setup, kOneTick);
    REQUIRE(viewer.Cursor().frame > 0.0F);

    // The walk plays the action 2 from its key 0, at the speed of the walk of the class.
    fixture.ClickState(Of(ClassState::Walk));
    CHECK(viewer.State() == Of(ClassState::Walk));
    CHECK(viewer.Clip() == 2);
    CHECK(viewer.Cursor() == ClipCursor{});
    CHECK(viewer.Speed() == doctest::Approx(viewer_test_cache::kTestWalkSpeed));
    CHECK(viewer.End() == ClipEnd::Repeat);
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->kind == *fixture.animationKind);
    CHECK(fixture.shell.Choice().Current()->value == 2);
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor().frame == doctest::Approx(0.33F));

    // The death stops at its end: a clip of 2 keys holds just before its last key ends.
    fixture.ClickState(Of(ClassState::Death));
    CHECK(viewer.Clip() == 5);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    CHECK(viewer.Speed() == doctest::Approx(0.2F));
    for (int tick = 0; tick < 20; ++tick) {
        RunFrame(*fixture.setup, kOneTick);
    }
    CHECK(viewer.Cursor().frame == doctest::Approx(1.99F));
    CHECK(fixture.shell.Choice().Current()->value == 5);

    // The attack of a monster plays the action of its number, at the speed of the action of its model.
    fixture.ShowMonster(viewer_test_cache::kBeast);
    fixture.ClickState(Of(MonsterState::Attack1));
    CHECK(viewer.State() == Of(MonsterState::Attack1));
    CHECK(viewer.Clip() == 3);
    CHECK(viewer.Speed() == doctest::Approx(0.33F));
    RunFrame(*fixture.setup, kOneTick);
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor().frame == doctest::Approx(0.66F));

    // A state that the figure does not have changes nothing.
    viewer.ChooseState(mu::characters::kMonsterActionCount);
    CHECK(viewer.State() == Of(MonsterState::Attack1));
    CHECK(viewer.Clip() == 3);
}

TEST_CASE("[0006-CA-08] a state whose action the model does not have is listed, plays nothing and is in the "
          "log, and a figure without its idle starts at the first clip") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    // The death of the first class plays the action 9, which the skeleton of the tests does not have.
    fixture.data.playerActions.push_back(
        mu::characters::PlayerAction{.action = 9,
                                     .timing = {.speed = 0.2F, .end = ClipEnd::StopAtEnd},
                                     .bonus = mu::characters::SpeedBonus::None,
                                     .source = "the tests, an action that the skeleton does not have"});
    fixture.data.classes[kPlainClass].states[Of(ClassState::Death)] = 9;
    fixture.ShowCharacter(kPlainClass);
    CHECK(fixture.WarningsWith("the model test/skeleton has no clip for the state Morte (action 9), so the "
                               "viewer cannot play it") == 1);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Morte (ação 9): o modelo não tem essa animação"));
    CHECK(viewer.State() == Of(ClassState::Idle));

    // A click on it, or the command, plays nothing.
    fixture.ClickState(Of(ClassState::Death));
    CHECK(viewer.State() == Of(ClassState::Idle));
    CHECK(viewer.Clip() == 1);
    viewer.ChooseState(Of(ClassState::Death));
    CHECK(viewer.State() == Of(ClassState::Idle));

    // Without its idle, the character starts at the first clip of the model, without a state, at the speed
    // and with the end chosen by hand.
    fixture.data.classes[kPulseClass].states[Of(ClassState::Idle)] = 9;
    fixture.ShowCharacter(kPulseClass);
    CHECK(fixture.WarningsWith("has no clip for the state Parado (action 9)") == 1);
    CHECK_FALSE(viewer.State().has_value());
    CHECK(viewer.Clip() == 0);
    CHECK(viewer.SpeedSteps() == mu::viewer::kStartSpeedSteps);
    CHECK(viewer.Speed() == doctest::Approx(0.25F));
    shown = fixture.ShownText();
    INFO("what ImGui shows without the idle:\n", shown);
    CHECK(Shows(shown, "Parado (ação 9): o modelo não tem essa animação"));
    CHECK(Shows(shown, "Animação 1 de 6, chave 0.00 de 2"));
    CHECK_FALSE(Shows(shown, "a do jogo"));
}

TEST_CASE("[0006-CA-08] in a figure, the arrows go through its states, and skip a state that the model "
          "cannot play") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    fixture.ShowMonster(viewer_test_cache::kBeast);
    fixture.Key(platform::Key::Right);
    CHECK(viewer.State() == Of(MonsterState::SecondIdle));
    CHECK(viewer.Clip() == 1);
    CHECK(viewer.Speed() == doctest::Approx(0.2F));
    fixture.Key(platform::Key::Left);
    fixture.Key(platform::Key::Left);
    // Around, from the first to the last.
    CHECK(viewer.State() == Of(MonsterState::Death));
    CHECK(viewer.Clip() == 6);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    fixture.Key(platform::Key::Right);
    CHECK(viewer.State() == Of(MonsterState::Idle));

    // The run of the character plays an action that the skeleton does not have, so the arrows skip it.
    fixture.data.playerActions.push_back(mu::characters::PlayerAction{
        .action = 9, .timing = {}, .bonus = mu::characters::SpeedBonus::None, .source = "the tests"});
    fixture.data.classes[kPlainClass].states[Of(ClassState::Run)] = 9;
    fixture.ShowCharacter(kPlainClass);
    fixture.Key(platform::Key::Right);
    CHECK(viewer.State() == Of(ClassState::Walk));
    fixture.Key(platform::Key::Right);
    CHECK(viewer.State() == Of(ClassState::Punch));
    fixture.Key(platform::Key::Left);
    CHECK(viewer.State() == Of(ClassState::Walk));
}

TEST_CASE("[0006-CA-09] the panel Controles shows the speed and the end of the game of the state that plays, "
          "with their sources") {
    StatesFixture fixture;
    fixture.ShowCharacter(kPlainClass);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the idle:\n", shown);
    CHECK(Shows(shown, "Estado Parado (ação 1), chave 0.00 de 2"));
    CHECK(Shows(shown, "Velocidade: 0.3 (chaves por tick), a do jogo"));
    CHECK(Shows(shown, "(o do jogo)"));
    CHECK(Shows(shown, "Fonte da velocidade e do fim: the tests, the idle"));
    CHECK(Shows(shown, "Voltar à do jogo"));
    CHECK_FALSE(Shows(shown, "à mão"));
    CHECK_FALSE(Shows(shown, "bônus"));
    // Nothing was changed by hand, so the button takes no click.
    fixture.Press(Control::BackToGame);
    CHECK(fixture.Viewer().Speed() == doctest::Approx(0.3F));

    // The walk takes its speed from the class, and its end from its action.
    fixture.ClickState(Of(ClassState::Walk));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the walk:\n", shown);
    CHECK(Shows(shown, "Estado Andar (ação 2), chave 0.00 de 2"));
    CHECK(Shows(shown, "Velocidade: 0.33 (chaves por tick), a do jogo"));
    CHECK(Shows(shown, "Fonte da velocidade: the tests, the speeds of the class"));
    CHECK(Shows(shown, "Fonte do fim: the tests, the walk"));

    // The punch has the bonus of the attack speed, which the viewer does not have.
    fixture.ClickState(Of(ClassState::Punch));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the punch:\n", shown);
    CHECK(Shows(shown, "Velocidade: 0.5 (chaves por tick), a do jogo"));
    CHECK(Shows(shown,
                "O jogo soma à velocidade o bônus da velocidade de ataque, que o visualizador não tem."));

    // The death of a monster, which stops at its end.
    fixture.ShowMonster(viewer_test_cache::kBeast);
    fixture.ClickState(Of(MonsterState::Death));
    CHECK(fixture.Viewer().End() == ClipEnd::StopAtEnd);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the death of the monster:\n", shown);
    CHECK(Shows(shown, "Estado Morte (ação 6), chave 0.00 de 2"));
    CHECK(Shows(shown, "Velocidade: 0.25 (chaves por tick), a do jogo"));
    CHECK(Shows(shown, "Fonte da velocidade e do fim: the tests, the actions of the beast"));
    CHECK_FALSE(Shows(shown, "bônus"));
}

TEST_CASE(
    "[0006-CA-09] the speed and the end change by hand, and \"Voltar à do jogo\" gives back those of the "
    "game") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    fixture.ShowCharacter(kPlainClass);
    fixture.ClickState(Of(ClassState::Walk));

    // "+" goes to the first step of 0.05 above the speed of the game, and the speed is then by hand.
    fixture.Press(Control::Faster);
    CHECK(viewer.Speed() == doctest::Approx(0.35F));
    CHECK(viewer.SpeedByHand());
    CHECK_FALSE(viewer.EndByHand());
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the speed by hand:\n", shown);
    CHECK(Shows(shown, "Velocidade: 0.35 (chaves por tick), à mão; a do jogo: 0.33"));
    CHECK(Shows(shown, "(o do jogo)"));
    RunFrame(*fixture.setup, kOneTick);
    CHECK(viewer.Cursor().frame == doctest::Approx(0.35F));
    fixture.Press(Control::Slower);
    fixture.Press(Control::Slower);
    CHECK(viewer.Speed() == doctest::Approx(0.25F));

    // The end by hand.
    fixture.Press(Control::StopAtEnd);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    CHECK(viewer.EndByHand());
    shown = fixture.ShownText();
    INFO("what ImGui shows with the end by hand:\n", shown);
    CHECK(Shows(shown, "(à mão; o do jogo: Repetir)"));

    // Back to those of the game, while the clip goes on where it was.
    const ClipCursor before = viewer.Cursor();
    REQUIRE(before.frame > 0.0F);
    fixture.Press(Control::BackToGame);
    CHECK(viewer.Speed() == doctest::Approx(viewer_test_cache::kTestWalkSpeed));
    CHECK(viewer.End() == ClipEnd::Repeat);
    CHECK_FALSE(viewer.SpeedByHand());
    CHECK_FALSE(viewer.EndByHand());
    CHECK(viewer.State() == Of(ClassState::Walk));
    CHECK(viewer.Cursor() == before);
    shown = fixture.ShownText();
    INFO("what ImGui shows back with the game:\n", shown);
    CHECK(Shows(shown, "Velocidade: 0.33 (chaves por tick), a do jogo"));
    CHECK(Shows(shown, "(o do jogo)"));
    CHECK_FALSE(Shows(shown, "à mão"));

    // "-" goes to the first step below the speed of the game; the keys change by hand too.
    fixture.Press(Control::Slower);
    CHECK(viewer.Speed() == doctest::Approx(0.30F));
    viewer.BackToGame();
    fixture.Key(platform::Key::Equals);
    CHECK(viewer.Speed() == doctest::Approx(0.35F));
    fixture.Key(platform::Key::E);
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    CHECK(viewer.EndByHand());

    // Another state plays at the speed and with the end of the game.
    fixture.ClickState(Of(ClassState::Run));
    CHECK(viewer.Speed() == doctest::Approx(viewer_test_cache::kTestRunSpeed));
    CHECK(viewer.End() == ClipEnd::Repeat);
    CHECK_FALSE(viewer.SpeedByHand());
    CHECK_FALSE(viewer.EndByHand());

    // So does another figure, from its idle.
    fixture.Press(Control::Faster);
    fixture.ShowMonster(viewer_test_cache::kBeast);
    CHECK(viewer.State() == Of(MonsterState::Idle));
    CHECK(viewer.Speed() == doctest::Approx(0.3F));
    CHECK_FALSE(viewer.SpeedByHand());
}

TEST_CASE("[0006-CA-09] with a loose model, the panel Controles is as in slice 5, with the speed and the end "
          "chosen by hand") {
    StatesFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    fixture.ShowCharacter(kPlainClass);
    // By hand on the character: 0.35, and the end at the end.
    fixture.Press(Control::Faster);
    fixture.Press(Control::StopAtEnd);
    REQUIRE(viewer.SpeedSteps() == 7);

    fixture.ShowModel(viewer_test_cache::kModelName);
    CHECK_FALSE(viewer.State().has_value());
    CHECK(viewer.Speed() == doctest::Approx(0.35F));
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    CHECK_FALSE(viewer.SpeedByHand());
    CHECK_FALSE(viewer.EndByHand());
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the loose model:\n", shown);
    CHECK(Shows(shown, "Animação 1 de 1, chave 0.00 de 4"));
    CHECK(Shows(shown, "Velocidade: 0.35 (chaves por tick)"));
    for (const std::string_view text :
         {"Estado", "a do jogo", "à mão", "o do jogo", "Fonte", "Voltar à do jogo"}) {
        CHECK_MESSAGE(!Shows(shown, text), text);
    }
    CHECK_FALSE(fixture.controls->Middle(Control::BackToGame).has_value());
    // The command has nothing to give back.
    viewer.BackToGame();
    CHECK(viewer.Speed() == doctest::Approx(0.35F));
    CHECK(viewer.End() == ClipEnd::StopAtEnd);
    // And a state is no command of a loose model.
    viewer.ChooseState(0);
    CHECK_FALSE(viewer.State().has_value());
}
