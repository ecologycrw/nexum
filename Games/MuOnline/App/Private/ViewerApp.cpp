#include "ViewerApp.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharactersFile.hpp"
#include "Nexum/Assets/FolderSource.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Platform/ProgramFolder.hpp"
#include "Nexum/Platform/Wait.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;
using platform::AppStatus;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};
constexpr nexum::debug::LogCategory kRender{"render"};
constexpr nexum::debug::LogCategory kViewer{"viewer"};

// The viewer mounts the cache over the folder data next to the program, as the VFS puts the converted content
// over the game's own (Nexum/Assets/Vfs.hpp): a file of the cache with the name of a data file takes its
// place.
constexpr std::int32_t kCachePriority = 1;
constexpr std::int32_t kDataPriority = 0;

// The folder next to MuClient where the build copies Games/MuOnline/Data (App/CMakeLists.txt).
constexpr std::string_view kDataFolder = "data";

// The meshes of one figure that a scene draws, and a texture for each of their materials, with the
// checkerboard of the loader, and the room of the textures of ImGui. The viewer opens one figure at a time, a
// loose model or a character (the model of the player and the 5 parts of a form), and gives the one before
// back to the stores before the next one loads.
constexpr auto kMeshCapacity = static_cast<std::uint32_t>(render::SceneList::kMaxDraws);
constexpr std::uint32_t kTextureCapacity = kMeshCapacity + 1 + viewer::ViewerTools::kGuiTextureRoom;

// What ReadDataOfCharacters reads, without the log.
[[nodiscard]] core::Result<characters::CharactersData> ReadProgramData(nexum::assets::Vfs& vfs) {
    auto program = platform::ProgramFolder();
    if (!program) {
        return tl::unexpected(program.error());
    }
    auto source = nexum::assets::FolderSource::Open(*program / kDataFolder);
    if (!source) {
        return core::MakeError("could not open the folder data next to the program: " +
                               source.error().message);
    }
    if (auto mounted = vfs.Mount(std::move(*source), kDataPriority); !mounted) {
        return core::MakeError("could not mount the folder data next to the program: " +
                               mounted.error().message);
    }
    return viewer::ReadCharactersFile(vfs);
}

// What the log says of the data of the characters read.
[[nodiscard]] std::string CountsOf(const characters::CharactersData& data) {
    return std::to_string(data.playerActions.size()) + " actions of the player, " +
           std::to_string(data.classes.size()) + " classes, " + std::to_string(data.monsterModels.size()) +
           " monster models and " + std::to_string(data.monsters.size()) + " monsters";
}

} // namespace

core::Result<characters::CharactersData> ReadDataOfCharacters(nexum::assets::Vfs& vfs,
                                                              nexum::debug::Logger& log) {
    core::Result<characters::CharactersData> data = ReadProgramData(vfs);
    if (data) {
        log.Info(kViewer, "read the data of the characters from " + std::string(viewer::kCharactersFileName) +
                              ": " + CountsOf(*data));
    } else {
        log.Warning(kViewer,
                    "the viewer has no data of the characters and of the monsters: " + data.error().message);
    }
    return data;
}

core::Result<std::unique_ptr<nexum::assets::Vfs>> OpenViewerCache(const ClientOptions& options,
                                                                  nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.cachePath.has_value());
    const std::string& folder = *options.cachePath;
    auto source = nexum::assets::FolderSource::Open(std::filesystem::path(folder));
    if (!source) {
        return core::MakeError("could not open the cache " + folder + ": " + source.error().message);
    }
    for (const std::string& skipped : (*source)->NotFollowed()) {
        std::string warning = "the viewer does not follow ";
        warning += skipped;
        warning += " in the cache ";
        warning += folder;
        warning += ": it is a link, or neither a file nor a folder";
        log.Warning(kViewer, warning);
    }
    auto cache = std::make_unique<nexum::assets::Vfs>();
    if (auto mounted = cache->Mount(std::move(*source), kCachePriority); !mounted) {
        return core::MakeError("could not mount the cache " + folder + ": " + mounted.error().message);
    }
    if (!options.model) {
        return cache;
    }
    auto modelPath = assets::ModelPathOf(*options.model);
    // The command line refuses a name that does not make a path of the cache.
    NEXUM_ASSERT(modelPath.has_value());
    if (auto found = cache->Find(*modelPath); !found) {
        return core::MakeError("the model " + *options.model + " is not in the cache " + folder + ": " +
                               found.error().message);
    }
    return cache;
}

