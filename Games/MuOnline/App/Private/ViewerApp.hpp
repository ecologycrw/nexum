#pragma once

// The model viewer of the authoring mode in a window, only in the development build (the plan of slice 4, "O
// visualizador"): MuClient --authoring --cache FOLDER --model NAME [--textures NAME]... The viewer reads only
// the converted cache (INV-08), mounted in the VFS before the window opens.

#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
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

// The cache mounted in the VFS, with the model found in it.
struct ViewerCache {
    std::unique_ptr<nexum::assets::Vfs> vfs;
    // The path of the model in the cache (models/monster/monster01.nxmodel).
    std::string modelPath;
    // The folders of textures, in the order they are looked at: those of --textures, or the folder of the
    // model.
    std::vector<std::string> textureFolders;
};

// Mounts the folder of --cache, listing its files once, and checks that the model of --model is there, so a
// name that does not exist ends the client before the window opens (the plan, "O visualizador"). Writes to
// the log what the listing did not follow. Refuses, with the reason: a folder that cannot be listed, a cache
// that the VFS cannot mount, and a model that it does not have. The options went through ParseClientOptions,
// with
// --authoring.
[[nodiscard]] nexum::core::Result<ViewerCache> OpenViewerCache(const ClientOptions& options,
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

// The model viewer as the platform runs it: a frame of the viewer, drawn into the window, whose title the
// viewer gives once.
class ViewerApp final : public nexum::platform::Application {
public:
    // The size of the drawing area of the window when it opens, in points.
    static constexpr std::uint32_t kWindowWidth = 960;
    static constexpr std::uint32_t kWindowHeight = 720;

    // Starts the GPU, opens the window hidden, connects it to the GPU, starts the workers and the loading of
    // the model, and writes to the log the video driver, the GPU backend and the graphics card. The first
    // frame shows the window. `log` must outlive the client.
    [[nodiscard]] static nexum::core::Result<std::unique_ptr<nexum::platform::Application>>
    Create(const ClientOptions& options, ViewerCache cache, nexum::debug::Logger& log);

    ViewerApp(ViewerParts parts, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log,
              std::optional<std::uint32_t> frameLimit);

    [[nodiscard]] nexum::platform::AppStatus Iterate() override;
    [[nodiscard]] nexum::platform::AppStatus OnEvent(const nexum::platform::Event& event) override;

private:
    // Starts the workers, the loader and the viewer, which point to the parts of the client, so they start
    // once the parts are in their place.
    [[nodiscard]] nexum::core::Result<void> Start(const ClientOptions& options, const ViewerCache& cache);
    // Draws the scene of the viewer into the window, and writes to the log the first frame that draws the
    // model.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome> Present();
    // Waits until the next tick is due, after a frame the window did not show; `frameStart` is the monotonic
    // time at the start of the frame.
    void WaitForNextTick(nexum::time::Seconds frameStart);

    nexum::debug::Logger* m_log;
    ViewerParts m_parts;
    // What the workers read; they stop before it goes.
    std::unique_ptr<nexum::assets::Vfs> m_vfs;
    std::unique_ptr<nexum::jobs::JobSystem> m_workers;
    // The loader gives the model back to the stores, and the viewer gives it back to the loader: the viewer
    // goes first.
    std::unique_ptr<nexum::assets::ModelLoader> m_loader;
    std::unique_ptr<viewer::ModelViewer> m_viewer;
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
