// The map tool whole, without a session (CA-15 of slice 8), as MuClient runs it: the tools with their five
// panels (Mu/MapTool/MapTools.hpp) over a cache that the tests write (MapTestCache.hpp), whose first map
// opens by itself; each cache with a problem; the tool closed while a worker reads; Esc; and the same tools
// in the window of MuClient (App/Private/MapApp.hpp). And the arrangement of the map tool beside the one of
// the model viewer, in the same folder (CA-11), and the cell that is chosen without a click, for the capture
// (CA-17).
#include <doctest/doctest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "ClientSession.hpp"
#include "MapApp.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/FileBytes.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"
#include "Nexum/Time/MonotonicClock.hpp"

#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "ViewerTestCache.hpp"
#include "WorldEvents.hpp"

namespace {

namespace core = nexum::core;
namespace platform = nexum::platform;
using map_test_cache::CacheFile;
using map_test_cache::GridFile;
using map_test_cache::OpenCache;
using map_test_cache::PathOf;
using mu::assets::AttributeGridNumbers;
using mu::maptool::AskedMapState;
using mu::maptool::MapListState;
using mu::maptool::MapToolAnswer;
using mu::maptool::MapTools;
using nexum::assets::CacheResultKind;
using nexum::authoring::ToolShell;
using nexum::core::Vec2;
using nexum::test_support::MemoryLogSink;
using platform::EventKind;
using platform::Key;
using viewer_shell::Shows;
using Lines = std::vector<std::string>;

constexpr platform::PixelSize kTarget = map_shell::kTargetOfAllPanels;
constexpr AttributeGridNumbers kFirst{.folder = 1, .grid = 1};
constexpr AttributeGridNumbers kTenth{.folder = 10, .grid = 10};
constexpr std::string_view kHowToHaveTheMaps =
    "Para ter os mapas, importe de novo a pasta do jogo com o muimport";

// The index of the two maps, with the first one of the list last, and their grids.
[[nodiscard]] std::vector<CacheFile> TwoMaps() {
    return {map_test_cache::IndexFile(
                {{CacheResultKind::CellField, PathOf(kTenth)}, {CacheResultKind::CellField, PathOf(kFirst)}}),
            GridFile(kFirst, 3, 2, {0, 1, 4, 5, 32, 127}), GridFile(kTenth, 1, 1, {mu::world::kWater})};
}

[[nodiscard]] Lines LinesOf(const MemoryLogSink& sink, std::string_view category) {
    Lines lines;
    for (const auto& entry : sink.Entries()) {
        if (entry.category == category) {
            const bool warning = entry.level == nexum::debug::LogLevel::Warning;
            lines.push_back((warning ? "warning: " : "") + entry.message);
        }
    }
    return lines;
}

[[nodiscard]] bool Has(const Lines& lines, std::string_view line) {
    return std::ranges::find(lines, line) != lines.end();
}

[[nodiscard]] platform::Event KeyUp(Key key) {
    platform::Event event = viewer_setup::KeyEvent(key);
    event.kind = EventKind::KeyReleased;
    return event;
}

// The map tool without a window, over the files of a cache, of which the reading of `held` waits for the gate
// of the cache.
struct ToolOfTest {
    OpenCache cache;
    platform::VideoSystem video = map_shell::Require(platform::VideoSystem::Start());
    nexum::render::GpuDevice device =
        map_shell::Require(nexum::render::GpuDevice::Create(video, nexum::render::GpuDeviceOptions{}));
    nexum::render::TextureStore textures = map_shell::Require(
        nexum::render::TextureStore::Create(device, 1 + mu::viewer::ViewerTools::kGuiTextureRoom));
    MemoryLogSink worldSink;
    nexum::debug::Logger worldLog{worldSink};
    mu::world::WorldView world{worldLog};
    core::Result<mu::characters::CharactersData> characters =
        core::MakeError("the test has no data of the characters");
    std::unique_ptr<MapTools> tools;