core::Result<std::unique_ptr<platform::Application>>
ViewerApp::Create(const ClientOptions& options, std::unique_ptr<nexum::assets::Vfs> cache,
                  nexum::debug::Logger& log) {
    auto window = ToolWindow::Open(options,
                                   ToolWindowOptions{.width = kWindowWidth,
                                                     .height = kWindowHeight,
                                                     .meshCapacity = kMeshCapacity,
                                                     .textureCapacity = kTextureCapacity,
                                                     .category = kViewer},
                                   log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    auto app = std::make_unique<ViewerApp>(std::move(*window), std::move(cache), log);
    if (auto started = app->Start(options); !started) {
        return tl::unexpected(started.error());
    }
    return std::unique_ptr<platform::Application>(std::move(app));
}

ViewerApp::ViewerApp(ToolWindow window, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log)
    : m_log(&log), m_window(std::move(window)), m_vfs(std::move(vfs)) {}

ViewerApp::~ViewerApp() {
    if (m_tools) {
        m_window.KeepArrangement(m_tools->Shell());
    }
}

core::Result<void> ViewerApp::Start(const ClientOptions& options) {
    // Before the workers, which read the VFS, and before the first frame (INV-06). A file that is missing or
    // refused leaves the viewer open, with the reason kept and in the log, and the loose models still open.
    m_characters = ReadDataOfCharacters(*m_vfs, *m_log);
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    m_workers = std::move(*workers);
    m_loader = std::make_unique<nexum::assets::ModelLoader>(*m_workers, *m_vfs, m_window.Meshes(),
                                                            m_window.Textures());
    m_viewer =
        viewer::ModelViewer::Start(*m_workers, *m_loader, options.textureFolders, *m_log, m_clock.Elapsed());
    m_tools = std::make_unique<viewer::ViewerTools>(*m_viewer, *m_workers, m_vfs.get(), m_characters,
                                                    m_window.Textures(), *m_log);
    m_window.ReadArrangement(options, m_tools->Shell());
    if (options.model) {
        if (auto opened = m_viewer->Open(*options.model); !opened) {
            return opened;
        }
    } else {
        m_log->Info(kViewer, "the viewer opened without a model");
    }
    // The title is given here, once, before the first frame shows the window, and the frames never change it
    // (CA-13 of slice 5).
    return m_window.PlatformWindow().SetTitle(m_viewer->Title());
}

AppStatus ViewerApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    const nexum::time::Seconds now = m_clock.Elapsed();
    // The panels may run the commands of the viewer, before its loads and its ticks.
    m_window.FollowTools(m_tools->Frame(m_window.Size(), frameTime), m_tools->Shell());
    const render::TargetSize target{.width = m_window.Size().width, .height = m_window.Size().height};
    if (auto framed = m_viewer->Frame(now, frameTime, target); !framed) {
        m_log->Error(kClient, "the model viewer failed: " + framed.error().message);
        return AppStatus::Failure;
    }
    const core::Result<bool> seen = m_window.ShowFrame([this] { return Draw(); });
    if (!seen) {
        m_log->Error(kRender, seen.error().message);
        return AppStatus::Failure;
    }
    if (m_window.CountFrame()) {
        // The title the window has at the end, read from the window, so a test sees that the ticks did not
        // change it (CA-13 of slice 5).
        m_log->Info(kViewer, "after " + std::to_string(m_viewer->Ticks().ElapsedTicks()) +
                                 " ticks, the window has the title '" +
                                 std::string(m_window.PlatformWindow().Title()) + "'");
        m_window.WriteFrameCount();
        return AppStatus::Success;
    }
    if (!*seen) {
        WaitForNextTick(now);
    }
    return AppStatus::Continue;
}

core::Result<render::FrameOutcome> ViewerApp::Draw() {
    auto shown = m_window.Draw(m_viewer->Scene(), m_tools->Overlay());
    if (shown && *shown == render::FrameOutcome::Shown && !m_modelDrawn && m_viewer->ModelShown()) {
        m_modelDrawn = true;
        // Only the scene: the tools are drawn over it, in the overlay (P-0047).
        const render::PassStats scene = m_window.LastFrameStats().scene;
        m_log->Info(kViewer, "the first frame of the model drew " + std::to_string(scene.draws) +
                                 " meshes with " + std::to_string(scene.triangles) + " triangles");
    }
    return shown;
}

// As in the foundation screen: a frame that is not shown waits for nothing, so it waits until the next tick
// is due, never longer than one tick.
void ViewerApp::WaitForNextTick(nexum::time::Seconds frameStart) {
    platform::WaitFor(m_viewer->Ticks().UntilNextTick(m_clock.Elapsed() - frameStart));
}

AppStatus ViewerApp::OnEvent(const platform::Event& event) {
    switch (m_window.OnEvent(event)) {
    case WindowAnswer::Continue:
        return AppStatus::Continue;
    case WindowAnswer::Close:
        return AppStatus::Success;
    case WindowAnswer::Input:
        // The input goes to the tools first, and to the viewer only when they let it through.
        if (m_tools->OnEvent(event) == viewer::ViewerAnswer::Close) {
            m_log->Info(kClient, "the viewer was closed with Esc");
            return AppStatus::Success;
        }
        return AppStatus::Continue;
    }
    return AppStatus::Continue;
}

} // namespace mu::app
