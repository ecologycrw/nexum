// The inspectors of a figure of slice 6 (CA-08): a click on a form, or on a monster, chooses its figure for
// the Inspector, as a click on a model of the panel Models chooses the model; the inspector of the model then
// shows the figure: a character, with the skeleton of the model of the player and its 5 parts, in the order
// of the drawing, with their meshes and their textures; a monster, with its monster model and the meshes
// that its data hide and make glow, or with the parts of its body over the skeleton; the source of the data
// of each; and the figure that loads or could not be opened. The inspector of an animation of a figure shows
// the action chosen in the panel Animations, the model whose clip it is, and each state that plays it, with
// the speed and the end of the game and their sources, as two states of a body play the same action. The
// inspectors of a loose model are those of slice 5 (ViewerInspectorsTest.cpp). The viewer, with the cache of
// the tests of the viewer (ViewerTestCache.hpp) and the data of its figures, and the shell are those of
// ViewerShell.hpp, which reads what the panels show and gives the shell the clicks.
#include <doctest/doctest.h>

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/AnimationInspector.hpp"
#include "Mu/Viewer/AnimationsPanel.hpp"
#include "Mu/Viewer/CharactersPanel.hpp"
#include "Mu/Viewer/ModelInspector.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Mu/Viewer/MonstersPanel.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Window.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace authoring = nexum::authoring;
namespace core = nexum::core;
using mu::characters::BodyState;
using mu::characters::CharactersData;
using mu::characters::ClassState;
using mu::characters::MonsterState;
using mu::viewer::AnimationInspector;
using mu::viewer::AnimationsPanel;
using mu::viewer::CharactersPanel;
using mu::viewer::FormPlace;
using mu::viewer::ModelInspector;
using mu::viewer::ModelViewer;
using mu::viewer::MonstersPanel;
using nexum::animation::ClipEnd;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;

// A target where the panels have room for their lines, as in the tests of slice 5.
constexpr nexum::platform::PixelSize kShellTarget{.width = 1024, .height = 768};

// The places of the forms of the data of the tests (TestCharactersData): the 5 parts, and the head that does
// not fit the skeleton.
constexpr FormPlace kPlain{.characterClass = 0, .form = 0};
constexpr FormPlace kStray{.characterClass = 0, .form = 1};

// The windows of the panels on the left, by their fixed names, as ImGui finds them (ToolShell.hpp). Since
// T27, the panel Animations is under the tabs of the others, so showing it only gives it the focus.
constexpr const char* kCharactersWindow = "###Characters";
constexpr const char* kMonstersWindow = "###Monsters";
constexpr const char* kAnimationsWindow = "###Animations";

// The text of the bonus of the speed, which the game adds and the viewer has not (TD-0063).
constexpr std::string_view kBonusText =
    "O jogo soma à velocidade o bônus da velocidade de ataque, que o visualizador não tem.";

[[nodiscard]] std::size_t Of(ClassState state) {
    return static_cast<std::size_t>(state);
}

[[nodiscard]] std::size_t Of(MonsterState state) {
    return static_cast<std::size_t>(state);
}

[[nodiscard]] std::size_t Of(BodyState state) {
    return static_cast<std::size_t>(state);
}

[[nodiscard]] std::vector<CacheFile> TestCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

