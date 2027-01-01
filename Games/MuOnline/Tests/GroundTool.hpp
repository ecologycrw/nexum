#pragma once

// The map tool whole (Mu/MapTool/MapTools.hpp), with the ground in 3D, over a cache that the tests write
// (GroundTestCache.hpp), with and without a session, drawn by the GPU into a target without a window and used
// as the platform would use it, for the tests of the panel of the ground (GroundPanelTest.cpp) and of the
// mouse over it (GroundMouseTest.cpp), only in the development build.

#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/CacheIndex.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

#include "GpuOfTests.hpp"
#include "GroundOfTests.hpp"
#include "GroundOnGpu.hpp"
#include "GroundTestCache.hpp"
#include "MapShell.hpp"
#include "MapTestCache.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"
#include "WalkingWorld.hpp"
#include "WorldEvents.hpp"

namespace ground_tool {

using ground_of_tests::Taken;
using ground_test_cache::FilesOf;
using ground_test_cache::MapOfCache;
using ground_test_cache::PlainMap;
using ground_test_cache::PlainTexture;
using map_test_cache::CacheFile;
using map_test_cache::OpenCache;
using mu::assets::AttributeGridNumbers;
using mu::ground::AskedGroundState;
using mu::maptool::MapTools;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::platform::EventKind;
using nexum::platform::MouseButton;
using nexum::platform::PixelSize;
using nexum::render::ClipRect;
using nexum::time::Seconds;
using walking_world::WalkingWorld;

inline constexpr PixelSize kTarget = map_shell::kTargetOfAllPanels;
inline constexpr nexum::gridrpg::GridSize kSmall{.columns = 40, .rows = 48};
inline constexpr mu::world::Cell kHeroCell{128, 128};

[[nodiscard]] inline AttributeGridNumbers MapOf(std::uint32_t folder) {
    return {.folder = folder, .grid = folder};
}

// A map with hills, four textures in patches of a few cells and a light that is not the same everywhere, so
// each place of it has a picture of its own.
[[nodiscard]] inline MapOfCache HillyMap(std::uint32_t folder, nexum::gridrpg::GridSize size) {
    MapOfCache map = PlainMap(folder, size);
    constexpr std::array<Rgba8, 4> kColors{{{.r = 200, .g = 60, .b = 50, .a = 255},
                                            {.r = 70, .g = 190, .b = 60, .a = 255},
                                            {.r = 60, .g = 80, .b = 210, .a = 255},
                                            {.r = 210, .g = 200, .b = 70, .a = 255}}};
    map.textures.clear();
    for (std::size_t number = 0; number < kColors.size(); ++number) {
        map.textures.push_back(PlainTexture(static_cast<std::uint8_t>(number), 4, kColors.at(number)));
    }
    for (std::int32_t y = 0; y < size.rows; ++y) {
        for (std::int32_t x = 0; x < size.columns; ++x) {
            const std::size_t place = size.PlaceOf({.x = x, .y = y});
            map.lower[place] = static_cast<std::uint8_t>(((x / 3) + ((y / 2) * 3) + (x * y / 40)) % 4);
            map.heights[place] = 165.0F + (60.0F * std::sin(static_cast<float>(x) * 0.7F)) +
                                 (45.0F * std::cos(static_cast<float>(y) * 0.5F));
            const auto shade = static_cast<std::uint8_t>(150 + (((x * 5) + (y * 3)) % 100));
            map.light.At(static_cast<std::uint32_t>(x), static_cast<std::uint32_t>(size.rows - 1 - y)) = {
                .r = shade, .g = shade, .b = shade, .a = 255};
        }
    }
    return map;
}

// The files of several maps, with the index that lists the grids of these folders.
[[nodiscard]] inline std::vector<CacheFile> CacheOf(const std::vector<std::vector<CacheFile>>& maps,
                                                    const std::vector<std::uint32_t>& folders) {
    std::vector<std::pair<nexum::assets::CacheResultKind, std::string>> grids;
    for (const std::uint32_t folder : folders) {
        grids.emplace_back(nexum::assets::CacheResultKind::CellField, map_test_cache::PathOf(MapOf(folder)));
    }
    std::vector<CacheFile> files{map_test_cache::IndexFile(grids)};
    for (const std::vector<CacheFile>& map : maps) {
        std::ranges::copy(map, std::back_inserter(files));
    }
    return files;
}

[[nodiscard]] inline std::vector<CacheFile> OneMap() {
    return CacheOf({FilesOf(HillyMap(1, kSmall))}, {1});
}

[[nodiscard]] inline std::vector<CacheFile> OneLargeMap() {
    return CacheOf({FilesOf(HillyMap(1, ground_of_tests::kMapSize))}, {1});
}

// Whether the tool has the ground, or only the map seen from above, as before the ground existed.
enum class Center : std::uint8_t { GroundAndMap, OnlyMap };

// The tool without a window, as MuClient runs it.
struct Tool {
    OpenCache cache;
    std::shared_ptr<gpu_of_tests::Gpu> gpu = gpu_of_tests::OpenGpu();
    nexum::render::MeshStore meshes = Taken(nexum::render::MeshStore::Create(gpu->device, 1));
    nexum::render::TextureStore textures = Taken(nexum::render::TextureStore::Create(gpu->device, 33));
    nexum::render::GroundStore grounds =
        Taken(nexum::render::GroundStore::Create(gpu->device, mu::ground::kGroundRoom));
    nexum::render::OffscreenTarget target = Taken(nexum::render::OffscreenTarget::Create(
        gpu->device, {.width = kTarget.width, .height = kTarget.height}));
    nexum::test_support::MemoryLogSink worldSink;
    nexum::debug::Logger worldLog{worldSink};
    mu::world::WorldView emptyWorld{worldLog};
    nexum::core::Result<mu::characters::CharactersData> characters =
        nexum::core::MakeError("the test has no data of the characters");
    std::unique_ptr<MapTools> tools;
    PixelSize size = kTarget;
    float alpha = 1.0F;