    explicit ToolOfTest(std::vector<CacheFile> files, std::string_view held = {},
                        const mu::online::ServerAdapter* server = nullptr)
        : cache(std::move(files), held),
          tools(std::make_unique<MapTools>(*cache.workers, &cache.vfs,
                                           mu::maptool::SessionInView{.server = server, .world = &world},
                                           characters, textures, cache.log)) {}

    // A frame as MuClient runs it: the tools, and then what the workers read.
    void Frame() {
        const core::Result<void> drawn = tools->Frame(kTarget, viewer_shell::kShellFrame, 0.0F);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        static_cast<void>(cache.workers->Poll());
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            Frame();
        }
    }

    void FramesUntil(const std::function<bool()>& done) {
        const nexum::time::MonotonicClock clock;
        while (!done() && clock.Elapsed() < viewer_setup::kPatience) {
            Frame();
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(done());
        Frames(viewer_shell::kSettledFrames);
    }

    void WaitForTheMap() {
        FramesUntil([this] { return tools->ShownMap() != nullptr; });
    }
    void WaitForTheList() {
        FramesUntil([this] { return tools->List().State() != MapListState::Reading; });
    }

    MapToolAnswer Give(const platform::Event& event) {
        const MapToolAnswer answer = tools->OnEvent(event);
        Frame();
        return answer;
    }

    void Click(Vec2 place) {
        CHECK(Give(viewer_shell::PointerAt(place)) == MapToolAnswer::Continue);
        CHECK(Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place)) == MapToolAnswer::Continue);
        CHECK(Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place)) == MapToolAnswer::Continue);
    }

    [[nodiscard]] std::string ShownText() const { return viewer_shell::TextShownBy(tools->Shell(), kTarget); }
};

// Where the word of the Tools menu and one of its lines, counted from 0, are, measured in a frame.
struct MenuPlaces {
    Vec2 menu;
    Vec2 line;
};

[[nodiscard]] MenuPlaces MeasureMenu(ToolShell& shell, int line) {
    shell.BeginFrame(kTarget, viewer_shell::kShellFrame);
    const ImGuiStyle& style = ImGui::GetStyle();
    const float letters = ImGui::GetFontSize();
    const float bar = ImGui::GetFrameHeight();
    MenuPlaces places;
    places.menu = Vec2{style.ItemSpacing.x + (ImGui::CalcTextSize("Ferramentas").x / 2.0F), bar / 2.0F};
    places.line = Vec2{places.menu.x, bar + style.WindowPadding.y + (letters / 2.0F) +
                                          (static_cast<float>(line) * (letters + style.ItemSpacing.y))};
    shell.DrawTools();
    shell.EndFrame();
    return places;
}

// Opens or closes a panel with two clicks, on the Tools menu and on its line.
void ChooseLineOfMenu(ToolShell& shell, int line) {
    const auto give = [&shell](const platform::Event& event) {
        static_cast<void>(shell.OnEvent(event));
        shell.BeginFrame(kTarget, viewer_shell::kShellFrame);
        shell.DrawTools();
        shell.EndFrame();
    };
    const MenuPlaces places = MeasureMenu(shell, line);
    for (const Vec2 place : {places.menu, places.line}) {
        give(viewer_shell::PointerAt(place));
        give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place));
        give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place));
    }
}

[[nodiscard]] std::vector<std::byte> BytesOfFile(const std::filesystem::path& file) {
    return map_shell::Require(platform::ReadFileBytes(file, ToolShell::kMaxLayoutBytes));
}

[[nodiscard]] Lines NamesIn(const std::filesystem::path& folder) {
    Lines names;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        names.push_back(entry.path().filename().string());
    }
    std::ranges::sort(names);
    return names;
}

// A run of the map tool that keeps its arrangement in `folder`: it reads the one that is there, runs `use`
// with the shell, and writes it at the end. Gives the lines of the shell in the log.
Lines RunMapTool(const std::filesystem::path& folder, const std::function<void(ToolShell&)>& use) {
    ToolOfTest tool(TwoMaps());
    ToolShell& shell = tool.tools->Shell();
    shell.ReadLayout(folder);
    tool.WaitForTheMap();
    use(shell);
    shell.WriteLayout(folder);
    return LinesOf(tool.cache.sink, "authoring");
}

