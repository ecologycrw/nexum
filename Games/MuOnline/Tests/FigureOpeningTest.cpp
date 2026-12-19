// The opening of the figures of the model viewer (P-0048, CA-08 of slice 6): the models of a figure loaded
// one after the other, in their order, by the loader, which loads one model at a time; a load that fails in
// the middle of the queue, or at its end, or that the workers refuse, gives back to the loader what was
// already loaded, and the figure does not open, with the reason; a figure asked while another loads gives
// back at once what that one loaded, and waits for the load in the loader; and a figure that the viewer
// cannot show goes back too. The loose models of the viewer are figures of one model: their tests are in
// ModelViewerTest.cpp (CA-11 and CA-13 of slice 5). The effect is seen where the criterion says: the meshes
// and the textures in the stores of the GPU, the failure that the panels read and the log.
#include <doctest/doctest.h>

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Viewer/FigureOpening.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "ViewerSetup.hpp"

namespace {

namespace assets = nexum::assets;
namespace core = nexum::core;
using mu::viewer::FigureModel;
using mu::viewer::FigureOpening;
using mu::viewer::FigureRequest;
using nexum::debug::LogLevel;
using viewer_setup::Bytes;
using viewer_setup::BytesOf;
using viewer_setup::MemorySource;

using Sink = nexum::test_support::MemoryLogSink;
using Setup = viewer_setup::Setup<Sink>;

// The name of the figure of these tests.
constexpr std::string_view kFigure = "test/figure";

// One triangle with the skin, 2 wide and 2 tall, and a clip of 2 keys.
[[nodiscard]] assets::Model TriangleModel() {
    assets::Model model = viewer_setup::TestModel();
    model.clips = {viewer_setup::RootClip(2, core::Vec3{})};
    model.materials = {assets::ModelMaterial{.texture = "skin.jpg", .tags = 0}};
    assets::ModelMesh triangle;
    triangle.material = 0;
    triangle.vertices = {viewer_setup::Corner(-1.0F, 0.0F, 0.0F), viewer_setup::Corner(1.0F, 0.0F, 0.0F),
                         viewer_setup::Corner(0.0F, 0.0F, 2.0F)};
    triangle.indices = {0, 1, 2};
    model.meshes = {triangle};
    return model;
}

// The first half of the bytes of test/model: a model that is not valid.
[[nodiscard]] Bytes BrokenBytes() {
    Bytes broken = BytesOf(viewer_setup::TestModel());
    broken.resize(broken.size() / 2);
    REQUIRE_FALSE(assets::ParseModel(broken).has_value());
    return broken;
}

// The cache of these tests:
// - test/model of ViewerSetup.hpp, whose 3 meshes with something to draw go to the GPU with the skin, found
// in
//   its folder, and the checkerboard of the loader, which belongs to the loader and stays;
// - other/stand and other/sit, a triangle each, whose skin their own folder does not have;
// - test/broken, which is not valid.
// It has no test/missing.
[[nodiscard]] std::vector<MemorySource::File> CacheFiles() {
    std::vector<MemorySource::File> files;
    files.push_back({.name = "models/test/model.nxmodel", .bytes = BytesOf(viewer_setup::TestModel())});
    files.push_back({.name = "textures/test/skin.jpg.ktx2", .bytes = viewer_setup::SkinBytes()});
    files.push_back({.name = "models/other/stand.nxmodel", .bytes = BytesOf(TriangleModel())});
    files.push_back({.name = "models/other/sit.nxmodel", .bytes = BytesOf(TriangleModel())});
    files.push_back({.name = "models/test/broken.nxmodel", .bytes = BrokenBytes()});
    return files;
}

// The reading of each model waits `delay`.
[[nodiscard]] std::unique_ptr<Setup> MakeSetup(std::chrono::milliseconds delay = std::chrono::milliseconds{
                                                   0}) {
    return viewer_setup::MakeLoaderSetup<Sink>(std::make_unique<MemorySource>(CacheFiles(), delay));
}

// What the test and the source of the cache share: whether a worker started reading test/model, and whether
// the test lets the reading go on.
struct Gate {
    std::atomic<bool> started{false};
    std::atomic<bool> open{false};
};

// The cache of these tests, whose reading of test/model waits for the gate to open, at most kPatience.
class GatedSource final : public assets::VfsSource {
public:
    GatedSource(std::vector<MemorySource::File> files, Gate& gate)
        : m_source(std::move(files), std::chrono::milliseconds{0}), m_gate(&gate) {}

