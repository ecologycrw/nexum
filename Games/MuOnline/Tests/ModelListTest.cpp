// The list of the models of the cache and the panel Models of slice 5 (CA-11): the index of the cache of the
// tests of the viewer (ViewerTestCache.hpp), read on a worker, in order and with the names that --model
// takes; the search, without telling the capital letters apart; a model chosen in the list, opened in the
// viewer and chosen for the Inspector; a model that cannot be opened, in the panel (the decision of the owner
// in T19); the index that is missing and the one that was cut, in the panel; and only the lines in sight
// drawn. Since slice 6 (CA-08), the panel marks and says the failure only of a loose model, and not of a
// character or a monster, which have their own panels. Since slice 7 (CA-04), the list leaves out the checked
// entries and the height fields of the index, since slice 8 (CA-06), the cell fields, and since slice 10
// (ADR 0058), the tile fields. The viewer, its list and the shell are those of ViewerShell.hpp, which reads
// what the panel shows.
#include <doctest/doctest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "GatedSource.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace assets = nexum::assets;
namespace authoring = nexum::authoring;
using mu::viewer::ModelList;
using mu::viewer::ModelListState;
using mu::viewer::ModelsPanel;
using nexum::debug::LogLevel;
using nexum::test_support::MemoryLogSink;
using viewer_setup::kPatience;
using viewer_setup::MemorySource;
using viewer_shell::Shows;
using viewer_test_cache::CacheFile;

constexpr nexum::platform::PixelSize kShellTarget{.width = 640, .height = 480};

// The files of the cache of the tests of the viewer.
[[nodiscard]] std::vector<CacheFile> TestCacheFiles() {
    auto files = viewer_test_cache::CacheFiles();
    REQUIRE_MESSAGE(files.has_value(), (files ? "" : files.error().message));
    return std::move(*files);
}

[[nodiscard]] std::vector<CacheFile> Without(std::vector<CacheFile> files, std::string_view name) {
    std::erase_if(files, [name](const CacheFile& file) { return file.name == name; });
    return files;
}

[[nodiscard]] CacheFile& FileOf(std::vector<CacheFile>& files, std::string_view name) {
    for (CacheFile& file : files) {
        if (file.name == name) {
            return file;
        }
    }
    FAIL("the cache has no file ", name);
    return files.front();
}

[[nodiscard]] bool HasLine(const MemoryLogSink& sink, LogLevel level, std::string_view text) {
    for (const auto& entry : sink.Entries()) {
        if (entry.level == level && entry.message == text) {
            return true;
        }
    }
    return false;
}

