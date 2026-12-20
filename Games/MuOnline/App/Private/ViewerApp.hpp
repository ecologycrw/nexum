#pragma once

// The model viewer of the authoring mode in a window, only in the development build (the plan of slice 4, "O
// visualizador"): MuClient --authoring --cache FOLDER [--model NAME] [--textures NAME]... The viewer reads
// only the converted cache (INV-08), mounted in the VFS before the window opens. Without --model, it opens
// without a model (CA-13 of slice 5). Since slice 5, the window shows the tools of the viewer over its scene
// (Mu/Viewer/ViewerTools.hpp), which take the input first, with the arrangement of their windows kept in the
// user folder of the program (CA-08 and CA-10 of slice 5). Since slice 6, the folder data next to the
// program, which the build copies from Games/MuOnline/Data, is mounted under the cache, and the viewer reads
// the data file of the characters from it before the first frame (Mu/Viewer/CharactersFile.hpp).

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>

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
#include "Nexum/Platform/SdlLogRoute.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/MonotonicClock.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::app {

// Mounts the folder of --cache in a VFS, listing its files once, and, with --model, checks that the model is
// there, so a name that does not exist ends the client before the window opens (the plan of slice 4, "O
// visualizador"). Writes to the log what the listing did not follow. Refuses, with the reason: a folder that
// cannot be listed, a cache that the VFS cannot mount, and a model of --model that it does not have. The
// options went through ParseClientOptions, with --authoring and --cache.
[[nodiscard]] nexum::core::Result<std::unique_ptr<nexum::assets::Vfs>>
OpenViewerCache(const ClientOptions& options, nexum::debug::Logger& log);

// Mounts the folder data next to the program in `vfs`, under the cache that `vfs` may have, and reads the
// data of the characters from it (Mu/Viewer/CharactersFile.hpp), before the first frame (INV-06): the window
// reads them into the VFS of its cache, and the capture with the tools into a VFS of its own (CA-13 of slice
// 6). Writes to the log how many actions, classes, monster models and monsters the data have, or, as a
// warning, why there are none. Returns the data, or why there are none, for the panels Characters and
// Monsters: a folder of the program that the system cannot give, a folder data that cannot be opened or
// mounted, and the refusals of ReadCharactersFile.
[[nodiscard]] nexum::core::Result<characters::CharactersData> ReadDataOfCharacters(nexum::assets::Vfs& vfs,
                                                                                   nexum::debug::Logger& log);

// What the viewer needs to draw into its window, in the order it starts: the GPU before the window, as in the
// foundation screen (FoundationApp.hpp). It stops in the reverse order: the window target and the stores
// before the window, the device before the video system, and the route of the SDL messages last.
struct ViewerParts {
    std::unique_ptr<nexum::platform::SdlLogRoute> sdlLog;
    nexum::platform::VideoSystem video;
    nexum::render::GpuDevice device;
    nexum::platform::Window window;
    nexum::render::MeshStore meshes;
    nexum::render::TextureStore textures;
    nexum::render::WindowTarget target;
};

// The model viewer as the platform runs it: a frame of the tools and of the viewer, drawn into the window,
// whose title the viewer gives once.
class ViewerApp final : public nexum::platform::Application {
public:
    // The size of the drawing area of the window when it opens, in points.
    static constexpr std::uint32_t kWindowWidth = 960;
    static constexpr std::uint32_t kWindowHeight = 720;

    // Starts the GPU, opens the window hidden, connects it to the GPU, starts the workers, the viewer, its
    // tools, which read their arrangement, and, with --model, the loading of the model, and writes to the log
    // the video driver, the GPU backend and the graphics card. The first frame shows the window. `cache` is
    // the VFS of OpenViewerCache. `log` must outlive the client.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<nexum::platform::Application>>
    Create(const ClientOptions& options, std::unique_ptr<nexum::assets::Vfs> cache,
           nexum::debug::Logger& log);

    ViewerApp(ViewerParts parts, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log,
              std::optional<std::uint32_t> frameLimit);
    ViewerApp(const ViewerApp&) = delete;
    ViewerApp& operator=(const ViewerApp&) = delete;
    ViewerApp(ViewerApp&&) = delete;
    ViewerApp& operator=(ViewerApp&&) = delete;
    // After the last frame, the tools write their arrangement, outside the frames (INV-06), if they drew a
    // frame; a writing that fails only writes a warning, and the exit code stays.
    ~ViewerApp() override;

    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

private:
    // Mounts the folder data next to the program and reads the data of the characters, then starts the
    // workers, the loader, the viewer and its tools, which point to the parts of the client, so they start
    // once the parts are in their place; the tools read their arrangement before the first frame (INV-06).
    // Then opens the model of --model.
    [[nodiscard]] nexum::core::Result<void> Start(const ClientOptions& options);
    // The first step of the frame: a frame of the tools, whose panels may run the commands of the viewer, and
    // the window takes text only while a field of text of the tools is active (CA-10 of slice 5).
    void RunTools(nexum::time::Seconds frameTime);
    // Draws the scene of the viewer, with the tools over it, into the window, and writes to the log the first
    // frame that draws the model.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome> Present();
    // Waits until the next tick is due, after a frame the window did not show; `frameStart` is the monotonic
    // time at the start of the frame.
    void WaitForNextTick(nexum::time::Seconds frameStart);

    nexum::debug::Logger* m_log;
    ViewerParts m_parts;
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
    // Where the tools keep their arrangement: --user-folder, or the user folder of the program; nothing when
    // the system gave no folder.
    std::optional<std::filesystem::path> m_toolsFolder;
    // Whether the tools drew a frame, so their arrangement is worth keeping.
    bool m_toolsFramed = false;
    // Whether the last frame of the tools could not fill its overlay, so the warning is written once.
    bool m_toolsRefused = false;
    // The size in pixels of the drawing area of the window, from the WindowResized events.
    nexum::platform::PixelSize m_windowSize;
    std::optional<std::uint32_t> m_frameLimit;
    std::uint32_t m_frames = 0;
    bool m_modelDrawn = false;
    // Whether the first frame showed the window, which opened hidden.
    bool m_windowShown = false;
    // Started last, so the first frame does not count the time the client took to start.
    nexum::time::MonotonicClock m_clock;
};

} // namespace mu::app