// The same with the model viewer.
Lines RunViewer(const std::filesystem::path& folder, const std::function<void(ToolShell&)>& use) {
    const auto setup = viewer_setup::MakeSetupOf<MemoryLogSink>(
        map_shell::Require(viewer_test_cache::CacheFiles()), std::chrono::milliseconds{0}, {});
    const core::Result<mu::characters::CharactersData> characters = viewer_test_cache::TestCharactersData();
    mu::viewer::ViewerTools tools(*setup->viewer, *setup->workers, &setup->vfs, characters, setup->textures,
                                  setup->log);
    tools.Shell().ReadLayout(folder);
    for (int frame = 0; frame < viewer_shell::kSettledFrames; ++frame) {
        REQUIRE(tools.Frame(kTarget, viewer_shell::kShellFrame).has_value());
    }
    use(tools.Shell());
    tools.Shell().WriteLayout(folder);
    return LinesOf(setup->sink, "authoring");
}

void ChangeNothing(ToolShell& /*shell*/) {}

} // namespace

TEST_CASE("[0008-CA-15] the map tool shows its five panels, and the first map of the list opens by itself, "
          "once, when the list arrives") {
    ToolOfTest tool(TwoMaps(), nexum::assets::kCacheIndexName);
    tool.cache.WaitForTheHeldReading();
    // The frames go on while the index is read, and no map opens.
    tool.Frames(viewer_shell::kSettledFrames);
    CHECK(tool.tools->Opening().Asked().state == AskedMapState::None);
    CHECK(tool.tools->ShownMap() == nullptr);
    CHECK(Shows(tool.ShownText(), "Lendo a lista dos mapas..."));

    tool.cache.gate.open = true;
    const nexum::time::MonotonicClock clock;
    while (tool.tools->Opening().Asked().state != AskedMapState::Open &&
           clock.Elapsed() < viewer_setup::kPatience) {
        tool.Frame();
    }
    // The map arrived after the panels drew: it is shown from the next frame on.
    REQUIRE(tool.tools->Opening().Asked().state == AskedMapState::Open);
    CHECK(tool.tools->ShownMap() == nullptr);
    tool.Frame();
    CHECK(tool.tools->ShownMap() == &tool.tools->Opening().Asked());
    CHECK(tool.tools->ShownMap()->numbers == kFirst);
    CHECK(LinesOf(tool.cache.sink, "map") ==
          Lines{"the list of maps has 2 maps, read from cache.nxindex",
                "the map attributes/world1/terrain1.nxcells is open, with 3 x 2 cells"});
    for (const std::string_view panel : {"Inspector", "Map", "Maps", "Layers", "Around"}) {
        CAPTURE(panel);
        CHECK(tool.tools->Shell().IsPanelOpen(panel));
    }
    const std::string shown = tool.ShownText();
    CHECK(Shows(shown, "2 mapas"));
    CHECK(Shows(shown, "Sem uma sessão, não há ninguém em volta."));

    // Another map, opened from the list, stays: the first one does not come back.
    const auto line = tool.tools->Maps().LineMiddle(1);
    REQUIRE(line.has_value());
    tool.Click(*line);
    tool.WaitForTheMap();
    CHECK(tool.tools->ShownMap()->numbers == kTenth);
    tool.Frames(5);
    CHECK(tool.tools->ShownMap()->numbers == kTenth);
    // The index and the two maps.
    CHECK(tool.cache.gate.reads == 3);

    // The image of the map and the textures of ImGui leave the store with the tools.
    std::vector<nexum::render::TextureHandle> drawn;
    for (const nexum::render::OverlayCommand& command : tool.tools->Overlay().Commands()) {
        CHECK(tool.textures.SizeOf(command.texture).has_value());
        drawn.push_back(command.texture);
    }
    REQUIRE_FALSE(drawn.empty());
    tool.tools.reset();
    for (const nexum::render::TextureHandle texture : drawn) {
        CHECK_FALSE(tool.textures.SizeOf(texture).has_value());
    }
}