// The jobs completed until the list is there, without waiting for a worker in between.
void WaitForTheList(const ModelList& list, nexum::jobs::JobSystem& workers) {
    const nexum::time::MonotonicClock clock;
    while (list.State() == ModelListState::Reading && clock.Elapsed() < kPatience) {
        workers.Poll();
        if (list.State() == ModelListState::Reading) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    REQUIRE(list.State() != ModelListState::Reading);
}

// Whether the list of a fixture reads the cache of the viewer, or has no cache.
enum class ListCache : std::uint8_t { Open, None };

// A viewer of the tests with a list of its cache, or a list without a cache, and a shell with the kind of a
// model and the panel Models.
struct PanelFixture : viewer_shell::ViewerShell {
    std::optional<authoring::SelectionKind> modelKind;
    ModelsPanel* panel = nullptr;

    explicit PanelFixture(std::vector<CacheFile> files, ListCache cache = ListCache::Open)
        : ViewerShell(std::move(files), kShellTarget) {
        if (cache == ListCache::None) {
            // In place of the list of the cache, which may go before its job ends.
            list = std::make_unique<ModelList>(*setup->workers, nullptr, setup->log);
        }
        auto kind = shell.AddSelectionKind(mu::viewer::kModelKindTitle, nullptr);
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        modelKind = *kind;
        auto made = std::make_unique<ModelsPanel>(*list, *setup->viewer, shell.Choice(), *kind);
        panel = made.get();
        const auto added = shell.AddPanel(ModelsPanel::kEntry, std::move(made));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }
};

// An index of `count` models, many/000 and on, whose sources are in the opposite order of their names.
[[nodiscard]] CacheFile ManyModelsIndex(std::size_t count) {
    assets::CacheIndex index;
    index.conversionVersion = 1;
    for (std::size_t source = 0; source < count; ++source) {
        std::string number = std::to_string(count - 1 - source);
        number.insert(0, 3 - number.size(), '0');
        std::string sourceName = std::to_string(source);
        sourceName.insert(0, 3 - sourceName.size(), '0');
        index.entries.push_back(viewer_test_cache::ConvertedEntry("sources/" + sourceName,
                                                                  assets::CacheResultKind::Model,
                                                                  "models/many/" + number + ".nxmodel", 100));
    }
    auto bytes = assets::WriteCacheIndex(index);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    return CacheFile{.name = std::string(assets::kCacheIndexName), .bytes = std::move(*bytes)};
}

// The list of a cache with this index has only the model test/model, and gives no warning of the others.
void CheckOnlyTheTestModelIsListed(const assets::CacheIndex& index) {
    MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    auto bytes = assets::WriteCacheIndex(index);
    REQUIRE_MESSAGE(bytes.has_value(), (bytes ? "" : bytes.error().message));
    assets::Vfs vfs;
    REQUIRE(vfs.Mount(std::make_unique<MemorySource>(
                          std::vector<CacheFile>{CacheFile{.name = std::string(assets::kCacheIndexName),
                                                           .bytes = std::move(*bytes)}},
                          std::chrono::milliseconds{0}),
                      0)
                .has_value());
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));

    const ModelList list(**workers, &vfs, log);
    WaitForTheList(list, **workers);
    REQUIRE(list.State() == ModelListState::Listed);
    CHECK(std::vector<std::string>(list.Names().begin(), list.Names().end()) ==
          std::vector<std::string>{"test/model"});
    CHECK(HasLine(sink, LogLevel::Info, "the list of models has 1 model, read from cache.nxindex"));
    // The other entries are not models that the list leaves out: they are not models at all.
    for (const auto& entry : sink.Entries()) {
        CHECK_MESSAGE(entry.level != LogLevel::Warning, entry.message);
    }
}

} // namespace

TEST_CASE("[0005-CA-11] the list has the models of the index of the cache, read on a worker, in order and "
          "with the names that --model takes") {
    MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    gated_source::Gate gate;
    assets::Vfs vfs;
    REQUIRE(vfs.Mount(std::make_unique<gated_source::GatedSource>(TestCacheFiles(), assets::kCacheIndexName,
                                                                  gate),
                      0)
                .has_value());
    assets::Vfs many;
    REQUIRE(many.Mount(std::make_unique<MemorySource>(std::vector<CacheFile>{ManyModelsIndex(1000)},
                                                      std::chrono::milliseconds{0}),
                       0)
                .has_value());
    // The workers stop before the sources they read go.
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));

    {
        const ModelList list(**workers, &vfs, log);
        // The worker waits at the gate, and the main thread does not wait for it.
        for (int frame = 0; frame < 5; ++frame) {
            (*workers)->Poll();
            CHECK(list.State() == ModelListState::Reading);
            CHECK(list.Names().empty());
        }
        gate.open = true;
        WaitForTheList(list, **workers);

        REQUIRE(list.State() == ModelListState::Listed);
        CHECK(list.Refusal().empty());
        // The converted entries whose result is a model, with their names in the order of their bytes: not
        // the source that failed, nor the texture, nor the path that gives no name.
        const std::vector<std::string> expected{"test/broken", "test/model"};
        CHECK(std::vector<std::string>(list.Names().begin(), list.Names().end()) == expected);
        // Each name gives back the path of the index, as --model takes it.
        CHECK(mu::assets::ModelPathOfName(list.Names()[0], "--model").value() ==
              viewer_test_cache::kBrokenPath);
        CHECK(mu::assets::ModelPathOfName(list.Names()[1], "--model").value() ==
              viewer_test_cache::kModelPath);
        CHECK(HasLine(sink, LogLevel::Info, "the list of models has 2 models, read from cache.nxindex"));
        CHECK(HasLine(
            sink, LogLevel::Warning,
            "the list of models leaves out 1 model of cache.nxindex, because --model takes no name for "
            "its path: models/test/.nxmodel"));
    }

    // The order is the one of the names, not the one of the sources of the index.
    const ModelList list(**workers, &many, log);
    WaitForTheList(list, **workers);
    REQUIRE(list.Names().size() == 1000);
    CHECK(list.Names().front() == "many/000");
    CHECK(list.Names()[1] == "many/001");
    CHECK(list.Names().back() == "many/999");
    CHECK(HasLine(sink, LogLevel::Info, "the list of models has 1000 models, read from cache.nxindex"));
}