// How many times `text` is in `shown`.
[[nodiscard]] std::size_t TimesShown(std::string_view shown, std::string_view text) {
    std::size_t count = 0;
    for (std::size_t at = shown.find(text); at != std::string_view::npos; at = shown.find(text, at + 1)) {
        ++count;
    }
    return count;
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

// The data of the panels, which must outlive them: a base of the fixture before the shell, so it is made
// first and goes last.
struct FiguresData {
    core::Result<CharactersData> data = viewer_test_cache::TestCharactersData();
};

// A viewer of the tests with the cache of the tests of the viewer, and a shell as the tools make it: the
// kinds of a model and of a clip, each with its inspector, and so the Inspector, alone on the right; and the
// panels Characters, in front, Monsters and Animations, in tabs on the left. A test brings a tab to the front
// as a click on it does, so only that panel of the left and the Inspector are drawn: the panels Characters
// and Monsters say the source of their figure and why it could not be opened too.
struct InspectorsFixture : FiguresData, viewer_shell::ViewerShell {
    std::optional<authoring::SelectionKind> modelKind;
    std::optional<authoring::SelectionKind> animationKind;
    ModelInspector* modelInspector = nullptr;
    CharactersPanel* characters = nullptr;
    MonstersPanel* monsters = nullptr;
    AnimationsPanel* animations = nullptr;

    InspectorsFixture() : ViewerShell(TestCacheFiles(), kShellTarget) {
        auto madeModel = std::make_unique<ModelInspector>(*setup->viewer, setup->textures);
        modelInspector = madeModel.get();
        modelKind = AddKind(mu::viewer::kModelKindTitle, std::move(madeModel));
        animationKind =
            AddKind(mu::viewer::kAnimationKindTitle, std::make_unique<AnimationInspector>(*setup->viewer));
        characters =
            AddPanel(CharactersPanel::kEntry, std::make_unique<CharactersPanel>(data, true, *setup->viewer,
                                                                                shell.Choice(), *modelKind));
        monsters =
            AddPanel(MonstersPanel::kEntry,
                     std::make_unique<MonstersPanel>(data, true, *setup->viewer, shell.Choice(), *modelKind));
        animations =
            AddPanel(AnimationsPanel::kEntry,
                     std::make_unique<AnimationsPanel>(*setup->viewer, shell.Choice(), *animationKind));
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] ModelViewer& Viewer() const { return *setup->viewer; }

    // Brings the tab of the panel whose window is `window` to the front of its side, as a click on the tab
    // does (ImGui focuses its window), and draws a frame with it.
    void ShowTab(const char* window) {
        ImGui::SetWindowFocus(window);
        Frame();
    }

    // A click in the middle of a line, where the last frame drew it, which only the shell uses; then the
    // frames until the figure it opened is shown or failed.
    void ClickLine(std::optional<core::Vec2> middle) {
        REQUIRE(middle.has_value());
        CHECK(Click(*middle) == authoring::EventUse::Shell);
        WaitForTheLoading();
    }

    // Opens a figure, and frames until it is shown.
    void ShowCharacter(FormPlace place) {
        const core::Result<void> opened = Viewer().OpenCharacter(*data, place.characterClass, place.form);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        Shown();
    }
    void ShowMonster(std::size_t monster) {
        const core::Result<void> opened = Viewer().OpenMonster(*data, monster);
        REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
        Shown();
    }

    // Whether the choice of the shell is of `kind`.
    [[nodiscard]] bool Chosen(const std::optional<authoring::SelectionKind>& kind) const {
        const std::optional<authoring::Selected> current = shell.Choice().Current();
        return current.has_value() && kind.has_value() && current->kind == *kind;
    }

private:
    void Shown() {
        WaitForTheLoading();
        REQUIRE(Viewer().ModelShown());
        Frame();
    }

    [[nodiscard]] authoring::SelectionKind AddKind(std::string_view title,
                                                   std::unique_ptr<authoring::Inspector> inspector) {
        auto kind = shell.AddSelectionKind(title, std::move(inspector));
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        return *kind;
    }

    template <typename Made>
    [[nodiscard]] Made* AddPanel(const authoring::PanelEntry& entry, std::unique_ptr<Made> panel) {
        Made* const added = panel.get();
        const auto taken = shell.AddPanel(entry, std::move(panel));
        REQUIRE_MESSAGE(taken.has_value(), (taken ? "" : taken.error().message));
        return added;
    }
};

} // namespace

