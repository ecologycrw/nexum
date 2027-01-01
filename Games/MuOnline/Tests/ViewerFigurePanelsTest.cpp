// The panels Characters and Monsters of slice 6 (CA-08): the 7 classes of the data file of the repository,
// each with its forms, and its 20 monsters, each with the number, the map and the level on the server; a
// click on a line, given to the shell where the panel drew it, opens the figure in place of the one before;
// the source of the figure opened; a figure that could not be opened, in its own panel, with the reason; and
// a data file that is not valid, and no cache, in both panels, while the loose models still open. The viewer,
// with the cache of the tests of the viewer (ViewerTestCache.hpp) and its figures, and the shell are those of
// ViewerShell.hpp, which reads what the panels show and gives the shell the clicks.
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharactersFile.hpp"
#include "Mu/Viewer/CharactersPanel.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Mu/Viewer/MonstersPanel.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Platform/Window.hpp"
#include "RepositoryCharacters.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace core = nexum::core;
using mu::characters::CharactersData;
using mu::viewer::CharactersPanel;
using mu::viewer::FigureKind;
using mu::viewer::FormPlace;
using mu::viewer::MonstersPanel;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;

// A target where the panels of both sides have room for their lines.
constexpr nexum::platform::PixelSize kShellTarget{.width = 1024, .height = 768};

// The places of the forms of the data of the tests (TestCharactersData): the 5 parts, the head that does not
// fit the skeleton, the pants that the cache does not have, and the class whose hair pulses.
constexpr FormPlace kPlain{.characterClass = 0, .form = 0};
constexpr FormPlace kStray{.characterClass = 0, .form = 1};
constexpr FormPlace kBare{.characterClass = 0, .form = 2};
constexpr FormPlace kPulse{.characterClass = 1, .form = 0};

[[nodiscard]] std::vector<CacheFile> TestCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

[[nodiscard]] std::vector<std::string> NamesOf(std::span<const nexum::asset_loading::LoadedModel> models) {
    std::vector<std::string> names;
    for (const nexum::asset_loading::LoadedModel& model : models) {
        names.push_back(model.name);
    }
    return names;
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
struct PanelsData {
    core::Result<CharactersData> data;
};

// Whether the panels of a fixture have a cache, where the figures come from.
enum class FiguresCache : std::uint8_t { Open, None };

// A viewer of the tests with the cache of the tests of the viewer, and a shell with the kind of a model, for
// which the panels choose their figures, without its inspector, and the panels Characters, on the left, and
// Monsters, on the right, so both are drawn in each frame: on the same side, as the tools put them, they
// would be tabs, and only the chosen tab is drawn. The kind brings the Inspector to the right, before the
// panel Monsters, so the tab of the panel Monsters is brought to the front, as a click on it does.
struct FiguresFixture : PanelsData, viewer_shell::ViewerShell {
    std::optional<nexum::authoring::SelectionKind> modelKind;
    CharactersPanel* characters = nullptr;
    MonstersPanel* monsters = nullptr;

    explicit FiguresFixture(core::Result<CharactersData> figures, FiguresCache cache = FiguresCache::Open)
        : PanelsData{std::move(figures)}, ViewerShell(TestCacheFiles(), kShellTarget) {
        const bool cacheOpen = cache == FiguresCache::Open;
        auto kind = shell.AddSelectionKind(mu::viewer::kModelKindTitle, nullptr);
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        modelKind = *kind;
        auto madeCharacters =
            std::make_unique<CharactersPanel>(data, cacheOpen, *setup->viewer, shell.Choice(), *kind);
        characters = madeCharacters.get();
        AddPanel(CharactersPanel::kEntry, std::move(madeCharacters));
        auto madeMonsters =
            std::make_unique<MonstersPanel>(data, cacheOpen, *setup->viewer, shell.Choice(), *kind);
        monsters = madeMonsters.get();
        AddPanel(nexum::authoring::PanelEntry{.name = MonstersPanel::kEntry.name,
                                              .title = MonstersPanel::kEntry.title,
                                              .side = nexum::authoring::PanelSide::Right},
                 std::move(madeMonsters));
        Frame();
        ImGui::SetWindowFocus("###Monsters");
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] mu::viewer::ModelViewer& Viewer() const { return *setup->viewer; }

    // A click in the middle of a line, where the last frame drew it, which only the shell uses; then the
    // frames until the figure it opened is shown or failed.
    void ClickLine(std::optional<core::Vec2> middle) {
        REQUIRE(middle.has_value());
        CHECK(Click(*middle) == nexum::authoring::EventUse::Shell);
        WaitForTheLoading();
    }

private:
    void AddPanel(const nexum::authoring::PanelEntry& entry, std::unique_ptr<nexum::authoring::Panel> panel) {
        const auto added = shell.AddPanel(entry, std::move(panel));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }
};

// The data of the tests, in the result that the panels take.
[[nodiscard]] core::Result<CharactersData> TestData() {
    return viewer_test_cache::TestCharactersData();
}

} // namespace