TEST_CASE("[0005-CA-11] the search of the panel filters the list without telling the capital letters apart") {
    PanelFixture fixture(TestCacheFiles());
    // Before the list is there, the panel shows nothing.
    CHECK(fixture.panel->Shown().empty());
    fixture.WaitForTheList();

    CHECK(fixture.panel->SearchText().empty());
    CHECK(fixture.panel->Shown().size() == 2);
    const auto shownFor = [&fixture](std::string_view part) {
        fixture.panel->Search(part);
        CHECK(fixture.panel->SearchText() == part);
        return std::vector<std::size_t>(fixture.panel->Shown().begin(), fixture.panel->Shown().end());
    };
    CHECK(shownFor("MODEL") == std::vector<std::size_t>{1});
    CHECK(shownFor("Test/B") == std::vector<std::size_t>{0});
    CHECK(shownFor("e") == std::vector<std::size_t>{0, 1});
    CHECK(shownFor("x").empty());
    CHECK(shownFor("").size() == 2);

    fixture.panel->Search("BROK");
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "1 de 2 modelos"));
    CHECK(Shows(shown, "test/broken"));
    CHECK_FALSE(Shows(shown, "test/model"));

    // A long part is cut at the room of the search, between two characters: the "ã" of 2 bytes does not fit.
    fixture.panel->Search(std::string(ModelsPanel::kSearchRoom - 2, 'a') + "\xC3\xA3");
    CHECK(fixture.panel->SearchText() == std::string(ModelsPanel::kSearchRoom - 2, 'a'));
    fixture.panel->Search(std::string(ModelsPanel::kSearchRoom + 10, 'b'));
    CHECK(fixture.panel->SearchText() == std::string(ModelsPanel::kSearchRoom - 1, 'b'));
    CHECK(fixture.panel->Shown().empty());
}