TEST_CASE("[0006-CA-08] a click on a form chooses its character for the Inspector, which shows the skeleton, "
          "the 5 parts in the order of the drawing, their meshes and textures, and the source of the class") {
    InspectorsFixture fixture;
    // A clip chosen before, of no model, which the character takes the place of.
    fixture.shell.Choice().Choose(*fixture.animationKind, 0);
    fixture.ShowTab(kCharactersWindow);
    fixture.ClickLine(fixture.characters->LineMiddle(kPlain));
    REQUIRE(fixture.Viewer().ModelShown());
    CHECK(fixture.Chosen(fixture.modelKind));

    // The panel Animations in front, so the panel Characters, which says the source of the class too, is not
    // drawn.
    fixture.ShowTab(kAnimationsWindow);
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CheckInOrder(shown, {"Personagem Test Plain", "Fonte: the tests, the speeds of the class",
                         // The model of the player gives the bones, and draws no mesh.
                         "Esqueleto: test/skeleton", "Ossos (4)", "1. root (raiz)", "2. spine (pai 1)",
                         "3. head (pai 2)", "4. spare (vazio)",
                         // The parts, in the order the viewer draws them (kPartDrawingOrder).
                         "Peças (5)", "1. Botas: test/boots (1 malha)", "2. Luvas: test/gloves (1 malha)",
                         "3. Calça: test/pants (1 malha)", "4. Armadura: test/armor (1 malha)",
                         "5. Cabeça: test/head (2 malhas)",
                         // The meshes of the parts, in the same order, each with its part.
                         "Malhas (6)", "1. test/boots, body.jpg: opaco, 2 triângulos",
                         "2. test/gloves, body.jpg: opaco, 2 triângulos",
                         "3. test/pants, body.jpg: opaco, 2 triângulos",
                         "4. test/armor, body.jpg: opaco, 2 triângulos",
                         "5. test/head, body.jpg: opaco, 2 triângulos",
                         "6. test/head, hair_r.jpg: brilho, 2 triângulos",
                         // The textures sent for each part, from the folder of the player of the data.
                         "Texturas (6)", "1. test/boots, textures/player/body.jpg.ktx2: 4 × 4",
                         "2. test/gloves, textures/player/body.jpg.ktx2: 4 × 4",
                         "3. test/pants, textures/player/body.jpg.ktx2: 4 × 4",
                         "4. test/armor, textures/player/body.jpg.ktx2: 4 × 4",
                         "5. test/head, textures/player/body.jpg.ktx2: 4 × 4",
                         "6. test/head, textures/player/hair_r.jpg.ktx2: 4 × 4"});
    // Not the model of the player alone, as before slice 6 drew the figure.
    CHECK_FALSE(Shows(shown, "Modelo test/skeleton"));
    CHECK_FALSE(Shows(shown, "Malhas (0)"));
    // The meshes are those that the viewer draws, in the same states.
    REQUIRE(fixture.Viewer().MeshStates().size() == 6);
    CHECK(fixture.Viewer().MeshStates()[5] == mu::assets::MeshState::Glow);

    // The lines of the texture of the hair: the last one, after those of the other parts.
    fixture.Frame();
    CHECK(fixture.modelInspector->TextureMiddle(5).has_value());
    CHECK_FALSE(fixture.modelInspector->TextureMiddle(6).has_value());
}

TEST_CASE("[0006-CA-08] a click on a monster chooses it for the Inspector, which shows its model with the "
          "meshes that its data hide and make glow, or the parts of its body over the skeleton, and its "
          "source") {
    InspectorsFixture fixture;
    fixture.ShowTab(kMonstersWindow);
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kBeast));
    REQUIRE(fixture.Viewer().ModelShown());
    CHECK(fixture.Chosen(fixture.modelKind));
    fixture.ShowTab(kAnimationsWindow);
    std::string shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the beast:\n", shown);
        CheckInOrder(shown,
                     {"Monstro Test Beast", "Fonte: the tests", "Modelo: test/beast", "Ossos (1)",
                      "1. root (raiz)", "Malhas (3)",
                      // The head that the data hide, and the patch that they make glow.
                      "1. beasthead.jpg: fora do desenho, 2 triângulos",
                      "2. beastglow.jpg: brilho, 2 triângulos", "3. beastbody.jpg: opaco, 2 triângulos",
                      "Texturas (3)", "1. textures/monster/beasthead.jpg.ktx2: 4 × 4",
                      "2. textures/monster/beastglow.jpg.ktx2: 4 × 4",
                      "3. textures/monster/beastbody.jpg.ktx2: 4 × 4"});
        // A monster model draws its own meshes: no skeleton apart, and no parts.
        CHECK_FALSE(Shows(shown, "Esqueleto"));
        CHECK_FALSE(Shows(shown, "Peças"));
        CHECK_FALSE(Shows(shown, "speeds of the class"));
    }

    // The body of the Skeleton of the tests, over the skeleton of the character.
    fixture.ShowTab(kMonstersWindow);
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kBones));
    REQUIRE(fixture.Viewer().ModelShown());
    CHECK(fixture.Chosen(fixture.modelKind));
    fixture.ShowTab(kAnimationsWindow);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the bones:\n", shown);
    CheckInOrder(shown, {"Monstro Test Bones", "Fonte: the tests", "Esqueleto: test/skeleton", "Ossos (4)",
                         "Peças (1)", "1. test/bones (1 malha)", "Malhas (1)",
                         "1. test/bones, bones.jpg: opaco, 2 triângulos", "Texturas (1)",
                         "1. test/bones, textures/skill/bones.jpg.ktx2: 4 × 4"});
    // A body is no character: its parts have no place of the body of a form.
    CHECK_FALSE(Shows(shown, "Botas"));
    CHECK_FALSE(Shows(shown, "Modelo: test/bones"));
}