    // The reading of `held` waits for the gate of the cache; an empty name holds none.
    explicit Tool(std::vector<CacheFile> files, WalkingWorld* session = nullptr, std::string_view held = {},
                  Center center = Center::GroundAndMap)
        : cache(std::move(files), held) {
        mu::maptool::SessionInView shown{.world = &emptyWorld};
        if (session != nullptr) {
            shown = {
                .server = &session->server, .world = &session->client.View(), .client = &session->client};
        }
        const mu::maptool::ToolsOnGpu stores{.textures = &textures,
                                             .grounds = center == Center::OnlyMap ? nullptr : &grounds};
        tools = std::make_unique<MapTools>(*cache.workers, &cache.vfs, shown, characters, stores, cache.log);
    }

    // The steps of a frame of the program that belong to the tools.
    void Frame() {
        const auto drawn = tools->Frame(size, viewer_shell::kShellFrame, alpha);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        static_cast<void>(cache.workers->Poll());
        tools->SendGround();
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

    [[nodiscard]] AskedGroundState State() const { return tools->Ground()->state; }

    // Until the ground of this map is there, or refused.
    void WaitForTheGround(std::uint32_t folder = 1) {
        FramesUntil([this, folder] {
            return tools->Ground()->map == MapOf(folder) &&
                   (State() == AskedGroundState::Ready || State() == AskedGroundState::Refused);
        });
    }

    void Give(const nexum::platform::Event& event) {
        static_cast<void>(tools->OnEvent(event));
        Frame();
    }

    void Point(Vec2 place) { Give(viewer_shell::PointerAt(place)); }

    void Click(Vec2 place, MouseButton button = MouseButton::Left) {
        Point(place);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place, button));
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place, button));
    }

    void Click(const std::optional<Vec2>& place) {
        REQUIRE(place.has_value());
        Click(*place);
    }

    void Drag(Vec2 from, Vec2 to, MouseButton button = MouseButton::Left) {
        Point(from);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, from, button));
        Point(from + ((to - from) * 0.5F));
        Point(to);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, to, button));
    }

    // Turns the wheel, and lets the camera get to where it goes.
    void TurnWheel(Vec2 place, float steps) {
        Point(place);
        nexum::platform::Event event = viewer_setup::WheelEvent(steps);
        event.pointer = place;
        Give(event);
        for (int tick = 0; tick < 60; ++tick) {
            tools->Tick();
        }
        Frame();
    }

    void OpenFromTheList(std::size_t line) { Click(tools->Maps().LineMiddle(line)); }

    [[nodiscard]] ClipRect Area() const {
        const auto area = tools->Shell().SceneArea();
        REQUIRE(area.has_value());
        return *area;
    }

    [[nodiscard]] Vec2 MiddleOfArea() const {
        const ClipRect area = Area();
        return {static_cast<float>(area.x) + (static_cast<float>(area.width) / 2.0F),
                static_cast<float>(area.y) + (static_cast<float>(area.height) / 2.0F)};
    }

    // The place of the eye, which changes with every move of the camera.
    [[nodiscard]] DVec3 Eye() const {
        REQUIRE(tools->Sight().has_value());
        return tools->Sight()->camera.Eye();
    }

    // The height of the ground at a point of the map, in cells.
    [[nodiscard]] float HeightAt(Vec2 point) const {
        REQUIRE(tools->Ground()->ground.has_value());
        return tools->Ground()->ground->heights.HeightAt(point * 100.0F);
    }

    [[nodiscard]] std::string ShownText() const { return viewer_shell::TextShownBy(tools->Shell(), kTarget); }

    [[nodiscard]] Image Draw(const nexum::render::SceneList& scene) {
        const auto drawn = target.DrawScene(scene, meshes, textures, grounds, tools->Overlay());
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        return Taken(target.ReadImage());
    }

    // What the window would show `now` after the program started.
    [[nodiscard]] Image Picture(Seconds now = Seconds{0.0}) {
        nexum::render::SceneList scene;
        tools->FillScene(scene, now);
        return Draw(scene);
    }
};

