#include "ViewerApp.hpp"

#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ClientStart.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/CharactersFile.hpp"
#include "Nexum/Assets/FolderSource.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Debug/Profiler.hpp"
#include "Nexum/Platform/ProgramFolder.hpp"
#include "Nexum/Platform/UserFolder.hpp"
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
constexpr nexum::debug::LogCategory kPlatform{"platform"};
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

// The user folder of MuClient, where the tools keep their arrangement (platform::UserFolder): on Windows,
// %APPDATA%\Nexum\MuClient.
constexpr std::string_view kUserOrganization = "Nexum";
constexpr std::string_view kUserProgram = "MuClient";

// Where the tools keep their arrangement: the folder of --user-folder, or the user folder of the program. A
// user folder that the system cannot give leaves the tools in the default arrangement, without keeping it,
// and writes a warning. The log never names the folder, which has the name of the user.
[[nodiscard]] std::optional<std::filesystem::path> ToolsFolder(const ClientOptions& options,
                                                               nexum::debug::Logger& log) {
    if (options.userFolder) {
        return std::filesystem::path(*options.userFolder);
    }
    auto folder = platform::UserFolder(kUserOrganization, kUserProgram);
    if (!folder) {
        log.Warning(kViewer,
                    "the tools open in the default arrangement, and keep none: " + folder.error().message);
        return std::nullopt;
    }
    return std::move(*folder);
}

// Mounts the folder data next to the program in the VFS, under the cache, and reads the data of the
// characters from the VFS (Mu/Viewer/CharactersFile.hpp). Refuses, with the reason: a folder of the program
// that the system cannot give, a folder data that cannot be opened or mounted, and the refusals of
// ReadCharactersFile.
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
    auto sdlLog = std::make_unique<platform::SdlLogRoute>(log);
    auto video = StartVideo(log);
    if (!video) {
        return tl::unexpected(video.error());
    }
    auto device = CreateDevice(*video, options, log);
    if (!device) {
        return tl::unexpected(device.error());
    }
    auto window = OpenHiddenWindow(
        *video, platform::WindowOptions{.title = "MuClient", .width = kWindowWidth, .height = kWindowHeight},
        log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    auto meshes = render::MeshStore::Create(*device, kMeshCapacity);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    auto textures = render::TextureStore::Create(*device, kTextureCapacity);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    auto target = render::WindowTarget::Claim(*device, *window);
    if (!target) {
        return tl::unexpected(target.error());
    }
    ViewerParts parts{std::move(sdlLog),  std::move(*video),    std::move(*device), std::move(*window),
                      std::move(*meshes), std::move(*textures), std::move(*target)};
    auto app = std::make_unique<ViewerApp>(std::move(parts), std::move(cache), log, options.frameLimit);
    if (auto started = app->Start(options); !started) {
        return tl::unexpected(started.error());
    }
    return std::unique_ptr<platform::Application>(std::move(app));
}

ViewerApp::ViewerApp(ViewerParts parts, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log,
                     std::optional<std::uint32_t> frameLimit)
    : m_log(&log), m_parts(std::move(parts)), m_vfs(std::move(vfs)),
      m_windowSize(m_parts.window.SizeInPixels()), m_frameLimit(frameLimit) {}

ViewerApp::~ViewerApp() {
    if (m_tools && m_toolsFolder && m_toolsFramed) {
        m_tools->Shell().WriteLayout(*m_toolsFolder);
    }
}

core::Result<void> ViewerApp::Start(const ClientOptions& options) {
    // Before the workers, which read the VFS, and before the first frame (INV-06). A file that is missing or
    // refused leaves the viewer open, with the reason kept and in the log, and the loose models still open.
    m_characters = ReadProgramData(*m_vfs);
    if (m_characters) {
        m_log->Info(kViewer, "read the data of the characters from " +
                                 std::string(viewer::kCharactersFileName) + ": " + CountsOf(*m_characters));
    } else {
        m_log->Warning(kViewer, "the viewer has no data of the characters and of the monsters: " +
                                    m_characters.error().message);
    }
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    m_workers = std::move(*workers);
    m_loader =
        std::make_unique<nexum::assets::ModelLoader>(*m_workers, *m_vfs, m_parts.meshes, m_parts.textures);
    m_viewer =
        viewer::ModelViewer::Start(*m_workers, *m_loader, options.textureFolders, *m_log, m_clock.Elapsed());
    m_tools = std::make_unique<viewer::ViewerTools>(*m_viewer, *m_workers, m_vfs.get(), &m_characters,
                                                    m_parts.textures, *m_log);
    m_toolsFolder = ToolsFolder(options, *m_log);
    if (m_toolsFolder) {
        m_tools->Shell().ReadLayout(*m_toolsFolder);
    }
    if (options.model) {
        if (auto opened = m_viewer->Open(*options.model); !opened) {
            return opened;
        }
    } else {
        m_log->Info(kViewer, "the viewer opened without a model");
    }
    // The title is given here, once, before the first frame shows the window, and the frames never change it
    // (CA-13 of slice 5).
    return m_parts.window.SetTitle(m_viewer->Title());
}