TEST_CASE("[0005-CA-11] a model chosen in the list opens in place of the one before and is chosen for the "
          "Inspector") {
    PanelFixture fixture(TestCacheFiles());
    fixture.WaitForTheList();
    mu::viewer::ModelViewer& viewer = *fixture.setup->viewer;
    CHECK_FALSE(fixture.panel->Marked().has_value());
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());

    fixture.panel->Choose(1);
    CHECK(viewer.ModelName() == "test/model");
    CHECK(viewer.Loading());
    CHECK(fixture.panel->Marked() == std::optional<std::size_t>{1});
    REQUIRE(fixture.shell.Choice().Current().has_value());
    CHECK(fixture.shell.Choice().Current()->kind == *fixture.modelKind);
    CHECK(fixture.shell.Choice().Current()->value == 1);
    fixture.WaitForTheLoading();
    REQUIRE(viewer.ModelShown());
    // The square, the triangle whose texture is missing and the one whose texture would leave its folder.
    CHECK(viewer.Scene().Draws().size() == 3);
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    // The kind of this test has no inspector (the inspector of the model has its own tests, in
    // ViewerInspectorsTest.cpp): the Inspector says that a model is chosen.
    CHECK(Shows(shown, "Sem inspetor para \"Modelo\"."));

    // The model shown is chosen again without being opened again.
    fixture.panel->Choose(1);
    CHECK(fixture.LinesOfLog("loading the model test/model, with its textures looked for in textures/test") ==
          1);
    CHECK(viewer.ModelShown());

    // Another model of the list takes its place, and the choice.
    fixture.panel->Choose(0);
    CHECK(viewer.ModelName() == "test/broken");
    CHECK_FALSE(viewer.ModelShown());
    CHECK(fixture.setup->meshes.Count() == 0);
    CHECK(fixture.panel->Marked() == std::optional<std::size_t>{0});
    CHECK(fixture.shell.Choice().Current()->value == 0);

    // A place the list does not have changes nothing.
    fixture.panel->Choose(2);
    CHECK(viewer.ModelName() == "test/broken");
    CHECK(fixture.shell.Choice().Current()->value == 0);
}

TEST_CASE("[0005-CA-11] a model of the list that cannot be opened is in the panel with the reason, and the "
          "viewer goes on") {
    PanelFixture fixture(TestCacheFiles());
    fixture.WaitForTheList();
    mu::viewer::ModelViewer& viewer = *fixture.setup->viewer;
    std::vector<CacheFile> files = TestCacheFiles();
    const std::string reason =
        "the model models/test/broken.nxmodel is not valid: " +
        assets::ParseModel(FileOf(files, viewer_test_cache::kBrokenPath).bytes).error().message;

    fixture.panel->Choose(0);
    fixture.WaitForTheLoading();
    CHECK_FALSE(viewer.ModelShown());
    REQUIRE(viewer.Failure().has_value());
    CHECK(viewer.Failure()->reason == reason);
    CHECK(fixture.panel->Marked() == std::optional<std::size_t>{0});
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "O modelo test/broken não abriu: " + reason));
    CHECK(Shows(shown, "2 de 2 modelos"));

    // The model that could not be opened is opened again when it is chosen again.
    fixture.panel->Choose(0);
    CHECK(fixture.LinesOfLog(
              "loading the model test/broken, with its textures looked for in textures/test") == 2);
    fixture.WaitForTheLoading();

    // Another model opens, and the panel no longer says the failure.
    fixture.panel->Choose(1);
    fixture.WaitForTheLoading();
    CHECK(viewer.ModelShown());
    CHECK_FALSE(viewer.Failure().has_value());
    shown = fixture.ShownText();
    CHECK_FALSE(Shows(shown, "abriu"));
}

TEST_CASE("[0005-CA-11] a cache without its index has no list, and the panel says why") {
    PanelFixture fixture(Without(TestCacheFiles(), assets::kCacheIndexName));
    fixture.WaitForTheList();
    const std::string reason = "could not read cache.nxindex: the file cache.nxindex does not exist";
    CHECK(fixture.list->State() == ModelListState::Refused);
    CHECK(fixture.list->Refusal() == reason);
    CHECK(fixture.list->Names().empty());
    CHECK(HasLine(fixture.setup->sink, LogLevel::Warning, "the list of models is empty: " + reason));
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Sem a lista dos modelos: " + reason));
    CHECK(fixture.panel->Shown().empty());

    // Nothing to choose in the list, and the viewer still opens a model by its name.
    fixture.panel->Choose(0);
    CHECK(fixture.setup->viewer->ModelName().empty());
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());
    REQUIRE(fixture.setup->viewer->Open("test/model").has_value());
    fixture.WaitForTheLoading();
    CHECK(fixture.setup->viewer->ModelShown());
}