// The place of the tab of the panel Map: after the button of the menu of the window and the tab "Chão", which
// has its text, its button and the paddings.
[[nodiscard]] inline Vec2 TabOfTheMap(const Tool& tool) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const float left = static_cast<float>(tool.Area().x) - style.WindowPadding.x;
    const float height = ImGui::GetFrameHeight();
    const float tabOfTheGround = ImGui::CalcTextSize("Chão").x + (2.0F * style.FramePadding.x) +
                                 style.ItemInnerSpacing.x + ImGui::GetFontSize();
    return {left + height + tabOfTheGround + style.FramePadding.x + (ImGui::CalcTextSize("Mapa").x / 2.0F),
            height * 1.5F};
}

// Puts the character and a monster in the world, on this map of the server.
inline void Enter(WalkingWorld& walks, std::uint16_t map = 0) {
    mu::world::HeroLoaded hero = world_events::Hero();
    hero.map = map;
    hero.position = kHeroCell;
    walks.Tick({hero, world_events::Player(world_events::kHero, "test0Dk", kHeroCell),
                world_events::Monster(world_events::kMonster, 14, {134, 130})});
}

// Where the character is between the last two ticks, by the walk of the client, and not by the tools.
[[nodiscard]] inline Vec2 PlaceOfHero(const WalkingWorld& walks, float alpha) {
    const auto* const walk = walks.client.WalkOf(world_events::kHero);
    REQUIRE(walk != nullptr);
    const Vec2 from = walking_world::MiddleOf(walk->PositionBefore());
    return from + ((walking_world::MiddleOf(walk->Position()) - from) * alpha);
}

} // namespace ground_tool