TEST_CASE("[0006-CA-08] the inspector of the figure says when a character or a monster loads, and when it "
          "could not be opened, with the reason") {
    InspectorsFixture fixture;
    // The panel Animations in front, so the panels Characters and Monsters, which say the failures of their
    // figures too, are not drawn.
    fixture.ShowTab(kAnimationsWindow);
    fixture.shell.Choice().Choose(*fixture.modelKind, 0);
    ModelViewer& viewer = fixture.Viewer();

    // The character loads its 6 models one after the other: the first frames show that it loads.
    REQUIRE(viewer.OpenCharacter(*fixture.data, kPlain.characterClass, kPlain.form).has_value());
    std::string shown = fixture.ShownText();
    {
        INFO("what ImGui shows while the character loads:\n", shown);
        CHECK(Shows(shown, "Carregando o personagem Test Plain..."));
        CHECK_FALSE(Shows(shown, "Ossos"));
    }
    fixture.WaitForTheLoading();
    REQUIRE(viewer.ModelShown());

    // The head that does not fit the skeleton.
    REQUIRE(viewer.OpenCharacter(*fixture.data, kStray.characterClass, kStray.form).has_value());
    fixture.WaitForTheLoading();
    REQUIRE(viewer.Failure().has_value());
    shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the stray head:\n", shown);
        CHECK(Shows(shown, "O personagem Test Stray não abriu: " + viewer.Failure()->reason));
        CHECK_FALSE(Shows(shown, "O modelo"));
        CHECK_FALSE(Shows(shown, "Ossos"));
    }

    // The monster model that the cache does not have, asked while the character loads, so it waits for the
    // loading of a model of the character to end.
    REQUIRE(viewer.OpenCharacter(*fixture.data, kPlain.characterClass, kPlain.form).has_value());
    REQUIRE(viewer.OpenMonster(*fixture.data, viewer_test_cache::kLostBeast).has_value());
    shown = fixture.ShownText();
    {
        INFO("what ImGui shows while the monster loads:\n", shown);
        CHECK(Shows(shown, "Carregando o monstro Test Lost Beast..."));
    }
    fixture.WaitForTheLoading();
    REQUIRE(viewer.Failure().has_value());
    shown = fixture.ShownText();
    INFO("what ImGui shows with the lost beast:\n", shown);
    CHECK(Shows(shown, "O monstro Test Lost Beast não abriu: " + viewer.Failure()->reason));
    CHECK_FALSE(Shows(shown, "Ossos"));
}