TEST_CASE("[0005-CA-11] an index that was cut has no list, and the panel says why") {
    std::vector<CacheFile> files = TestCacheFiles();
    std::vector<std::byte>& index = FileOf(files, assets::kCacheIndexName).bytes;
    index.resize(index.size() / 2);
    const auto parsed = assets::ParseCacheIndex(index);
    REQUIRE_FALSE(parsed.has_value());
    const std::string reason = "cache.nxindex is not valid: " + parsed.error().message;

    PanelFixture fixture(std::move(files));
    fixture.WaitForTheList();
    CHECK(fixture.list->State() == ModelListState::Refused);
    CHECK(fixture.list->Refusal() == reason);
    CHECK(fixture.list->Names().empty());
    CHECK(HasLine(fixture.setup->sink, LogLevel::Warning, "the list of models is empty: " + reason));
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Sem a lista dos modelos: " + reason));
}

TEST_CASE("[0005-CA-11] the panel draws only the lines of the list in sight") {
    PanelFixture fixture(std::vector<CacheFile>{ManyModelsIndex(1000)});
    fixture.WaitForTheList();
    REQUIRE(fixture.list->Names().size() == 1000);

    // A frame without the log of ImGui, which would draw every line to write them.
    fixture.Frame();
    const std::size_t inSight = fixture.panel->LinesDrawn();
    INFO("lines drawn: ", inSight);
    CHECK(inSight > 5);
    CHECK(inSight < 60);

    const std::string shown = fixture.ShownText();
    CHECK(Shows(shown, "1000 de 1000 modelos"));
    CHECK(Shows(shown, "many/000"));

    // The search leaves 19 models: 099, 199 and on, and 990 to 999; and then one.
    fixture.panel->Search("99");
    CHECK(fixture.panel->Shown().size() == 19);
    fixture.panel->Search("999");
    fixture.Frame();
    REQUIRE(fixture.panel->Shown().size() == 1);
    CHECK(fixture.panel->LinesDrawn() == 1);
}

TEST_CASE("[0005-CA-15] without a cache, the list has no model, and the panel says that no cache is open") {
    PanelFixture fixture(TestCacheFiles(), ListCache::None);
    CHECK(fixture.list->State() == ModelListState::NoCache);
    CHECK(fixture.list->Names().empty());
    CHECK(fixture.list->Refusal().empty());
    CHECK(HasLine(fixture.setup->sink, LogLevel::Info, "the list of models is empty: no cache is open"));
    fixture.Frames(viewer_shell::kSettledFrames);
    CHECK(fixture.list->State() == ModelListState::NoCache);
    const std::string shown = fixture.ShownText();
    INFO("what ImGui shows:\n", shown);
    CHECK(Shows(shown, "Nenhum cache aberto: a lista dos modelos vem do cache."));
    CHECK_FALSE(Shows(shown, "Sem a lista dos modelos"));
    CHECK_FALSE(Shows(shown, "Lendo"));
    CHECK(fixture.panel->Shown().empty());

    // Nothing to choose in the list.
    fixture.panel->Choose(0);
    CHECK(fixture.setup->viewer->ModelName().empty());
    CHECK_FALSE(fixture.shell.Choice().Current().has_value());
}