TEST_CASE(
    "[0008-CA-15] with a session, the map of the character opens, and never the first one of the list") {
    const map_shell::ServerOfTest server;
    mu::world::HeroLoaded hero = world_events::Hero();
    // The map 9 of the server is in the folder 10.
    hero.map = 9;
    SUBCASE("the list arrives before the character") {
        ToolOfTest tool(TwoMaps(), {}, &server);
        tool.WaitForTheList();
        tool.Frames(5);
        REQUIRE(tool.tools->List().State() == MapListState::Listed);
        CHECK(tool.tools->Opening().Asked().state == AskedMapState::None);
        tool.world.Apply(hero);
        tool.WaitForTheMap();
        CHECK(tool.tools->ShownMap()->numbers == kTenth);
        CHECK(tool.tools->Opening().Asked().opening == 1);
    }
    SUBCASE("the character arrives before the list") {
        ToolOfTest tool(TwoMaps(), nexum::assets::kCacheIndexName, &server);
        tool.world.Apply(hero);
        tool.cache.WaitForTheHeldReading();
        tool.Frames(2);
        tool.cache.gate.open = true;
        tool.WaitForTheMap();
        tool.WaitForTheList();
        CHECK(tool.tools->ShownMap()->numbers == kTenth);
        CHECK(tool.tools->Opening().Asked().opening == 1);
    }
}

TEST_CASE("[0008-CA-15] a cache without maps, without an index or with one that is not valid leaves the tool "
          "open, with the reason and what to do on the screen") {
    const auto check = [](std::vector<CacheFile> files, const std::string& before,
                          const std::string& reason) {
        ToolOfTest tool(std::move(files));
        tool.WaitForTheList();
        tool.Frames(5);
        CHECK(tool.tools->Opening().Asked().state == AskedMapState::None);
        CHECK(LinesOf(tool.cache.sink, "map") == Lines{"warning: the list of maps is empty: " + reason});
        const std::string shown = tool.ShownText();
        CHECK(Shows(shown, before + reason));
        CHECK(Shows(shown, kHowToHaveTheMaps));
        CHECK(Shows(shown, "Nenhum mapa aberto. A lista está no painel Mapas."));
        CHECK(tool.Give(viewer_setup::KeyEvent(Key::Escape)) == MapToolAnswer::Close);
    };
    SUBCASE("only models, as the cache of slice 7") {
        check({map_test_cache::IndexFile({{CacheResultKind::Model, "models/test/model.nxmodel"}})},
              "O cache não tem nenhum mapa: ", "cache.nxindex has no attribute grid of a map");
    }
    SUBCASE("without an index") {
        check({}, "Sem a lista dos mapas: ",
              "could not read cache.nxindex: the file cache.nxindex does not exist");
    }
    SUBCASE("with an index that is not valid") {
        std::vector<CacheFile> files = TwoMaps();
        files.front().bytes.front() = std::byte{0};
        check(std::move(files), "Sem a lista dos mapas: ",
              "cache.nxindex is not valid: the data does not start with the mark NXCACHE");
    }
}