    [[nodiscard]] std::span<const std::string> Files() const override { return m_source.Files(); }

    [[nodiscard]] core::Result<Bytes> Read(std::size_t index, std::size_t limit) const override {
        if (m_source.Files()[index] == viewer_setup::kModelPath) {
            m_gate->started = true;
            const nexum::time::MonotonicClock clock;
            while (!m_gate->open && clock.Elapsed() < viewer_setup::kPatience) {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
        return m_source.Read(index, limit);
    }

private:
    MemorySource m_source;
    Gate* m_gate;
};

// A model of a figure, with its textures looked for in the folder of its own model.
[[nodiscard]] FigureModel ModelOf(std::string_view name) {
    return FigureModel{.name = std::string(name), .textureFolders = {}};
}

[[nodiscard]] FigureRequest FigureOf(std::string_view name, std::vector<FigureModel> models) {
    return FigureRequest{.name = std::string(name), .models = std::move(models)};
}

void Open(FigureOpening& opening, FigureRequest figure) {
    const auto opened = opening.Open(std::move(figure));
    REQUIRE_MESSAGE(opened.has_value(), (opened ? "" : opened.error().message));
}

[[nodiscard]] std::string ErrorOf(const core::Result<void>& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

// One frame, as the viewer runs it: the jobs that ended, then the queue. Gives whether the figure opened.
[[nodiscard]] bool RunFrame(Setup& setup, FigureOpening& opening) {
    setup.workers->Poll();
    return opening.MoveOn();
}

// Frames until `done`, at most kPatience; none may open the figure.
void RunUntil(Setup& setup, FigureOpening& opening, const std::function<bool()>& done) {
    const nexum::time::MonotonicClock clock;
    while (!done() && clock.Elapsed() < viewer_setup::kPatience) {
        CHECK_FALSE(RunFrame(setup, opening));
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(done());
}

// Frames until no figure loads or waits. Gives in how many of them the figure opened.
[[nodiscard]] int WaitForTheOpening(Setup& setup, FigureOpening& opening) {
    const nexum::time::MonotonicClock clock;
    int opened = 0;
    while (opening.Loading() && clock.Elapsed() < viewer_setup::kPatience) {
        if (RunFrame(setup, opening)) {
            ++opened;
        }
        if (opening.Loading()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    REQUIRE_FALSE(opening.Loading());
    return opened;
}

// Where the line is in the log, counted from 0; the number of lines when it is not there.
[[nodiscard]] std::size_t PlaceOf(const Setup& setup, LogLevel level, std::string_view text) {
    const auto entries = setup.sink.Entries();
    for (std::size_t place = 0; place < entries.size(); ++place) {
        if (entries[place].level == level && entries[place].message == text) {
            return place;
        }
    }
    return entries.size();
}

[[nodiscard]] bool HasLine(const Setup& setup, LogLevel level, std::string_view text) {
    return PlaceOf(setup, level, text) < setup.sink.Entries().size();
}

[[nodiscard]] bool Mentions(const Setup& setup, std::string_view text) {
    for (const auto& entry : setup.sink.Entries()) {
        if (entry.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

// The names in the VFS of the models of the figure open, in their order.
[[nodiscard]] std::vector<std::string> NamesOf(std::span<const assets::LoadedModel> models) {
    std::vector<std::string> names;
    for (const assets::LoadedModel& model : models) {
        names.push_back(model.name);
    }
    return names;
}

} // namespace

TEST_CASE(
    "[0006-CA-08] the models of a figure load one after the other, in their order, and it opens with the "
    "last one") {
    auto setup = MakeSetup(std::chrono::milliseconds{20});
    std::optional<FigureOpening> opening;
    opening.emplace(*setup->loader, setup->log);
    CHECK_FALSE(opening->Loading());
    CHECK_FALSE(opening->Opened());
    CHECK(opening->Name().empty());
    CHECK(opening->Models().empty());
    CHECK_FALSE(opening->Failure().has_value());

    Open(*opening,
         FigureOf(kFigure, {ModelOf("test/model"), ModelOf("other/stand"),
                            FigureModel{.name = "other/sit", .textureFolders = {"textures/test"}}}));
    CHECK(opening->Loading());
    CHECK_FALSE(opening->Opened());
    CHECK(opening->Name() == kFigure);
    CHECK(HasLine(*setup, LogLevel::Info,
                  "loading the model test/model, with its textures looked for in textures/test"));
    CHECK_FALSE(Mentions(*setup, "loading the model other/stand"));

    // The second model starts loading only once the first is on the GPU, whole; the figure is not open yet.
    RunUntil(*setup, *opening, [&] { return Mentions(*setup, "loading the model other/stand"); });
    CHECK(setup->meshes.Count() == 3);
    CHECK(setup->textures.Count() == 2);
    CHECK_FALSE(opening->Opened());
    CHECK(opening->Models().empty());
    CHECK_FALSE(Mentions(*setup, "loading the model other/sit"));

    CHECK(WaitForTheOpening(*setup, *opening) == 1);
    CHECK(opening->Opened());
    CHECK(opening->Name() == kFigure);
    CHECK_FALSE(opening->Failure().has_value());
    CHECK(NamesOf(opening->Models()) == std::vector<std::string>{"models/test/model.nxmodel",
                                                                 "models/other/stand.nxmodel",
                                                                 "models/other/sit.nxmodel"});
    const std::size_t first =
        PlaceOf(*setup, LogLevel::Info,
                "loading the model test/model, with its textures looked for in textures/test");
    const std::size_t second =
        PlaceOf(*setup, LogLevel::Info,
                "loading the model other/stand, with its textures looked for in textures/other");
    const std::size_t third = PlaceOf(
        *setup, LogLevel::Info, "loading the model other/sit, with its textures looked for in textures/test");
    CHECK(first < second);
    CHECK(second < third);
    CHECK(third < setup->sink.Entries().size());
    // The meshes of the three models, the skin of test/model and that of other/sit, found in the folder
    // given, and the checkerboard.
    CHECK(setup->meshes.Count() == 5);
    CHECK(setup->textures.Count() == 3);
    // Once open, the frames have nothing more to do.
    CHECK_FALSE(RunFrame(*setup, *opening));
    CHECK(opening->Opened());

    // The opening that goes gives the figure back to the loader.
    opening.reset();
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
}

TEST_CASE(
    "[0006-CA-08] a model missing from the cache in the middle of the queue gives back what was loaded, and "
    "the figure does not open, with the reason") {
    auto setup = MakeSetup();
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening, FigureOf(kFigure, {ModelOf("test/model"), ModelOf("other/stand"), ModelOf("test/missing"),
                                     ModelOf("other/sit")}));
    // test/model and other/stand are on the GPU when test/missing starts loading.
    RunUntil(*setup, opening, [&] { return Mentions(*setup, "loading the model test/missing"); });
    CHECK(setup->meshes.Count() == 4);

    CHECK(WaitForTheOpening(*setup, opening) == 0);
    const std::string reason = "could not read the model models/test/missing.nxmodel: the file "
                               "models/test/missing.nxmodel does not exist";
    CHECK_FALSE(opening.Opened());
    CHECK(opening.Models().empty());
    CHECK(opening.Name() == kFigure);
    REQUIRE(opening.Failure().has_value());
    CHECK(opening.Failure()->name == kFigure);
    CHECK(opening.Failure()->reason == reason);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the model test/figure: " + reason));
    // What was loaded went back to the loader: only its checkerboard stays on the GPU. The rest of the queue
    // never loads.
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    REQUIRE(setup->loader->MissingTexture().has_value());
    CHECK_FALSE(Mentions(*setup, "loading the model other/sit"));

    // Another figure opens, and the failure goes.
    Open(opening, FigureOf("other/sit", {ModelOf("other/sit")}));
    CHECK_FALSE(opening.Failure().has_value());
    CHECK(WaitForTheOpening(*setup, opening) == 1);
    CHECK(NamesOf(opening.Models()) == std::vector<std::string>{"models/other/sit.nxmodel"});
    CHECK(setup->meshes.Count() == 1);
}

TEST_CASE("[0006-CA-08] a model that is not valid at the end of the queue gives back every model before it") {
    auto setup = MakeSetup();
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening, FigureOf(kFigure, {ModelOf("other/stand"), ModelOf("test/model"), ModelOf("test/broken")}));
    RunUntil(*setup, opening, [&] { return Mentions(*setup, "loading the model test/broken"); });
    CHECK(setup->meshes.Count() == 4);

    CHECK(WaitForTheOpening(*setup, opening) == 0);
    const std::string reason = "the model models/test/broken.nxmodel is not valid: " +
                               assets::ParseModel(BrokenBytes()).error().message;
    CHECK_FALSE(opening.Opened());
    CHECK(opening.Models().empty());
    REQUIRE(opening.Failure().has_value());
    CHECK(opening.Failure()->name == kFigure);
    CHECK(opening.Failure()->reason == reason);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the model test/figure: " + reason));
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
}

TEST_CASE(
    "[0006-CA-08] the workers that refuse a load in the middle of the queue leave the figure closed, with "
    "what was loaded given back") {
    Gate gate;
    auto setup = viewer_setup::MakeLoaderSetup<Sink>(std::make_unique<GatedSource>(CacheFiles(), gate));
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening, FigureOf(kFigure, {ModelOf("test/model"), ModelOf("other/stand")}));
    // A worker reads test/model; from now on, the workers start no new job.
    const nexum::time::MonotonicClock clock;
    while (!gate.started && clock.Elapsed() < viewer_setup::kPatience) {
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    setup->workers->RequestStop();
    gate.open = true;
    REQUIRE(gate.started);

    CHECK(WaitForTheOpening(*setup, opening) == 0);
    const std::string reason =
        "could not start loading the model models/other/stand.nxmodel: the job system is "
        "stopping and starts no new job";
    // test/model loaded, so the queue went on to other/stand, whose loading the workers refused.
    CHECK(HasLine(*setup, LogLevel::Info,
                  "loading the model other/stand, with its textures looked for in textures/other"));
    CHECK_FALSE(opening.Opened());
    CHECK(opening.Models().empty());
    REQUIRE(opening.Failure().has_value());
    CHECK(opening.Failure()->name == kFigure);
    CHECK(opening.Failure()->reason == reason);
    CHECK(HasLine(*setup, LogLevel::Warning, "could not open the model test/figure: " + reason));
    // The checkerboard, which test/model asked the loader for, stays; its meshes and its skin went back.
    REQUIRE(setup->loader->MissingTexture().has_value());
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    CHECK(setup->loader->State() == assets::LoadState::Idle);
}

TEST_CASE(
    "[0006-CA-08] a figure asked while another loads gives back at once what that one loaded, and waits "
    "for the load in the loader") {
    auto setup = MakeSetup(std::chrono::milliseconds{300});
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening,
         FigureOf(kFigure, {ModelOf("test/model"), ModelOf("other/stand"), ModelOf("test/missing")}));
    RunUntil(*setup, opening, [&] { return Mentions(*setup, "loading the model other/stand"); });
    CHECK(setup->meshes.Count() == 3);

    // test/model goes back at once; other/stand is on the worker, so the new figure waits for its load to
    // end.
    Open(opening,
         FigureOf("other/sit", {FigureModel{.name = "other/sit", .textureFolders = {"textures/test"}}}));
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    CHECK(opening.Loading());
    CHECK_FALSE(opening.Opened());
    CHECK(opening.Name() == "other/sit");
    CHECK(HasLine(*setup, LogLevel::Info,
                  "the model other/sit waits for the loading of the model other/stand to end"));

    CHECK(WaitForTheOpening(*setup, opening) == 1);
    CHECK(
        HasLine(*setup, LogLevel::Info,
                "gave the model other/stand back without showing it, for the model other/sit asked while it "
                "loaded"));
    CHECK(HasLine(*setup, LogLevel::Info,
                  "loading the model other/sit, with its textures looked for in textures/test"));
    // The rest of the queue of the figure before never loads, and nothing failed.
    CHECK_FALSE(Mentions(*setup, "test/missing"));
    CHECK_FALSE(opening.Failure().has_value());
    CHECK(opening.Name() == "other/sit");
    CHECK(NamesOf(opening.Models()) == std::vector<std::string>{"models/other/sit.nxmodel"});
    // other/sit, with the skin found in the folder given, and the checkerboard.
    CHECK(setup->meshes.Count() == 1);
    CHECK(setup->textures.Count() == 2);
}

TEST_CASE("[0006-CA-08] a figure that the viewer cannot show goes back to the loader, with the reason") {
    auto setup = MakeSetup();
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening, FigureOf(kFigure, {ModelOf("test/model"), ModelOf("other/stand")}));
    REQUIRE(WaitForTheOpening(*setup, opening) == 1);
    REQUIRE(setup->meshes.Count() == 4);

    opening.Refuse("the figure cannot be drawn");
    CHECK_FALSE(opening.Opened());
    CHECK_FALSE(opening.Loading());
    CHECK(opening.Models().empty());
    CHECK(setup->meshes.Count() == 0);
    CHECK(setup->textures.Count() == 1);
    REQUIRE(opening.Failure().has_value());
    CHECK(opening.Failure()->name == kFigure);
    CHECK(opening.Failure()->reason == "the figure cannot be drawn");
    CHECK(HasLine(*setup, LogLevel::Warning,
                  "could not open the model test/figure: the figure cannot be drawn"));

    // Without a figure open, it does nothing.
    opening.Refuse("refused again");
    CHECK(opening.Failure()->reason == "the figure cannot be drawn");
    CHECK_FALSE(Mentions(*setup, "refused again"));
}

TEST_CASE(
    "[0006-CA-08] a figure without models, or with a name that makes no path of the cache, is refused, with "
    "the reason, and changes nothing") {
    auto setup = MakeSetup();
    FigureOpening opening(*setup->loader, setup->log);
    Open(opening, FigureOf(kFigure, {ModelOf("other/stand")}));
    REQUIRE(WaitForTheOpening(*setup, opening) == 1);

    CHECK(ErrorOf(opening.Open(FigureOf("test/empty", {}))) == "the figure test/empty has no model to open");
    CHECK(ErrorOf(opening.Open(FigureOf("test/bad", {ModelOf("test/model"), ModelOf("test/")}))) ==
          "the viewer needs the name of a model, such as monster/monster01, not 'test/'");
    // The figure open stays, with its model on the GPU, and nothing else loads.
    CHECK(opening.Opened());
    CHECK_FALSE(opening.Loading());
    CHECK(opening.Name() == kFigure);
    CHECK_FALSE(opening.Failure().has_value());
    CHECK(setup->meshes.Count() == 1);
    CHECK_FALSE(Mentions(*setup, "loading the model test/model"));
}