TEST_CASE("[0006-CA-08] the panel Models neither marks nor says the failure of a character or of a monster, "
          "even one with the name of a model of the list") {
    PanelFixture fixture(TestCacheFiles());
    fixture.WaitForTheList();
    mu::viewer::ModelViewer& viewer = *fixture.setup->viewer;
    mu::characters::CharactersData data = viewer_test_cache::TestCharactersData();
    // A monster with the name of the model test/model, and one whose monster model the cache does not have,
    // with the name of the model test/broken.
    data.monsters[viewer_test_cache::kBeast].name = "test/model";
    data.monsters[viewer_test_cache::kLostBeast].name = "test/broken";

    REQUIRE(viewer.OpenMonster(data, viewer_test_cache::kLostBeast).has_value());
    fixture.WaitForTheLoading();
    REQUIRE(viewer.Failure().has_value());
    CHECK_FALSE(fixture.panel->Marked().has_value());
    std::string shown = fixture.ShownText();
    INFO("what ImGui shows with the monster that failed:\n", shown);
    CHECK_FALSE(Shows(shown, "não abriu"));

    REQUIRE(viewer.OpenMonster(data, viewer_test_cache::kBeast).has_value());
    fixture.WaitForTheLoading();
    REQUIRE(viewer.ModelShown());
    CHECK_FALSE(fixture.panel->Marked().has_value());
    // The model test/model of the list is opened in place of the monster, and not taken for it.
    fixture.panel->Choose(1);
    CHECK(viewer.Kind() == mu::viewer::FigureKind::Model);
    CHECK(viewer.Loading());
    fixture.WaitForTheLoading();
    CHECK(fixture.panel->Marked() == std::optional<std::size_t>{1});
    CHECK(viewer.FigureModels().size() == 1);
    CHECK(viewer.FigureModels().front().name == viewer_test_cache::kModelPath);
}

TEST_CASE("[0007-CA-04] the list leaves out the checked entries and the height fields, without a warning") {
    assets::CacheIndex index;
    index.conversionVersion = 2;
    assets::CacheEntry sound =
        viewer_test_cache::IndexEntry("sources/test/sound", assets::CacheOutcome::Checked);
    sound.counts = {assets::CacheCount{.name = "channels", .value = 2}};
    assets::CacheEntry table =
        viewer_test_cache::IndexEntry("sources/test/table", assets::CacheOutcome::Checked);
    table.messages = {"the size differs from the profile"};
    index.entries = {viewer_test_cache::ConvertedEntry("sources/test/heights",
                                                       assets::CacheResultKind::HeightField,
                                                       "heights/test/heights.nxheight", 262'196),
                     viewer_test_cache::ConvertedEntry("sources/test/model", assets::CacheResultKind::Model,
                                                       viewer_test_cache::kModelPath, 100),
                     std::move(sound), std::move(table)};
    CheckOnlyTheTestModelIsListed(index);
}

TEST_CASE("[0008-CA-06] the list leaves out the cell fields, without a warning") {
    assets::CacheIndex index;
    index.conversionVersion = 2;
    // The second cell field has the path of a model: the kind of the result decides, and not its path.
    index.entries = {
        viewer_test_cache::ConvertedEntry("sources/test/cells", assets::CacheResultKind::CellField,
                                          "attributes/test/cells.nxcells", 65'588),
        viewer_test_cache::ConvertedEntry("sources/test/cells named as a model",
                                          assets::CacheResultKind::CellField, "models/test/cells.nxmodel",
                                          58),
        viewer_test_cache::ConvertedEntry("sources/test/heights", assets::CacheResultKind::HeightField,
                                          "heights/test/heights.nxheight", 262'196),
        viewer_test_cache::ConvertedEntry("sources/test/model", assets::CacheResultKind::Model,
                                          viewer_test_cache::kModelPath, 100)};
    CheckOnlyTheTestModelIsListed(index);
}

// ADR 0058 asks for it: who reads the index covers the result of slice 10.
TEST_CASE("the list leaves out the tile fields, without a warning") {
    assets::CacheIndex index;
    index.conversionVersion = 3;
    // The second tile field has the path of a model: the kind of the result decides, and not its path.
    index.entries = {viewer_test_cache::ConvertedEntry("sources/test/ground",
                                                       assets::CacheResultKind::TileField,
                                                       "ground/world1.nxtiles", 196'660),
                     viewer_test_cache::ConvertedEntry("sources/test/ground named as a model",
                                                       assets::CacheResultKind::TileField,
                                                       "models/test/ground.nxmodel", 70),
                     viewer_test_cache::ConvertedEntry("sources/test/model", assets::CacheResultKind::Model,
                                                       viewer_test_cache::kModelPath, 100)};
    CheckOnlyTheTestModelIsListed(index);
}
