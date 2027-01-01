#pragma once

// The shell of the tests of the panels of the map tool, only in the development build: a cache in memory
// (MapTestCache.hpp), the opening of its maps, the view of one, a view of the world, which the tests feed
// with events (WorldEvents.hpp), and a shell with the panel Map in its center, the Inspector at its right
// and, for the tests that ask for them, the list of the maps and the panels Maps and Layers at its left, and
// the panel "Em volta" of a session under the Inspector, drawn by the GPU into a target without a window. The
// tests give the shell the events that the platform would send, read the text that the panels show
// (ViewerShell.hpp) and look at the pixels that the GPU drew.

#include <doctest/doctest.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <initializer_list>
#include <memory>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/AroundPanel.hpp"
#include "Mu/MapTool/CellInspector.hpp"
#include "Mu/MapTool/HeroOrders.hpp"
#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapArrangement.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPanel.hpp"
#include "Mu/MapTool/MapPeople.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/MapsPanel.hpp"
#include "Mu/MapTool/ObjectInspector.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/Session/SessionEpoch.hpp"
#include "Mu/World/EventQueue.hpp"
#include "Mu/World/WalkCommand.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/Seconds.hpp"

#include "GpuOfTests.hpp"
#include "MapTestCache.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"

namespace map_shell {

using nexum::core::Vec2;
using nexum::platform::EventKind;
using nexum::platform::MouseButton;

// The panel Map takes more than 600 pixels of it, beside the Inspector.
inline constexpr nexum::platform::PixelSize kTarget{.width = 900, .height = 480};
// The target with the panels at the left, as large as the one of the scene of proof of the slice.
inline constexpr nexum::platform::PixelSize kTargetOfAllPanels{.width = 1280, .height = 768};
// Over the menu of the shell, beside its one line: over no panel.
inline constexpr Vec2 kOverTheMenu{300.0F, 5.0F};
// The atlas of the letters of ImGui, the image of the map, and some room.
inline constexpr std::uint32_t kStoreRoom = 8;

template <typename Value>
[[nodiscard]] Value Require(nexum::core::Result<Value> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

[[nodiscard]] inline nexum::core::Rgba8 PixelAt(const nexum::core::Image& picture, Vec2 place) {
    return picture.At(static_cast<std::uint32_t>(place.x), static_cast<std::uint32_t>(place.y));
}

// Whether two pixels differ by at most one level in each channel, as the GPUs round.
[[nodiscard]] inline bool Close(nexum::core::Rgba8 actual, nexum::core::Rgba8 expected) {
    return std::abs(int{actual.r} - int{expected.r}) <= 1 && std::abs(int{actual.g} - int{expected.g}) <= 1 &&
           std::abs(int{actual.b} - int{expected.b}) <= 1 && std::abs(int{actual.a} - int{expected.a}) <= 1;
}

// Whether the pixel at a place, or one next to it, has the color: the edges of a shape are blended.
[[nodiscard]] inline bool HasColor(const nexum::core::Image& picture, Vec2 place, nexum::core::Rgba8 color) {
    for (const float down : {-1.0F, 0.0F, 1.0F}) {
        for (const float right : {-1.0F, 0.0F, 1.0F}) {
            if (Close(PixelAt(picture, place + Vec2{right, down}), color)) {
                return true;
            }
        }
    }
    return false;
}

// The middle of the panel, where the middle of a map that is whole is, rounded as the corner of the map is.
[[nodiscard]] inline Vec2 MiddleOf(const mu::maptool::ScreenArea& area) {
    return Vec2{area.corner.x + (area.size.x / 2.0F), area.corner.y + (area.size.y / 2.0F)};
}

// The first pixel, at the top left, of a cell of a small map of `columns` by `rows` cells, whole in the
// middle of the panel at 32 pixels for each cell.
[[nodiscard]] inline Vec2 FirstPixelOf(const mu::maptool::ScreenArea& area, int columns, int rows,
                                       nexum::gridrpg::GridCell cell) {
    const Vec2 middle = MiddleOf(area);
    const float left = std::floor(middle.x - (16.0F * static_cast<float>(columns)) + 0.5F);
    const float bottom = std::floor(middle.y + (16.0F * static_cast<float>(rows)) + 0.5F);
    return Vec2{left + (32.0F * static_cast<float>(cell.x)),
                bottom - (32.0F * static_cast<float>(cell.y + 1))};
}

// Whether one of the lines that the tool shows is this one, whole.
[[nodiscard]] inline bool HasLine(const std::vector<std::string>& lines, std::string_view line) {
    return std::ranges::find(lines, line) != lines.end();
}

// Whether the list of the panel Maps has a cache to read.
enum class ListOfMaps : std::uint8_t { OfTheCache, WithoutACache };

// A server that only says its state: the tests feed the world themselves.
class ServerOfTest final : public mu::online::ServerAdapter {
public:
    void Start(nexum::time::Seconds /*now*/) override {}
    void TakeEvents(nexum::time::Seconds /*now*/, mu::world::EventQueue& /*events*/) override {}
    void AdvanceClock(nexum::time::Seconds /*now*/) override {}
    [[nodiscard]] bool TakesOrders() const noexcept override { return false; }
    [[nodiscard]] std::optional<mu::world::WalkCommand> TakeCommand() override { return std::nullopt; }
    [[nodiscard]] bool Walk(const mu::world::WalkCommand& /*command*/,
                            nexum::time::Seconds /*now*/) override {
        return false;
    }
    void TickEnded(const mu::world::WorldView& /*view*/, const mu::online::TickCounts& /*counts*/,
                   nexum::time::Seconds /*now*/) override {}
    [[nodiscard]] mu::session::SessionEpoch CurrentEpoch() const noexcept override {
        return mu::session::SessionEpoch{1};
    }
    [[nodiscard]] mu::online::ServerStatus Status() const noexcept override {
        return {.state = state, .reason = reason};
    }
    [[nodiscard]] std::string Summary(nexum::time::Seconds /*now*/) const override { return {}; }

    mu::online::ServerState state = mu::online::ServerState::InWorld;
    std::string reason;
};

// The session of the tool: the server, whose state the panel "Em volta" shows, and the client with the view
// of the world and the walks, or null for the view of the shell, which the test feeds and where nobody walks
// from cell to cell. The client takes the orders of the player.
struct SessionOfTool {
    const mu::online::ServerAdapter* server = nullptr;
    mu::online::OnlineClient* client = nullptr;
};

struct MapShell {
    map_test_cache::OpenCache cache;
    nexum::platform::PixelSize targetSize;
    // The device may be the one of the last case of the same file.
    std::shared_ptr<gpu_of_tests::Gpu> gpu = gpu_of_tests::OpenGpu();
    nexum::render::GpuDevice& device = gpu->device;
    nexum::render::MeshStore meshes = Require(nexum::render::MeshStore::Create(device, 1));
    nexum::render::TextureStore textures;
    nexum::render::OffscreenTarget target = Require(nexum::render::OffscreenTarget::Create(
        device, nexum::render::TargetSize{.width = targetSize.width, .height = targetSize.height}));
    nexum::render::OverlayList overlay;
    // The lines of the shell, apart from those of the map tool, which the log of the cache has.
    nexum::test_support::MemoryLogSink shellSink;
    nexum::debug::Logger shellLog{shellSink};
    mu::maptool::MapOpening opening{*cache.workers, &cache.vfs, cache.log};
    mu::maptool::MapView view;
    // The world that the tests feed, with its log apart too, and the data that name its monsters, which a
    // test may change.
    nexum::test_support::MemoryLogSink worldSink;
    nexum::debug::Logger worldLog{worldSink};
    mu::world::WorldView world{worldLog};
    // The world that the tool shows: this one, or the one of the session.
    const mu::world::WorldView* seenWorld = &world;
    mu::maptool::ObjectPlaces places;
    mu::maptool::SessionMap session;
    mu::maptool::HeroOrders orders;
    // How far each frame is from the last tick to the next one.
    float alpha = 0.0F;
    const mu::maptool::MapPanel* mapPanel = nullptr;
    nexum::core::Result<mu::characters::CharactersData> characters;
    // Only with the panels at the left.
    std::unique_ptr<mu::maptool::MapList> list;
    const mu::maptool::MapsPanel* maps = nullptr;
    const mu::maptool::LayersPanel* layers = nullptr;
    // Only with a session.
    const mu::maptool::AroundPanel* around = nullptr;
    // The panels go with the shell, before what they point to.
    std::unique_ptr<nexum::authoring::ToolShell> shell;
    // The choice of the shell, with the two kinds, which bring the Inspector.
    std::optional<mu::maptool::MapChoice> choice;

    // The files of the cache, of which the reading of `held` waits for the gate of the cache.
    explicit MapShell(std::vector<map_test_cache::CacheFile> files, std::string_view held = {},
                      std::uint32_t storeRoom = kStoreRoom, nexum::platform::PixelSize pixels = kTarget,
                      mu::online::OnlineClient* client = nullptr,
                      const nexum::authoring::ToolArrangement& arrangement = {})
        : cache(std::move(files), held), targetSize(pixels),
          textures(Require(nexum::render::TextureStore::Create(device, storeRoom))),
          seenWorld(client != nullptr ? &client->View() : &world), places(*seenWorld, client),
          session(places, opening, view), orders(client, session),
          shell(std::make_unique<nexum::authoring::ToolShell>(
              Require(nexum::authoring::ToolShell::Create(shellLog, arrangement)))) {
        const auto cellKind = Require(shell->AddSelectionKind(
            mu::maptool::kCellKindTitle, std::make_unique<mu::maptool::CellInspector>(opening)));
        const auto objectKind = Require(
            shell->AddSelectionKind(mu::maptool::kObjectKindTitle,
                                    std::make_unique<mu::maptool::ObjectInspector>(places, characters)));
        choice.emplace(shell->Choice(), cellKind, objectKind);
        mapPanel = Add(std::make_unique<mu::maptool::MapPanel>(
            opening, view, mu::maptool::SessionOnMap{.map = &session, .client = client, .orders = &orders},
            *choice, textures, cache.log));
    }

    // The same with the list of the maps, whose reading starts here, and the panels Maps and Layers.
    MapShell(std::vector<map_test_cache::CacheFile> files, ListOfMaps listed, std::string_view held = {})
        : MapShell(std::move(files), held, kStoreRoom, kTargetOfAllPanels) {
        AddTheListsOf(listed);
    }

    // The whole tool, with its five panels, its arrangement and a session.
    MapShell(std::vector<map_test_cache::CacheFile> files, const SessionOfTool& ofTool)
        : MapShell(std::move(files), {}, kStoreRoom, kTargetOfAllPanels, ofTool.client,
                   mu::maptool::kMapToolArrangement) {
        AddTheListsOf(ListOfMaps::OfTheCache);
        auto panel = std::make_unique<mu::maptool::AroundPanel>(ofTool.server, session, *choice, characters);
        around = Add(std::move(panel));
    }

    void AddTheListsOf(ListOfMaps listed) {
        list = std::make_unique<mu::maptool::MapList>(
            *cache.workers, listed == ListOfMaps::OfTheCache ? &cache.vfs : nullptr, cache.log);
        maps = Add(std::make_unique<mu::maptool::MapsPanel>(*list, opening));
        layers = Add(std::make_unique<mu::maptool::LayersPanel>(opening, view));
    }

    // Gives a panel to the shell, and where it is from then on.
    template <typename Panel>
    const Panel* Add(std::unique_ptr<Panel> panel) {
        const Panel* const kept = panel.get();
        const auto added = shell->AddPanel(Panel::kEntry, std::move(panel));
        REQUIRE_MESSAGE(added.has_value(), (added ? "" : added.error().message));
        return kept;
    }

    // What the server said, as the tick gives it to the world.
    void Apply(std::initializer_list<mu::world::WorldEvent> events) {
        for (const mu::world::WorldEvent& event : events) {
            world.Apply(event);
        }
    }

    // A frame of the tools: the readings that ended, the map of the session, what is chosen and gone, and
    // then the panels, into the overlay.
    void Frame() { Frame(targetSize); }
    void Frame(nexum::platform::PixelSize size) {
        static_cast<void>(cache.workers->Poll());
        session.FollowWorld();
        choice->DropGone(opening.Asked(), *seenWorld);
        places.SetAlpha(alpha);
        shell->BeginFrame(size, viewer_shell::kShellFrame);
        shell->DrawTools();
        const auto drawn = shell->EndFrame(textures, overlay);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
    }

    void Frames(int count) {
        for (int frame = 0; frame < count; ++frame) {
            Frame();
        }
    }

    // Opens a map, and frames until its reading ended and the shell settled.
    void Open(mu::assets::AttributeGridNumbers map) {
        opening.Open(map);
        WaitForTheMap();
    }

    void WaitForTheMap() {
        cache.PollUntil([this] { return opening.Asked().state != mu::maptool::AskedMapState::Reading; });
        Frames(viewer_shell::kSettledFrames);
    }

    // Frames until the map that the session asks for was read, or refused, and the shell settled.
    void WaitForTheSession() {
        Frame();
        WaitForTheMap();
    }

    void WaitForTheList() {
        cache.PollUntil([this] { return list->State() != mu::maptool::MapListState::Reading; });
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] std::string ShownText() { return viewer_shell::TextShownBy(*shell, targetSize); }

    // The same, line by line, without the spaces around each one, with the pointer over the menu, where the
    // line under the map says no cell: a line about a cell is then one of the Inspector.
    [[nodiscard]] std::vector<std::string> ShownLines() {
        PointAt(kOverTheMenu);
        std::string text = ShownText();
        std::erase(text, '\r');
        // ImGui writes the title of a window right after the last text of the window before it, and the panel
        // Map comes after the Inspector.
        if (const std::size_t title = text.find("Mapa\n"); title != std::string::npos) {
            text.insert(title, "\n");
        }
        std::vector<std::string> lines;
        std::istringstream shown(text);
        for (std::string line; std::getline(shown, line);) {
            const std::size_t first = line.find_first_not_of(' ');
            const std::size_t last = line.find_last_not_of(' ');
            if (first != std::string::npos) {
                lines.push_back(line.substr(first, last - first + 1));
            }
        }
        return lines;
    }

    // Gives an event of the window to the shell, and then a frame, in which ImGui takes it.
    void Give(const nexum::platform::Event& event) {
        static_cast<void>(shell->OnEvent(event));
        Frame();
    }

    void PointAt(Vec2 place) { Give(viewer_shell::PointerAt(place)); }

    // Turns the wheel by `steps` with the pointer at `place`.
    void TurnWheel(Vec2 place, float steps) {
        PointAt(place);
        nexum::platform::Event event = viewer_setup::WheelEvent(steps);
        event.pointer = place;
        Give(event);
    }

    void Press(Vec2 place, MouseButton button = MouseButton::Left) {
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, button));
    }
    void LetGo(Vec2 place, MouseButton button = MouseButton::Left) {
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place, button));
    }

    // Presses the button at `place`, and lets it go there.
    void Click(Vec2 place, MouseButton button = MouseButton::Left) {
        PointAt(place);
        Press(place, button);
        LetGo(place, button);
    }

    // Presses the button at `from`, moves the pointer to `to` in two motions and lets the button go there.
    void Drag(Vec2 from, Vec2 to, MouseButton button = MouseButton::Left) {
        PointAt(from);
        Press(from, button);
        PointAt(from + ((to - from) * 0.5F));
        PointAt(to);
        LetGo(to, button);
    }

    // What the GPU draws of the last frame of the tools, over a black scene.
    [[nodiscard]] nexum::core::Image Picture() {
        const auto drawn = target.DrawScene(nexum::render::SceneList(), meshes, textures, overlay);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        return Require(target.ReadImage());
    }
};

} // namespace map_shell