TEST_CASE("[0006-CA-08] the inspector of an animation of a character shows the action, the state that plays "
          "it, with the speed and the end of the game, and their sources") {
    InspectorsFixture fixture;
    ModelViewer& viewer = fixture.Viewer();
    fixture.ShowCharacter(kPlain);
    fixture.ShowTab(kAnimationsWindow);

    // The walk, at the speed of the class, and with the end of its action.
    fixture.animations->ChooseState(Of(ClassState::Walk));
    REQUIRE(fixture.Chosen(fixture.animationKind));
    std::string shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the walk:\n", shown);
        CheckInOrder(shown, {"Ação 2 do personagem Test Plain", "Animação 3 de 6 do modelo test/skeleton",
                             "2 chaves", "Fim da animação: Repetir", "Trava da raiz (X e Y): não",
                             "Estado Andar, no jogo: velocidade 0.33 (chaves por tick), Repetir",
                             "Fonte da velocidade: the tests, the speeds of the class",
                             "Fonte do fim: the tests, the walk"});
        // Not the name of the form as the model of the clip, as slice 5 named the model shown.
        CHECK_FALSE(Shows(shown, "do modelo Test Plain"));
        CHECK_FALSE(Shows(shown, kBonusText));
        CHECK(TimesShown(shown, "Estado ") == 1);
    }

    // The punch, whose speed the game adds a bonus to.
    fixture.animations->ChooseState(Of(ClassState::Punch));
    shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the punch:\n", shown);
        CheckInOrder(shown, {"Ação 0 do personagem Test Plain", "Animação 1 de 6 do modelo test/skeleton",
                             "Estado Soco, no jogo: velocidade 0.5 (chaves por tick), Repetir",
                             "Fonte da velocidade e do fim: the tests, the punch", std::string(kBonusText)});
    }

    // The death, which stops at its end; the end changed by hand plays, and the state keeps the one of the
    // game.
    fixture.animations->ChooseState(Of(ClassState::Death));
    viewer.SetEnd(ClipEnd::Repeat);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the death:\n", shown);
    CheckInOrder(shown, {"Ação 5 do personagem Test Plain", "Animação 6 de 6 do modelo test/skeleton",
                         "Fim da animação: Repetir",
                         "Estado Morte, no jogo: velocidade 0.2 (chaves por tick), Parar no fim",
                         "Fonte da velocidade e do fim: the tests, the death"});
}

TEST_CASE("[0006-CA-08] the inspector of an animation of a monster and of a body shows each state that plays "
          "the action") {
    InspectorsFixture fixture;
    fixture.ShowMonster(viewer_test_cache::kBeast);
    fixture.ShowTab(kAnimationsWindow);
    fixture.animations->ChooseState(Of(MonsterState::Death));
    std::string shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the death of the beast:\n", shown);
        CheckInOrder(shown, {"Ação 6 do monstro Test Beast", "Animação 7 de 7 do modelo test/beast",
                             "Fim da animação: Parar no fim",
                             "Estado Morte, no jogo: velocidade 0.25 (chaves por tick), Parar no fim",
                             "Fonte da velocidade e do fim: the tests, the actions of the beast"});
    }

    // The body plays the action 1 of the player in two states, and the action 0 in two others.
    fixture.ShowMonster(viewer_test_cache::kBones);
    fixture.animations->ChooseState(Of(BodyState::SafeIdle));
    shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the idle of the body:\n", shown);
        CheckInOrder(shown,
                     {"Ação 1 do monstro Test Bones", "Animação 2 de 6 do modelo test/skeleton",
                      "Estado Parado, no jogo: velocidade 0.3 (chaves por tick), Repetir",
                      "Fonte da velocidade e do fim: the tests, the idle",
                      "Estado Parado na zona segura, no jogo: velocidade 0.3 (chaves por tick), Repetir",
                      "Fonte da velocidade e do fim: the tests, the idle"});
        CHECK(TimesShown(shown, "Estado ") == 2);
    }
    fixture.animations->ChooseState(Of(BodyState::Attack2));
    shown = fixture.ShownText();
    {
        INFO("what ImGui shows with the attacks of the body:\n", shown);
        CheckInOrder(shown, {"Ação 0 do monstro Test Bones",
                             "Estado Ataque 1, no jogo: velocidade 0.5 (chaves por tick), Repetir",
                             "Fonte da velocidade e do fim: the tests, the punch", std::string(kBonusText),
                             "Estado Ataque 2, no jogo: velocidade 0.5 (chaves por tick), Repetir",
                             "Fonte da velocidade e do fim: the tests, the punch", std::string(kBonusText)});
        CHECK(TimesShown(shown, "Estado ") == 2);
    }
    // The walk of a body, at the speed of the class of the body.
    fixture.animations->ChooseState(Of(BodyState::Walk));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the walk of the body:\n", shown);
    CheckInOrder(shown, {"Ação 2 do monstro Test Bones",
                         "Estado Andar, no jogo: velocidade 0.33 (chaves por tick), Repetir",
                         "Fonte da velocidade: the tests, the speeds of the class",
                         "Fonte do fim: the tests, the walk"});
}
