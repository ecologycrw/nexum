#pragma once

// The shell of the tests of the panels of the map tool, only in the development build: a cache in memory
// (MapTestCache.hpp), the opening of its maps, the view of one, and a shell with the panel Map in its center,
// and, for the tests that ask for them, the list of the maps and the panels Maps and Layers at its left,
// drawn by the GPU into a target without a window. The tests give the shell the events that the platform
// would send, read the text that the panels show (ViewerShell.hpp) and look at the pixels that the GPU drew.

#include <doctest/doctest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/MapTool/LayersPanel.hpp"
#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPanel.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/MapsPanel.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "MapTestCache.hpp"
#include "ViewerSetup.hpp"
#include "ViewerShell.hpp"

namespace map_shell {

using nexum::core::Vec2;
using nexum::platform::EventKind;

inline constexpr nexum::platform::PixelSize kTarget{.width = 640, .height = 480};
// The target with the panels at the left, as large as the one of the scene of proof of the slice.
inline constexpr nexum::platform::PixelSize kTargetOfAllPanels{.width = 1280, .height = 768};
// The atlas of the letters of ImGui, the image of the map, and some room.
inline constexpr std::uint32_t kStoreRoom = 8;

template <typename Value>
[[nodiscard]] Value Require(nexum::core::Result<Value> result) {
    REQUIRE_MESSAGE(result.has_value(), (result ? "" : result.error().message));
    return std::move(*result);
}

// Whether the list of the panel Maps has a cache to read.
enum class ListOfMaps : std::uint8_t { OfTheCache, WithoutACache };

struct MapShell {
    map_test_cache::OpenCache cache;
    nexum::platform::PixelSize targetSize;
    nexum::platform::VideoSystem video = Require(nexum::platform::VideoSystem::Start());
    nexum::render::GpuDevice device =
        Require(nexum::render::GpuDevice::Create(video, nexum::render::GpuDeviceOptions{}));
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
    // Only with the panels at the left.
    std::unique_ptr<mu::maptool::MapList> list;
    const mu::maptool::MapsPanel* maps = nullptr;
    const mu::maptool::LayersPanel* layers = nullptr;
    // The panels go with the shell, before what they point to.
    std::unique_ptr<nexum::authoring::ToolShell> shell =
        std::make_unique<nexum::authoring::ToolShell>(shellLog);

    // The files of the cache, of which the reading of `held` waits for the gate of the cache.
    explicit MapShell(std::vector<map_test_cache::CacheFile> files, std::string_view held = {},
                      std::uint32_t storeRoom = kStoreRoom, nexum::platform::PixelSize target = kTarget)
        : cache(std::move(files), held), targetSize(target),
          textures(Require(nexum::render::TextureStore::Create(device, storeRoom))) {
        Add(std::make_unique<mu::maptool::MapPanel>(opening, view, textures, cache.log));
    }

    // The same with the list of the maps, whose reading starts here, and the panels Maps and Layers.
    MapShell(std::vector<map_test_cache::CacheFile> files, ListOfMaps listed, std::string_view held = {})
        : MapShell(std::move(files), held, kStoreRoom, kTargetOfAllPanels) {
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

    // A frame of the tools: the readings that ended, and then the panels, into the overlay.
    void Frame() { Frame(targetSize); }
    void Frame(nexum::platform::PixelSize size) {
        static_cast<void>(cache.workers->Poll());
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

    void WaitForTheList() {
        cache.PollUntil([this] { return list->State() != mu::maptool::MapListState::Reading; });
        Frames(viewer_shell::kSettledFrames);
    }

    [[nodiscard]] std::string ShownText() { return viewer_shell::TextShownBy(*shell, targetSize); }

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

    // Presses the left button at `place`, and lets it go there.
    void Click(Vec2 place) {
        PointAt(place);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, place));
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, place));
    }

    // Presses the left button at `from`, moves the pointer to `to` in two motions and lets the button go
    // there.
    void Drag(Vec2 from, Vec2 to) {
        PointAt(from);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonPressed, from));
        PointAt(from + ((to - from) * 0.5F));
        PointAt(to);
        Give(viewer_shell::ButtonAt(EventKind::MouseButtonReleased, to));
    }

    // What the GPU draws of the last frame of the tools, over a black scene.
    [[nodiscard]] nexum::core::Image Picture() {
        const auto drawn = target.DrawScene(nexum::render::SceneList(), meshes, textures, overlay);
        REQUIRE_MESSAGE(drawn.has_value(), (drawn ? "" : drawn.error().message));
        return Require(target.ReadImage());
    }
};

} // namespace map_shell
