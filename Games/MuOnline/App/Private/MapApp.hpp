#pragma once

// The map tool of the authoring mode in a window, only in the development build (the plan of slice 8, "A
// ferramenta do mapa"): MuClient --authoring --map --cache FOLDER. It opens in the window of the tools
// (ToolWindow.hpp), reads the same files as the model viewer (ToolFiles.hpp) and shows the panels of the map
// tool (Mu/MapTool/MapTools.hpp), with the arrangement of their windows in a file of its own. It has no
// session yet: the panels get a view of the world that stays empty.

#include <cstdint>
#include <memory>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ToolFiles.hpp"
#include "ToolWindow.hpp"

namespace mu::app {

// The map tool in the log.
inline constexpr ToolName kMapTool{.category = {"map"}, .name = "the map tool"};

// The map tool as the platform runs it: a frame of the tools, and what the workers read.
class MapApp final : public nexum::platform::Application {
public:
    // The size of the drawing area of the window when it opens, in points: the one that the arrangement of
    // the tool was chosen for (Mu/MapTool/MapArrangement.hpp).
    static constexpr std::uint32_t kWindowWidth = 1280;
    static constexpr std::uint32_t kWindowHeight = 768;

    // Opens the window of the tools (ToolWindow::Open) and starts the workers and the tools, which read their
    // arrangement and ask for the list of the maps. The first frame shows the window. A cache without maps,
    // without an index or with one that is not valid leaves the window open, with the reason in the panels
    // and in the log. `cache` is the VFS of OpenToolCache. `log` must outlive the client.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<nexum::platform::Application>>
    Create(const ClientOptions& options, std::unique_ptr<nexum::assets::Vfs> cache,
           nexum::debug::Logger& log);

    MapApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log);
    MapApp(const MapApp&) = delete;
    MapApp& operator=(const MapApp&) = delete;
    MapApp(MapApp&&) = delete;
    MapApp& operator=(MapApp&&) = delete;
    // After the last frame, the window keeps the arrangement of the tools, outside the frames (INV-06); a
    // writing that fails only writes a warning, and the exit code stays.
    ~MapApp() override;

    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

private:
    // Reads the data of the characters, then starts the workers and the tools, which point to the parts of
    // the client, so they start once the parts are in their place.
    [[nodiscard]] nexum::core::Result<void> Start(const ClientOptions& options);
    // Draws the tools into the window, and writes to the log the first frame that shows each map opened.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome> Draw();
    // Waits for the rest of a tick, after a frame the window did not show; `frameStart` is the monotonic time
    // at the start of the frame.
    void WaitForTheRestOfATick(nexum::time::Seconds frameStart);

    nexum::debug::Logger* m_log;
    // The first part to start and the last to stop: the others keep their textures in its store.
    ToolWindow m_window;
    // What the workers read; they stop before it goes. The cache over the folder data next to the program.
    std::unique_ptr<nexum::assets::Vfs> m_vfs;
    // The data of the monsters, whose names the panels show, read once in Start, or why there is none.
    nexum::core::Result<characters::CharactersData> m_characters =
        nexum::core::MakeError("the data of the characters was not read yet");
    // Without a session, nothing changes it.
    world::WorldView m_world;
    // They stop after the tools, and wait for a reading that did not end.
    std::unique_ptr<nexum::jobs::JobSystem> m_workers;
    // The tools point to all the parts above, so they go first.
    std::unique_ptr<maptool::MapTools> m_tools;
    // The panels cover the window: under them there is only the background, the one of the viewer.
    nexum::render::SceneList m_scene{viewer::kBackground};
    // The opening of the last map whose first frame the log has (maptool::AskedMap::opening).
    std::uint64_t m_openingInLog = 0;
    // Started last, so the first frame does not count the time the client took to start.
    nexum::time::MonotonicClock m_clock;
};

} // namespace mu::app
