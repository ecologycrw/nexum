// The list of the models of the cache and the panel Models of slice 5 (CA-11): the index of the cache of the
// tests of the viewer (ViewerTestCache.hpp), read on a worker, in order and with the names that --model
// takes; the search, without telling the capital letters apart; a model chosen in the list, opened in the
// viewer and chosen for the Inspector; a model that cannot be opened, in the panel (the decision of the owner
// in T19); the index that is missing and the one that was cut, in the panel; and only the lines in sight
// drawn. The tests read what the panel shows through the log of ImGui to the clipboard, which each test keeps
// instead of the clipboard of the system, as the tests of the Inspector do
// (Engine/Authoring/Tests/InspectorTest.cpp).
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Viewer/ModelList.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ModelsPanel.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ViewerSetup.hpp"
#include "ViewerTestCache.hpp"

namespace {

namespace assets = nexum::assets;
namespace authoring = nexum::authoring;
using mu::viewer::ModelList;
using mu::viewer::ModelListState;
using mu::viewer::ModelsPanel;
using nexum::debug::LogLevel;
using nexum::test_support::MemoryLogSink;
using nexum::time::Seconds;
using viewer_setup::kNoTime;
using viewer_setup::kPatience;
using viewer_setup::MemorySource;
using viewer_test_cache::CacheFile;

using Setup = viewer_setup::Setup<MemoryLogSink>;

constexpr nexum::platform::PixelSize kShellTarget{.width = 640, .height = 480};
constexpr Seconds kShellFrame{1.0 / 60.0};
// The background of the shell takes the place under the menu from the second frame on.
constexpr int kSettledFrames = 3;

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

[[nodiscard]] bool Shows(std::string_view shown, std::string_view text) {
    return shown.find(text) != std::string_view::npos;
}

// A source of the test whose reading waits until the test opens it, so a reading that does not wait for the
// worker shows.
class GateSource final : public assets::VfsSource {
public:
    GateSource(std::vector<CacheFile> files, const std::atomic<bool>& open)
        : m_files(std::move(files)), m_open(&open) {
        for (const CacheFile& file : m_files) {
            m_names.push_back(file.name);
        }
    }

    [[nodiscard]] std::span<const std::string> Files() const override { return m_names; }

    [[nodiscard]] nexum::core::Result<std::vector<std::byte>> Read(std::size_t index,
                                                                   std::size_t limit) const override {
        const nexum::time::MonotonicClock clock;
        while (!m_open->load() && clock.Elapsed() < kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        const CacheFile& file = m_files.at(index);
        if (file.bytes.size() > limit) {
            return nexum::core::MakeError("the test file is larger than the limit");
        }
        return file.bytes;
    }

private:
    std::vector<CacheFile> m_files;
    std::vector<std::string> m_names;
    const std::atomic<bool>* m_open;
};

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

// A viewer of the tests with a list of its cache, and a shell with the kind of a model and the panel Models.
struct PanelFixture {
    std::unique_ptr<Setup> setup;
    std::unique_ptr<ModelList> list;
    authoring::ToolShell shell;
    std::optional<authoring::SelectionKind> modelKind;
    ModelsPanel* panel = nullptr;

    explicit PanelFixture(std::vector<CacheFile> files)
        : setup(viewer_setup::MakeSetupOf<MemoryLogSink>(std::move(files), std::chrono::milliseconds{0}, {})),
          list(std::make_unique<ModelList>(*setup->workers, setup->vfs, setup->log)), shell(setup->log) {
        auto kind = shell.AddSelectionKind(mu::viewer::kModelKindTitle, nullptr);
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        modelKind = *kind;
        auto made = std::make_unique<ModelsPanel>(*list, *setup->viewer, shell.Choice(), *kind);
        panel = made.get();
        const auto added = shell.AddPanel(ModelsPanel::kEntry, std::move(made));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
    }

    PanelFixture(const PanelFixture&) = delete;
    PanelFixture& operator=(const PanelFixture&) = delete;
    PanelFixture(PanelFixture&&) = delete;
    PanelFixture& operator=(PanelFixture&&) = delete;
    // The shell and its panel go before the viewer and the list that the panel points to.
    ~PanelFixture() = default;

    // A frame of the viewer, which completes the jobs that ended, and then a frame of the shell with its
    // tools.
    void Frame() {
        viewer_setup::RunFrame(*setup, kNoTime);
        shell.BeginFrame(kShellTarget, kShellFrame);
        shell.DrawTools();
        shell.EndFrame();
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            Frame();
        }
    }

    // Frames until the list is there, and the shell settled.
    void WaitForTheList() {
        const nexum::time::MonotonicClock clock;
        while (list->State() == ModelListState::Reading && clock.Elapsed() < kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(list->State() != ModelListState::Reading);
        Frames(kSettledFrames);
    }

    // Frames until no model loads or waits.
    void WaitForTheLoading() {
        const nexum::time::MonotonicClock clock;
        while (setup->viewer->Loading() && clock.Elapsed() < kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE_FALSE(setup->viewer->Loading());
    }

    // The text that ImGui shows in one frame of the tools, through its log to the clipboard. The test keeps
    // the text in the place of the clipboard of the system, and gives the clipboard back at the end of the
    // frame.
    [[nodiscard]] std::string ShownText() {
        std::string shown;
        viewer_setup::RunFrame(*setup, kNoTime);
        shell.BeginFrame(kShellTarget, kShellFrame);
        ImGuiPlatformIO& platform = ImGui::GetPlatformIO();
        const auto systemClipboard = platform.Platform_SetClipboardTextFn;
        void* const systemClipboardData = platform.Platform_ClipboardUserData;
        platform.Platform_ClipboardUserData = &shown;
        platform.Platform_SetClipboardTextFn = [](ImGuiContext* /*context*/, const char* text) {
            *static_cast<std::string*>(ImGui::GetPlatformIO().Platform_ClipboardUserData) = text;
        };
        ImGui::LogToClipboard();
        shell.DrawTools();
        ImGui::LogFinish();
        platform.Platform_SetClipboardTextFn = systemClipboard;
        platform.Platform_ClipboardUserData = systemClipboardData;
        shell.EndFrame();
        return shown;
    }

    [[nodiscard]] std::size_t LinesOfLog(std::string_view text) const {
        std::size_t count = 0;
        for (const auto& entry : setup->sink.Entries()) {
            if (entry.message == text) {
                ++count;
            }
        }
        return count;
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

} // namespace

TEST_CASE("[0005-CA-11] the list has the models of the index of the cache, read on a worker, in order and "
          "with the names that --model takes") {
    MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    std::atomic<bool> open{false};
    assets::Vfs vfs;
    REQUIRE(vfs.Mount(std::make_unique<GateSource>(TestCacheFiles(), open), 0).has_value());
    assets::Vfs many;
    REQUIRE(many.Mount(std::make_unique<MemorySource>(std::vector<CacheFile>{ManyModelsIndex(1000)},
                                                      std::chrono::milliseconds{0}),
                       0)
                .has_value());
    // The workers stop before the sources they read go.
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    REQUIRE_MESSAGE(workers.has_value(), (workers ? "" : workers.error().message));

    {
        const ModelList list(**workers, vfs, log);
        // The worker waits at the gate, and the main thread does not wait for it.
        for (int frame = 0; frame < 5; ++frame) {
            (*workers)->Poll();
            CHECK(list.State() == ModelListState::Reading);
            CHECK(list.Names().empty());
        }
        open = true;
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
    const ModelList list(**workers, many, log);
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
    // The model has no inspector until T21.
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
