#pragma once

// The map tool of the authoring mode in a window, only in the development build (the plan of slice 8, "A
// ferramenta do mapa"): MuClient --authoring --map --cache FOLDER. It opens in the window of the tools
// (ToolWindow.hpp), reads the same files as the model viewer (ToolFiles.hpp) and shows the panels of the map
// tool (Mu/MapTool/MapTools.hpp), with the arrangement of their windows in a file of its own, over the ground
// of the open map in 3D, which is the scene of the window. With --connect or --replay, its frames also run
// the session (ClientSession.hpp), and the panels show the character and the objects around it; without them,
// the panels get a view of the world that stays empty. With --walk, the character of a live session goes
// around by itself (Mu/MapTool/WalkRound.hpp). With --at, the camera starts over a cell of the map.

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include "ClientSession.hpp"
#include "Mu/App/ClientOptions.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Foundation/TickReports.hpp"
#include "Mu/MapTool/MapTools.hpp"
#include "Mu/MapTool/WalkRound.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "Nexum/Time/TickClock.hpp"
#include "ToolFiles.hpp"
#include "ToolWindow.hpp"

namespace mu::app {

// The map tool in the log.
inline constexpr ToolName kMapTool{.category = {"map"}, .name = "the map tool"};

// The map tool as the platform runs it: a frame of the tools, the steps of the session, and what the workers
// read.
class MapApp final : public nexum::platform::Application {
public:
    // The size of the drawing area of the window when it opens, in points: the one that the arrangement of
    // the tool was chosen for (Mu/MapTool/MapArrangement.hpp).
    static constexpr std::uint32_t kWindowWidth = 1280;
    static constexpr std::uint32_t kWindowHeight = 768;

    // Opens the window of the tools (ToolWindow::Open) and starts the workers and the tools, which read their
    // arrangement and ask for the list of the maps. The first frame shows the window. A cache without maps,
    // without an index or with one that is not valid leaves the window open, with the reason in the panels
    // and in the log. The session, when there is one, starts last. `cache` is the VFS of OpenToolCache. `log`
    // must outlive the client.
    //
    // The end of the session leaves the window open, with the world as the session left it and, in the panel
    // "Em volta", the state and the reason: whoever watches it closes it, and the exit code is then the one
    // of the session (ClientSession::End). With --frames or --world-seconds, which ask the program to end by
    // itself, the end of the session ends it too, as in the foundation screen.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<MapApp>>
    Create(const ClientOptions& options, std::unique_ptr<nexum::assets::Vfs> cache, ClientSession session,
           nexum::debug::Logger& log);

    MapApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, ClientSession session,
           bool endsWithSession, nexum::debug::Logger& log);
    MapApp(const MapApp&) = delete;
    MapApp& operator=(const MapApp&) = delete;
    MapApp(MapApp&&) = delete;
    MapApp& operator=(MapApp&&) = delete;
    // After the last frame, however the program ended, the log gets the summary of the times of all the
    // frames (TickReports::WriteRunSummary), also of those that came after the end of the session, and of the
    // work of the processor on them (ToolWindow::WriteProcessorTimes), and the window keeps the arrangement
    // of the tools, outside the frames (INV-06); a writing that fails only writes a warning, and the exit
    // code stays.
    ~MapApp() override;

    // A frame at the time of the clock of the program, drawn into the window.
    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

    // Draws a scene with the tools over it, and says what happened to the frame, as ToolWindow::Draw does.
    using FrameDrawing = std::function<nexum::core::Result<nexum::render::FrameOutcome>(
        const nexum::render::SceneList& scene, const nexum::render::OverlayList& tools)>;