TEST_CASE(
    "[0006-CA-08] the panel Personagens lists the 7 classes of the data file of the repository, each with "
    "its forms") {
    CHECK(CharactersPanel::kEntry.name == "Characters");
    CHECK(CharactersPanel::kEntry.title == "Personagens");
    CHECK(CharactersPanel::kEntry.side == nexum::authoring::PanelSide::Left);
    FiguresFixture fixture(repository_characters::RepositoryData());
    const CharactersData& data = *fixture.data;
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "7 classes, 18 formas"));
    // Each class by the name of its first form, with how many forms it has (the spec of the animations of the
    // knowledge center, section 9), and then its forms, in the order of the file.
    CHECK(Shows(shown, "Dark Wizard (3 formas)"));
    CHECK(Shows(shown, "Magic Gladiator (2 formas)"));
    CHECK(Shows(shown, "Rage Fighter (2 formas)"));
    std::vector<std::string> lines;
    for (std::size_t characterClass = 0; characterClass < data.classes.size(); ++characterClass) {
        const auto& forms = data.classes[characterClass].forms;
        lines.push_back(forms.front().name + " (" + std::to_string(forms.size()) + " formas)");
        for (std::size_t form = 0; form < forms.size(); ++form) {
            lines.push_back(forms[form].name);
            CHECK(fixture.characters->LineMiddle(FormPlace{.characterClass = characterClass, .form = form})
                      .has_value());
        }
    }
    REQUIRE(lines.size() == 25);
    CheckInOrder(shown, lines);
    // Nothing chosen yet, and no line beyond the forms of a class.
    CHECK_FALSE(fixture.characters->Marked().has_value());
    CHECK_FALSE(fixture.characters->LineMiddle(FormPlace{.characterClass = 4, .form = 2}).has_value());
    CHECK_FALSE(fixture.characters->LineMiddle(FormPlace{.characterClass = 7, .form = 0}).has_value());
}

TEST_CASE(
    "[0006-CA-08] the panel Monstros lists the 20 monsters of the data file of the repository, with the "
    "number, the map and the level") {
    CHECK(MonstersPanel::kEntry.name == "Monsters");
    CHECK(MonstersPanel::kEntry.title == "Monstros");
    CHECK(MonstersPanel::kEntry.side == nexum::authoring::PanelSide::Left);
    FiguresFixture fixture(repository_characters::RepositoryData());
    const CharactersData& data = *fixture.data;
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "20 monstros"));
    // The examples of the table of section 8.2 of the spec of the animations of the knowledge center.
    CHECK(Shows(shown, "Nº 3, Spider: Lorencia, nível 2"));
    CHECK(Shows(shown, "Nº 14, Skeleton: Lorencia, nível 19"));
    CHECK(Shows(shown, "Nº 33, Elite Goblin: Noria, nível 8"));
    CHECK(Shows(shown, "Nº 25, Ice Queen: Devias, nível 52"));
    // Each monster of the file, in its order.
    std::vector<std::string> lines;
    for (std::size_t monster = 0; monster < data.monsters.size(); ++monster) {
        const auto& read = data.monsters[monster];
        lines.push_back("Nº " + std::to_string(read.number) + ", " + read.name + ": " + read.map +
                        ", nível " + std::to_string(read.level));
        CHECK(fixture.monsters->LineMiddle(monster).has_value());
    }
    REQUIRE(lines.size() == 20);
    CheckInOrder(shown, lines);
    CHECK_FALSE(fixture.monsters->Marked().has_value());
    CHECK_FALSE(fixture.monsters->LineMiddle(20).has_value());
}