TEST_CASE("[0008-CA-15] the tool closed while a worker reads the index, or a map, leaves nothing behind") {
    std::string held;
    Lines before;
    SUBCASE("the index") {
        held = nexum::assets::kCacheIndexName;
    }
    SUBCASE("the first map") {
        held = PathOf(kFirst);
        before = {"the list of maps has 2 maps, read from cache.nxindex"};
    }
    ToolOfTest tool(TwoMaps(), held);
    const nexum::time::MonotonicClock clock;
    while (!tool.cache.gate.started && clock.Elapsed() < viewer_setup::kPatience) {
        tool.Frame();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    REQUIRE(tool.cache.gate.started);
    tool.Frames(2);
    // The order of a program that closes: the tools, the workers, which wait for the reading, and the cache.
    tool.tools.reset();
    tool.cache.gate.open = true;
    tool.cache.workers.reset();
    CHECK(LinesOf(tool.cache.sink, "map") == before);
}

TEST_CASE("[0008-CA-17] a cell of the open map is chosen for the Inspector without a click, and a cell that "
          "the map does not have, or one without a map, changes nothing") {
    ToolOfTest tool(TwoMaps(), PathOf(kFirst));
    const auto chosen = [&tool] { return tool.tools->Shell().Choice().Current().has_value(); };
    tool.FramesUntil([&tool] { return tool.tools->Opening().Asked().state == AskedMapState::Reading; });
    tool.tools->ChooseCell({.x = 0, .y = 0});
    CHECK_FALSE(chosen());
    tool.cache.gate.open = true;
    tool.WaitForTheMap();
    for (const nexum::gridrpg::GridCell outside :
         {nexum::gridrpg::GridCell{.x = 3, .y = 0}, nexum::gridrpg::GridCell{.x = 0, .y = -1}}) {
        tool.tools->ChooseCell(outside);
        CHECK_FALSE(chosen());
    }
    // The values of the map are 0, 1 and 4 in the row of y = 0, and 5, 32 and 127 in the one over it.
    tool.tools->ChooseCell({.x = 1, .y = 1});
    tool.Frame();
    CHECK(Shows(tool.ShownText(), "Célula (1, 1)"));
    CHECK(Shows(tool.ShownText(), "Valor: 32 (0x20)"));
    tool.tools->ChooseCell({.x = 3, .y = 0});
    tool.Frame();
    CHECK(Shows(tool.ShownText(), "Célula (1, 1)"));
}

TEST_CASE("[0008-CA-15] Esc closes the map tool, but not while the Tools menu, which it closes, is open") {
    ToolOfTest tool(TwoMaps());
    tool.WaitForTheMap();
    CHECK(tool.Give(viewer_setup::KeyEvent(Key::Right)) == MapToolAnswer::Continue);
    CHECK(tool.Give(KeyUp(Key::Right)) == MapToolAnswer::Continue);

    const MenuPlaces places = MeasureMenu(tool.tools->Shell(), 0);
    tool.Click(places.menu);
    CHECK(tool.Give(viewer_setup::KeyEvent(Key::Escape)) == MapToolAnswer::Continue);
    CHECK(tool.Give(KeyUp(Key::Escape)) == MapToolAnswer::Continue);
    tool.Frames(viewer_shell::kSettledFrames);
    CHECK(tool.Give(viewer_setup::KeyEvent(Key::Escape)) == MapToolAnswer::Close);
}

TEST_CASE("[0008-CA-15] the window of the map tool shows the first map, says it in the log and keeps its own "
          "arrangement") {
    const std::filesystem::path folder = nexum::test_support::FreshFolder("map_tools", "window");
    MemoryLogSink sink;
    nexum::debug::Logger log(sink);
    gated_source::Gate gate;
    mu::app::ClientOptions options;
    options.userFolder = folder.string();
    const auto open = [&](std::string_view held) {
        auto cache = std::make_unique<nexum::assets::Vfs>();
        const auto mounted =
            cache->Mount(std::make_unique<gated_source::GatedSource>(TwoMaps(), held, gate), 1);
        REQUIRE(mounted.has_value());
        mu::app::ClientSession none({}, nullptr, log);
        return map_shell::Require(mu::app::MapApp::Create(options, std::move(cache), std::move(none), log));
    };
    const auto shown = [&sink] {
        return std::ranges::any_of(LinesOf(sink, "map"), [](const std::string& line) {
            return line.starts_with(
                "the first frame of the map attributes/world1/terrain1.nxcells drew the tools with ");
        });
    };

    SUBCASE("it shows the map, and closes") {
        auto app = open({});
        const nexum::time::MonotonicClock clock;
        while (!shown() && clock.Elapsed() < viewer_setup::kPatience) {
            REQUIRE(app->Iterate() == platform::AppStatus::Continue);
        }
        REQUIRE(shown());
        // The line comes once, not at every frame.
        REQUIRE(app->Iterate() == platform::AppStatus::Continue);
        app.reset();
        const Lines lines = LinesOf(sink, "map");
        // This program has no folder data next to it.
        REQUIRE(lines.size() == 5);
        CHECK(lines[0].starts_with("warning: the map tool has no data of the characters and of the monsters: "
                                   "could not open the folder data next to the program: "));
        CHECK(lines[1] == "the map tool opened without a session");
        CHECK(lines[2] == "the list of maps has 2 maps, read from cache.nxindex");
        CHECK(lines[3] == "the map attributes/world1/terrain1.nxcells is open, with 3 x 2 cells");
        CHECK(Has(LinesOf(sink, "authoring"), "the arrangement of the tools was kept in map-layout.ini"));
        CHECK(NamesIn(folder) == Lines{"map-layout.ini"});
    }
    SUBCASE("it closes while a worker reads the index") {
        auto app = open(nexum::assets::kCacheIndexName);
        const nexum::time::MonotonicClock clock;
        while (!gate.started && clock.Elapsed() < viewer_setup::kPatience) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        REQUIRE(gate.started);
        REQUIRE(app->Iterate() == platform::AppStatus::Continue);
        // The program waits for the worker, which goes on only when the gate opens.
        std::thread opener([&gate] {
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
            gate.open = true;
        });
        app.reset();
        opener.join();
        CHECK(LinesOf(sink, "map").back() == "the map tool opened without a session");
        CHECK(NamesIn(folder) == Lines{"map-layout.ini"});
    }
}

TEST_CASE("[0008-CA-11] the map tool and the model viewer keep their arrangements in the same folder, and "
          "neither changes the one of the other") {
    const std::filesystem::path folder = nexum::test_support::FreshFolder("map_tools", "both");
    const std::filesystem::path ofViewer = folder / "authoring-layout.ini";
    const std::filesystem::path ofMap = folder / "map-layout.ini";
    const std::string mapRead = "the tools open in the arrangement of map-layout.ini";
    const std::string viewerRead = "the tools open in the arrangement of authoring-layout.ini";

    static_cast<void>(RunViewer(folder, ChangeNothing));
    REQUIRE(NamesIn(folder) == Lines{"authoring-layout.ini"});
    const std::vector<std::byte> viewerDefault = BytesOfFile(ofViewer);

    // The map tool opens in its own arrangement, not in the one that is there, and changes it: it closes the
    // panel Layers, the line after the Inspector, Map and Maps.
    const Lines first = RunMapTool(folder, [](ToolShell& shell) {
        CHECK(shell.IsPanelOpen("Layers"));
        ChooseLineOfMenu(shell, 3);
        CHECK_FALSE(shell.IsPanelOpen("Layers"));
    });
    CHECK_FALSE(Has(first, mapRead));
    CHECK_FALSE(Has(first, viewerRead));
    CHECK(NamesIn(folder) == Lines{"authoring-layout.ini", "map-layout.ini"});
    CHECK(BytesOfFile(ofViewer) == viewerDefault);
    const std::vector<std::byte> mapChanged = BytesOfFile(ofMap);

    // The viewer opens as it was, and closes the panel Animations, the line after the Inspector, Models,
    // Characters and Monsters.
    const Lines viewer = RunViewer(folder, [](ToolShell& shell) {
        CHECK(shell.IsPanelOpen("Animations"));
        ChooseLineOfMenu(shell, 4);
        CHECK_FALSE(shell.IsPanelOpen("Animations"));
    });
    CHECK(Has(viewer, viewerRead));
    CHECK(BytesOfFile(ofMap) == mapChanged);
    const std::vector<std::byte> viewerChanged = BytesOfFile(ofViewer);
    CHECK(viewerChanged != viewerDefault);

    // Each one opens as it was left.
    const Lines again = RunMapTool(folder, [](ToolShell& shell) {
        CHECK_FALSE(shell.IsPanelOpen("Layers"));
        CHECK(shell.IsPanelOpen("Maps"));
    });
    CHECK(Has(again, mapRead));
    CHECK(BytesOfFile(ofViewer) == viewerChanged);
    const Lines last = RunViewer(folder, [](ToolShell& shell) {
        CHECK_FALSE(shell.IsPanelOpen("Animations"));
        CHECK(shell.IsPanelOpen("Models"));
    });
    CHECK(Has(last, viewerRead));
    CHECK(NamesIn(folder) == Lines{"authoring-layout.ini", "map-layout.ini"});
}