AppStatus ViewerApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    const nexum::time::Seconds now = m_clock.Elapsed();
    RunTools(frameTime);
    const render::TargetSize target{.width = m_windowSize.width, .height = m_windowSize.height};
    if (auto framed = m_viewer->Frame(now, frameTime, target); !framed) {
        m_log->Error(kClient, "the model viewer failed: " + framed.error().message);
        return AppStatus::Failure;
    }
    bool seen = true;
    if (!m_windowShown) {
        // The window opened hidden, and its first frame shows it (ClientStart.hpp).
        m_windowShown = true;
        if (auto first = ShowWithFirstFrame(m_parts.window, *m_log, [this] { return Present(); }); !first) {
            m_log->Error(kRender, "could not show the first frame: " + first.error().message);
            return AppStatus::Failure;
        }
    } else {
        // A window that is not on the screen gets no frame, as in the foundation screen (FoundationApp.cpp).
        seen = m_parts.window.IsVisible();
        if (seen) {
            if (auto shown = Present(); !shown) {
                m_log->Error(kRender, "could not show the frame: " + shown.error().message);
                return AppStatus::Failure;
            }
        }
    }
    NEXUM_PROFILE_FRAME();
    ++m_frames;
    if (m_frameLimit && m_frames >= *m_frameLimit) {
        // The title the window has at the end, read from the window, so a test sees that the ticks did not
        // change it (CA-13 of slice 5).
        m_log->Info(kViewer, "after " + std::to_string(m_viewer->Ticks().ElapsedTicks()) +
                                 " ticks, the window has the title '" + std::string(m_parts.window.Title()) +
                                 "'");
        m_log->Info(kClient, "drew " + std::to_string(m_frames) + " frames, as --frames asked");
        return AppStatus::Success;
    }
    if (!seen) {
        WaitForNextTick(now);
    }
    return AppStatus::Continue;
}

void ViewerApp::RunTools(nexum::time::Seconds frameTime) {
    const core::Result<void> drawn = m_tools->Frame(m_windowSize, frameTime);
    m_toolsFramed = true;
    if (!drawn && !m_toolsRefused) {
        m_log->Warning(kViewer, "the frame draws the scene without the tools: " + drawn.error().message);
    } else if (drawn && m_toolsRefused) {
        m_log->Info(kViewer, "the frame draws the tools again");
    }
    m_toolsRefused = !drawn;
    if (auto followed = m_tools->FollowTextInput(m_parts.window); !followed) {
        m_log->Warning(kPlatform, "the window does not follow the field of text of the tools: " +
                                      followed.error().message);
    }
}

core::Result<render::FrameOutcome> ViewerApp::Present() {
    auto shown =
        m_parts.target.PresentScene(m_viewer->Scene(), m_parts.meshes, m_parts.textures, m_tools->Overlay());
    if (!shown) {
        return shown;
    }
    const render::FrameStats stats = m_parts.target.LastFrameStats();
    render::WarnAboutSamplers(stats, *m_log);
    if (*shown == render::FrameOutcome::Shown && !m_modelDrawn && m_viewer->ModelShown()) {
        m_modelDrawn = true;
        // Only the scene: the tools are drawn over it, in the overlay (P-0047).
        m_log->Info(kViewer, "the first frame of the model drew " + std::to_string(stats.scene.draws) +
                                 " meshes with " + std::to_string(stats.scene.triangles) + " triangles");
    }
    return shown;
}

// As in the foundation screen: a frame that is not shown waits for nothing, so it waits until the next tick
// is due, never longer than one tick.
void ViewerApp::WaitForNextTick(nexum::time::Seconds frameStart) {
    platform::WaitFor(m_viewer->Ticks().UntilNextTick(m_clock.Elapsed() - frameStart));
}

AppStatus ViewerApp::OnEvent(const platform::Event& event) {
    const bool ours = event.window == m_parts.window.Id();
    switch (event.kind) {
    case platform::EventKind::QuitRequested:
        m_log->Info(kClient, "the system asked the client to end");
        return AppStatus::Success;
    case platform::EventKind::WindowCloseRequested:
        if (ours) {
            m_log->Info(kClient, "the window was closed");
            return AppStatus::Success;
        }
        return AppStatus::Continue;
    case platform::EventKind::WindowResized:
        if (ours) {
            m_windowSize = event.size;
        }
        return AppStatus::Continue;
    case platform::EventKind::WindowMinimized:
        m_log->Info(kPlatform, "the window was minimized");
        return AppStatus::Continue;
    case platform::EventKind::WindowRestored:
        m_log->Info(kPlatform, "the window was restored");
        return AppStatus::Continue;
    case platform::EventKind::KeyPressed:
    case platform::EventKind::KeyReleased:
    case platform::EventKind::MouseButtonPressed:
    case platform::EventKind::MouseButtonReleased:
    case platform::EventKind::PointerMoved:
    case platform::EventKind::WheelTurned:
    case platform::EventKind::TextTyped:
        // The input goes to the tools first, and to the viewer only when they let it through. Neither asks
        // which window an event comes from: they get only those of their own.
        if (ours && m_tools->OnEvent(event) == viewer::ViewerAnswer::Close) {
            m_log->Info(kClient, "the viewer was closed with Esc");
            return AppStatus::Success;
        }
        return AppStatus::Continue;
    }
    return AppStatus::Continue;
}

} // namespace mu::app
