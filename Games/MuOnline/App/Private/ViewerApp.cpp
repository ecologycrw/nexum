#include "ViewerApp.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "ClientStart.hpp"
#include "Mu/Assets/CacheNames.hpp"
#include "Nexum/Assets/FolderSource.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Debug/Profiler.hpp"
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

// The viewer mounts only the cache, so its priority could be any.
constexpr std::int32_t kCachePriority = 0;

// The meshes of one model that a scene draws, and a texture for each of their materials, with the
// checkerboard of the loader.
constexpr auto kMeshCapacity = static_cast<std::uint32_t>(render::SceneList::kMaxDraws);
constexpr std::uint32_t kTextureCapacity = kMeshCapacity + 1;

// "textures/a", "textures/a, then textures/b".
[[nodiscard]] std::string InOrder(const std::vector<std::string>& folders) {
    std::string text;
    for (std::size_t index = 0; index < folders.size(); ++index) {
        text += index == 0 ? "" : ", then ";
        text += folders[index];
    }
    return text;
}

} // namespace

core::Result<ViewerCache> OpenViewerCache(const ClientOptions& options, nexum::debug::Logger& log) {
    NEXUM_ASSERT(options.cachePath.has_value() && options.model.has_value());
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
    ViewerCache cache;
    cache.vfs = std::make_unique<nexum::assets::Vfs>();
    if (auto mounted = cache.vfs->Mount(std::move(*source), kCachePriority); !mounted) {
        return core::MakeError("could not mount the cache " + folder + ": " + mounted.error().message);
    }
    auto modelPath = assets::ModelPathOf(*options.model);
    // The command line refuses a name that does not make a path of the cache.
    NEXUM_ASSERT(modelPath.has_value());
    if (auto found = cache.vfs->Find(*modelPath); !found) {
        return core::MakeError("the model " + *options.model + " is not in the cache " + folder + ": " +
                               found.error().message);
    }
    cache.modelPath = std::move(*modelPath);
    cache.textureFolders = options.textureFolders.empty()
                               ? std::vector<std::string>{assets::TextureFolderOfModel(*options.model)}
                               : options.textureFolders;
    return cache;
}

core::Result<std::unique_ptr<platform::Application>>
ViewerApp::Create(const ClientOptions& options, ViewerCache cache, nexum::debug::Logger& log) {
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
    auto app = std::make_unique<ViewerApp>(std::move(parts), std::move(cache.vfs), log, options.frameLimit);
    if (auto started = app->Start(options, cache); !started) {
        return tl::unexpected(started.error());
    }
    return std::unique_ptr<platform::Application>(std::move(app));
}

ViewerApp::ViewerApp(ViewerParts parts, std::unique_ptr<nexum::assets::Vfs> vfs, nexum::debug::Logger& log,
                     std::optional<std::uint32_t> frameLimit)
    : m_log(&log), m_parts(std::move(parts)), m_vfs(std::move(vfs)),
      m_windowSize(m_parts.window.SizeInPixels()), m_frameLimit(frameLimit) {}

core::Result<void> ViewerApp::Start(const ClientOptions& options, const ViewerCache& cache) {
    auto workers = nexum::jobs::JobSystem::Start(nexum::jobs::JobSystemOptions{});
    if (!workers) {
        return core::MakeError("could not start the workers: " + workers.error().message);
    }
    m_workers = std::move(*workers);
    m_loader =
        std::make_unique<nexum::assets::ModelLoader>(*m_workers, *m_vfs, m_parts.meshes, m_parts.textures);
    // The search runs on a worker, so it keeps its own copy of the folders.
    nexum::assets::ModelRequest request{
        .model = cache.modelPath, .textureNames = [folders = cache.textureFolders](std::string_view texture) {
            return assets::TexturePathsIn(folders, texture);
        }};
    m_log->Info(kViewer, "loading the model " + *options.model + ", with its textures looked for in " +
                             InOrder(cache.textureFolders));
    auto viewer = viewer::ModelViewer::Start(*m_workers, *m_loader, std::move(request), *options.model,
                                             *m_log, m_clock.Elapsed());
    if (!viewer) {
        return tl::unexpected(viewer.error());
    }
    m_viewer = std::move(*viewer);
    return m_parts.window.SetTitle(m_viewer->Title());
}

AppStatus ViewerApp::Iterate() {
    const nexum::time::Seconds frameTime = m_clock.Lap();
    const nexum::time::Seconds now = m_clock.Elapsed();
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
    // The title changes only when its text does: the same text is not given to SDL again (Window::SetTitle).
    if (auto titled = m_parts.window.SetTitle(m_viewer->Title()); !titled) {
        m_log->Error(kPlatform, titled.error().message);
        return AppStatus::Failure;
    }
    NEXUM_PROFILE_FRAME();
    ++m_frames;
    if (m_frameLimit && m_frames >= *m_frameLimit) {
        m_log->Info(kClient, "drew " + std::to_string(m_frames) + " frames, as --frames asked");
        return AppStatus::Success;
    }
    if (!seen) {
        WaitForNextTick(now);
    }
    return AppStatus::Continue;
}

core::Result<render::FrameOutcome> ViewerApp::Present() {
    auto shown = m_parts.target.PresentScene(m_viewer->Scene(), m_parts.meshes, m_parts.textures);
    if (!shown) {
        return shown;
    }
    const render::FrameStats stats = m_parts.target.LastFrameStats();
    render::WarnAboutSamplers(stats, *m_log);
    if (*shown == render::FrameOutcome::Shown && !m_modelDrawn && !m_viewer->Loading()) {
        m_modelDrawn = true;
        m_log->Info(kViewer, "the first frame of the model drew " + std::to_string(stats.draws) +
                                 " meshes with " + std::to_string(stats.triangles) + " triangles");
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
        // The viewer does not ask which window an event comes from: it gets only those of its own.
        if (ours && m_viewer->OnEvent(event) == viewer::ViewerAnswer::Close) {
            m_log->Info(kClient, "the viewer was closed with Esc");
            return AppStatus::Success;
        }
        return AppStatus::Continue;
    case platform::EventKind::TextTyped:
        // The window of the viewer does not take text.
        return AppStatus::Continue;
    }
    return AppStatus::Continue;
}

} // namespace mu::app