    // The whole frame of Iterate, with its time given: at `now`, `frameTime` after the one before. The test
    // of the memory of the frames (INV-13) runs the frames of the program with it, at the times that it
    // chooses, and with `draw` in place of the drawing into the window: with the two frames that a window
    // leaves waiting for the GPU, what SDL asks for depends on the speed of the GPU
    // (Nexum/Render/OffscreenTarget.hpp).
    [[nodiscard]] nexum::platform::AppStatus Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime);
    [[nodiscard]] nexum::platform::AppStatus Frame(nexum::time::Seconds now, nexum::time::Seconds frameTime,
                                                   const FrameDrawing& draw);

    // The panels and the window, for the tests, which read what the panels show, send events to the window
    // and draw with its stores.
    [[nodiscard]] maptool::MapTools& Tools() noexcept { return *m_tools; }
    [[nodiscard]] ToolWindow& Window() noexcept { return m_window; }

private:
    // Reads the data of the characters, then starts the workers, the tools, which point to the parts of the
    // client, so they start once the parts are in their place, and the session.
    [[nodiscard]] nexum::core::Result<void> Start(const ClientOptions& options);
    // The steps of the frame that belong to the session, while it runs (docs/ARCHITECTURE.md, "O quadro"):
    // its events, without applying them, and its wall clocks.
    void RunNetwork(nexum::time::Seconds now);
    // Gives the client of the session a copy of the map of the character, once it is open.
    void GiveMapOfHero();
    // The ticks of the frame, each of which runs the client of the session, with the next order of the round
    // of --walk right before it. They go on after the end of the session, when no event comes and no command
    // leaves, so the character ends the step that it was on.
    void RunTicks(nexum::time::Seconds now, nexum::time::Seconds frameTime);
    // Draws the ground at `now`, with the tools over it, with `draw`, and writes to the log the first frame
    // that shows each map opened, and the first one that shows its ground.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome> Draw(nexum::time::Seconds now,
                                                                        const FrameDrawing& draw);
    void WriteFirstFrames();
    // Ends the session when it is over, and gives what the program does: it ends with the session when the
    // command line said when to end, and stays open when it did not.
    [[nodiscard]] nexum::platform::AppStatus CheckSession(nexum::time::Seconds now);
    // Ends the client with this status, and the session with it, when it did not end before.
    [[nodiscard]] nexum::platform::AppStatus End(nexum::platform::AppStatus status);

    nexum::debug::Logger* m_log;
    // The first part to start and the last to stop: the others keep their textures in its store.
    ToolWindow m_window;
    // What the workers read; they stop before it goes. The cache over the folder data next to the program.
    std::unique_ptr<nexum::assets::Vfs> m_vfs;
    // The data of the monsters, whose names the panels show, read once in Start, or why there is none.
    nexum::core::Result<characters::CharactersData> m_characters =
        nexum::core::MakeError("the data of the characters was not read yet");
    // The world of the tools without a session: nothing changes it.
    world::WorldView m_emptyWorld;
    // The tools show its world and the state of its server.
    ClientSession m_session;
    // The round of --walk over the client of the session, or nothing without the option.
    std::optional<maptool::WalkRound> m_round;
    // Whether the end of the session ends the program: with --frames or --world-seconds.
    bool m_endsWithSession;
    // They stop after the tools, and wait for a reading that did not end.
    std::unique_ptr<nexum::jobs::JobSystem> m_workers;
    // The tools point to all the parts above, so they go first.
    std::unique_ptr<maptool::MapTools> m_tools;
    nexum::time::TickClock m_ticks;
    // The ticks and the times of the frames in the log. The clock of the program starts with it, at 0.
    foundation::TickReports m_reports;
    // The ground, under the panels (maptool::MapTools::FillScene).
    nexum::render::SceneList m_scene;
    // The openings of the last map whose first frame the log has, and of the last one whose ground the log
    // has (maptool::AskedMap::opening).
    std::uint64_t m_openingInLog = 0;
    std::uint64_t m_groundInLog = 0;
    // Started after the window and the GPU, so the first frame counts only the end of the start (Start): the
    // data, the workers and the tools.
    nexum::time::MonotonicClock m_clock;
};

} // namespace mu::app
