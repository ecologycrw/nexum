#pragma once

// The model viewer of the authoring mode in a window, only in the development build (the plan of slice 4, "O
// visualizador"): MuClient --authoring --cache FOLDER [--model NAME] [--textures NAME]... The viewer reads
// only the converted cache (INV-08), mounted in the VFS before the window opens. Without --model, it opens
// without a model (CA-13 of slice 5). Since slice 5, the window shows the tools of the viewer over its scene
// (Mu/Viewer/ViewerTools.hpp), which take the input first, with the arrangement of their windows kept in the
// user folder of the program (CA-08 and CA-10 of slice 5). Since slice 6, the folder data next to the
// program, which the build copies from Games/MuOnline/Data, is mounted under the cache, and the viewer reads
// the data file of the characters from it before the first frame (Mu/Viewer/CharactersFile.hpp). Since slice
// 8, what every tool does with its window is in the window of the tools (ToolWindow.hpp), and with its files,
// in the files of the tools (ToolFiles.hpp).

#include <cstdint>
#include <memory>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Mu/Viewer/ViewerTools.hpp"
#include "Nexum/Assets/ModelLoader.hpp"
#include "Nexum/Assets/Vfs.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Jobs/JobSystem.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"
#include "ToolFiles.hpp"
#include "ToolWindow.hpp"

namespace mu::app {

// The viewer in the log.
inline constexpr ToolName kViewerTool{.category = {"viewer"}, .name = "the viewer"};

// Mounts the folder of --cache in a VFS (OpenToolCache) and, with --model, checks that the model is there, so
// a name that does not exist ends the client before the window opens (the plan of slice 4, "O visualizador").
// Refuses, with the reason, what OpenToolCache refuses and a model of --model that the cache does not have.
[[nodiscard]] nexum::core::Result<std::unique_ptr<nexum::assets::Vfs>>
OpenViewerCache(const ClientOptions& options, nexum::debug::Logger& log);

// The model viewer as the platform runs it: a frame of the tools and of the viewer, drawn into the window,
// whose title the viewer gives once.
class ViewerApp final : public nexum::platform::Application {
public:
    // The size of the drawing area of the window when it opens, in points.
    static constexpr std::uint32_t kWindowWidth = 960;
    static constexpr std::uint32_t kWindowHeight = 720;

    // Opens the window of the tools (ToolWindow::Open), starts the workers, the viewer, its tools, which read
    // their arrangement, and, with --model, the loading of the model. The first frame shows the window.
    // `cache` is the VFS of OpenViewerCache. `log` must outlive the client.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<ViewerApp>>
    Create(const ClientOptions& options, std::unique_ptr<nexum::assets::Vfs> cache,
           nexum::debug::Logger& log);

    ViewerApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log);
    ViewerApp(const ViewerApp&) = delete;
    ViewerApp& operator=(const ViewerApp&) = delete;
    ViewerApp(ViewerApp&&) = delete;
    ViewerApp& operator=(ViewerApp&&) = delete;
    // After the last frame, however the program ended, the log gets the summary of the times of all the
    // frames (ModelViewer::WriteRunSummary), and the window keeps the arrangement of the tools, outside the
    // frames (INV-06); a writing that fails only writes a warning, and the exit code stays.
    ~ViewerApp() override;

    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

    // The window, for the tests, which send events to it.
    [[nodiscard]] ToolWindow& Window() noexcept { return m_window; }

private:
    // Mounts the folder data next to the program and reads the data of the characters, then starts the
    // workers, the loader, the viewer and its tools, which point to the parts of the client, so they start
    // once the parts are in their place; the tools read their arrangement before the first frame (INV-06).
    // Then opens the model of --model.
    [[nodiscard]] nexum::core::Result<void> Start(const ClientOptions& options);
    // Draws the scene of the viewer, with the tools over it, into the window, and writes to the log the first
    // frame that draws the model.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome> Draw();
    // Waits until the next tick is due, after a frame the window did not show; `frameStart` is the monotonic
    // time at the start of the frame.
    void WaitForNextTick(nexum::time::Seconds frameStart);

    nexum::debug::Logger* m_log;
    // The first part to start and the last to stop: the others draw into it, and keep their meshes and
    // textures in its stores.
    ToolWindow m_window;
    // What the workers read; they stop before it goes. The cache over the folder data next to the program.
    std::unique_ptr<nexum::assets::Vfs> m_vfs;
    // The data of the characters and of the monsters, read once in Start, before the first frame, or why
    // there is none, kept for the panels Characters and Monsters of the tools, which point to it.
    nexum::core::Result<characters::CharactersData> m_characters =
        nexum::core::MakeError("the data of the characters was not read yet");
    std::unique_ptr<nexum::jobs::JobSystem> m_workers;
    // The loader gives the model back to the stores, and the viewer gives it back to the loader: the viewer
    // goes first.
    std::unique_ptr<nexum::assets::ModelLoader> m_loader;
    std::unique_ptr<viewer::ModelViewer> m_viewer;
    // The tools point to the viewer and give their textures back to the store, so they go before both.
    std::unique_ptr<viewer::ViewerTools> m_tools;
    // Whether a frame drew the model, so the log says it once.
    bool m_modelDrawn = false;
    // Started after the window and the GPU, so the first frame counts only the end of the start (Start): the
    // data, the workers and the tools.
    nexum::time::MonotonicClock m_clock;
};

} // namespace mu::app