TEST_CASE("[0006-CA-08] a click on a form opens its character, and a click on a monster opens it in place of "
          "the figure before") {
    FiguresFixture fixture(TestData());
    mu::viewer::ModelViewer& viewer = fixture.Viewer();
    const std::vector<std::string> plainModels{"models/test/skeleton.nxmodel", "models/test/boots.nxmodel",
                                               "models/test/gloves.nxmodel",   "models/test/pants.nxmodel",
                                               "models/test/armor.nxmodel",    "models/test/head.nxmodel"};

    fixture.ClickLine(fixture.characters->LineMiddle(kPlain));
    CHECK(viewer.Kind() == FigureKind::Character);
    CHECK(viewer.ModelName() == "Test Plain");
    REQUIRE(viewer.ModelShown());
    CHECK(NamesOf(viewer.FigureModels()) == plainModels);
    // The meshes of the 5 parts, with the hair of the head.
    CHECK(fixture.setup->meshes.Count() == 6);
    CHECK(fixture.characters->Marked() == kPlain);
    CHECK_FALSE(fixture.monsters->Marked().has_value());

    // The character shown is not opened again.
    fixture.ClickLine(fixture.characters->LineMiddle(kPlain));
    CHECK(fixture.LinesOfLog(
              "loading the model test/skeleton, with its textures looked for in textures/player") == 1);
    CHECK(viewer.ModelShown());

    // A monster takes the place of the character: the models of the character went back to the loader.
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kBeast));
    CHECK(viewer.Kind() == FigureKind::Monster);
    CHECK(viewer.ModelName() == "Test Beast");
    REQUIRE(viewer.ModelShown());
    CHECK(NamesOf(viewer.FigureModels()) == std::vector<std::string>{"models/test/beast.nxmodel"});
    CHECK(fixture.setup->meshes.Count() == 3);
    CHECK(fixture.monsters->Marked() == viewer_test_cache::kBeast);
    CHECK_FALSE(fixture.characters->Marked().has_value());

    // The monster with the body of a character, and then another class.
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kBones));
    REQUIRE(viewer.ModelShown());
    CHECK(NamesOf(viewer.FigureModels()) ==
          std::vector<std::string>{"models/test/skeleton.nxmodel", "models/test/bones.nxmodel"});
    CHECK(fixture.monsters->Marked() == viewer_test_cache::kBones);
    fixture.ClickLine(fixture.characters->LineMiddle(kPulse));
    CHECK(viewer.ModelName() == "Test Pulse");
    REQUIRE(viewer.ModelShown());
    CHECK(NamesOf(viewer.FigureModels()) == plainModels);
    CHECK(fixture.characters->Marked() == kPulse);
    CHECK_FALSE(fixture.monsters->Marked().has_value());

    // A loose model takes the place of the character, and the panels mark nothing.
    REQUIRE(viewer.Open(viewer_test_cache::kModelName).has_value());
    fixture.WaitForTheLoading();
    CHECK_FALSE(fixture.characters->Marked().has_value());
    CHECK_FALSE(fixture.monsters->Marked().has_value());
}

TEST_CASE("[0006-CA-08] each panel shows the source of the figure it opened") {
    CharactersData data = viewer_test_cache::TestCharactersData();
    data.classes[kPulse.characterClass].source = "own notes, the class of the hair";
    data.monsters[viewer_test_cache::kEliteBeast].source = "own notes, the elite beast";
    FiguresFixture fixture(std::move(data));
    std::string shown = fixture.ShownText();
    CHECK_FALSE(Shows(shown, "Fonte:"));

    fixture.characters->Choose(kPulse);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the character:\n", shown);
    CHECK(Shows(shown, "Fonte: own notes, the class of the hair"));
    CHECK(TimesShown(shown, "Fonte:") == 1);

    fixture.monsters->Choose(viewer_test_cache::kEliteBeast);
    shown = fixture.ShownText();
    INFO("what ImGui shows with the monster:\n", shown);
    CHECK(Shows(shown, "Fonte: own notes, the elite beast"));
    CHECK_FALSE(Shows(shown, "the class of the hair"));
}

TEST_CASE("[0006-CA-08] a part missing from the cache, a part refused and a monster model missing from the "
          "cache are in their panel with the reason, and the loose models still open") {
    FiguresFixture fixture(TestData());
    mu::viewer::ModelViewer& viewer = fixture.Viewer();

    fixture.ClickLine(fixture.characters->LineMiddle(kStray));
    CHECK_FALSE(viewer.ModelShown());
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the part refused:\n", shown);
    CHECK(Shows(shown,
                "O personagem Test Stray não abriu: the part test/strayhead does not fit the skeleton: "
                "vertex 0 of mesh 0 has its position on bone 4 (\"tail\"), but the skeleton has 4 bones"));
    CHECK(TimesShown(shown, "não abriu") == 1);
    CHECK(fixture.characters->Marked() == kStray);

    fixture.ClickLine(fixture.characters->LineMiddle(kBare));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the part missing:\n", shown);
    CHECK(Shows(shown,
                "O personagem Test Bare não abriu: could not read the model models/test/nopants.nxmodel: "
                "the file models/test/nopants.nxmodel does not exist"));
    CHECK(TimesShown(shown, "não abriu") == 1);

    // The failure of a monster is in the panel Monsters, and no longer in the panel Characters.
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kLostBeast));
    shown = fixture.ShownText();
    INFO("what ImGui shows with the monster model missing:\n", shown);
    CHECK(Shows(shown,
                "O monstro Test Lost Beast não abriu: could not read the model models/test/nobeast.nxmodel: "
                "the file models/test/nobeast.nxmodel does not exist"));
    CHECK_FALSE(Shows(shown, "O personagem"));
    CHECK(fixture.monsters->Marked() == viewer_test_cache::kLostBeast);
    CHECK_FALSE(fixture.characters->Marked().has_value());

    // The monster that could not be opened is opened again when it is chosen again.
    fixture.ClickLine(fixture.monsters->LineMiddle(viewer_test_cache::kLostBeast));
    CHECK(fixture.LinesOfLog(
              "loading the model test/nobeast, with its textures looked for in textures/monster") == 2);

    // A loose model still opens, and the panels no longer say a failure.
    REQUIRE(viewer.Open(viewer_test_cache::kModelName).has_value());
    fixture.WaitForTheLoading();
    CHECK(viewer.ModelShown());
    shown = fixture.ShownText();
    CHECK_FALSE(Shows(shown, "não abriu"));
}

TEST_CASE(
    "[0006-CA-08] a data file that is not valid is in both panels with the reason, and the loose models "
    "still open") {
    // The data file of the repository cut right after the start of the list of the monsters, read as the
    // viewer reads it from the folder data.
    std::string text = repository_characters::FileText(NEXUM_CHARACTERS_FILE);
    const std::string_view list = R"("monsters": [)";
    REQUIRE(text.find(list) != std::string::npos);
    text.resize(text.find(list) + list.size());
    std::vector<std::byte> bytes(text.size());
    std::ranges::transform(text, bytes.begin(), [](char unit) { return static_cast<std::byte>(unit); });
    nexum::assets::Vfs folder;
    REQUIRE(
        folder
            .Mount(std::make_unique<viewer_setup::MemorySource>(
                       std::vector<CacheFile>{CacheFile{.name = std::string(mu::viewer::kCharactersFileName),
                                                        .bytes = std::move(bytes)}},
                       std::chrono::milliseconds{0}),
                   0)
            .has_value());
    core::Result<CharactersData> read = mu::viewer::ReadCharactersFile(folder);
    REQUIRE_FALSE(read.has_value());
    const std::string reason = read.error().message;
    CHECK(reason.starts_with(
        "the file characters.json is not valid: the text ends in the middle of the value"));

    FiguresFixture fixture(std::move(read));
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(TimesShown(shown, "Sem os dados dos personagens e dos monstros: " + reason) == 2);
    CHECK_FALSE(fixture.characters->LineMiddle(kPlain).has_value());
    CHECK_FALSE(fixture.monsters->LineMiddle(0).has_value());

    // Nothing to choose, and the viewer still opens a loose model.
    fixture.characters->Choose(kPlain);
    fixture.monsters->Choose(0);
    CHECK(fixture.Viewer().ModelName().empty());
    REQUIRE(fixture.Viewer().Open(viewer_test_cache::kModelName).has_value());
    fixture.WaitForTheLoading();
    CHECK(fixture.Viewer().ModelShown());
}

TEST_CASE("[0006-CA-08] without a cache, both panels say that no cache is open, and open nothing") {
    FiguresFixture fixture(TestData(), FiguresCache::None);
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Nenhum cache aberto: os personagens vêm do cache."));
    CHECK(Shows(shown, "Nenhum cache aberto: os monstros vêm do cache."));
    CHECK_FALSE(Shows(shown, "Test Plain"));
    CHECK_FALSE(Shows(shown, "Test Beast"));
    fixture.characters->Choose(kPlain);
    fixture.monsters->Choose(viewer_test_cache::kBeast);
    CHECK(fixture.Viewer().ModelName().empty());
    CHECK_FALSE(fixture.Viewer().Loading());
}
