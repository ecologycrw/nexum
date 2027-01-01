#include "ToolWindow.hpp"

#include <string>
#include <string_view>
#include <utility>

#include "ClientStart.hpp"
#include "Nexum/Debug/Profiler.hpp"
#include "Nexum/Platform/UserFolder.hpp"

namespace mu::app {

namespace core = nexum::core;
namespace platform = nexum::platform;
namespace render = nexum::render;

namespace {

constexpr nexum::debug::LogCategory kClient{"client"};
constexpr nexum::debug::LogCategory kPlatform{"platform"};

// The user folder of MuClient, where the tools keep their arrangement (platform::UserFolder): on Windows,
// %APPDATA%\Nexum\MuClient.
constexpr std::string_view kUserOrganization = "Nexum";
constexpr std::string_view kUserProgram = "MuClient";

} // namespace

core::Result<void> TextInputFollower::Follow(const nexum::authoring::ToolShell& shell,
                                             platform::Window& window) {
    const bool wanted = shell.WantsText();
    if (wanted == m_asked) {
        return {};
    }
    m_asked = wanted;
    return wanted ? window.StartTextInput() : window.StopTextInput();
}

core::Result<ToolWindow> ToolWindow::Open(const ClientOptions& options, const ToolWindowOptions& choices,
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
        *video,
        platform::WindowOptions{.title = "MuClient", .width = choices.width, .height = choices.height}, log);
    if (!window) {
        return tl::unexpected(window.error());
    }
    auto meshes = render::MeshStore::Create(*device, choices.meshCapacity);
    if (!meshes) {
        return tl::unexpected(meshes.error());
    }
    auto textures = render::TextureStore::Create(*device, choices.textureCapacity);
    if (!textures) {
        return tl::unexpected(textures.error());
    }
    std::optional<render::GroundStore> grounds;
    if (choices.groundRoom) {
        auto made = render::GroundStore::Create(*device, *choices.groundRoom);
        if (!made) {
            return tl::unexpected(made.error());
        }
        grounds.emplace(std::move(*made));
    }
    auto target = render::WindowTarget::Claim(*device, *window);
    if (!target) {
        return tl::unexpected(target.error());
    }
    return ToolWindow(Parts{std::move(sdlLog), std::move(*video), std::move(*device), std::move(*window),
                            std::move(*meshes), std::move(*textures), std::move(grounds), std::move(*target)},
                      options, choices, log);
}

ToolWindow::ToolWindow(Parts parts, const ClientOptions& options, const ToolWindowOptions& choices,
                       nexum::debug::Logger& log)
    : m_log(&log), m_category(choices.category), m_parts(std::move(parts)),
      m_size(m_parts.window.SizeInPixels()), m_frameLimit(options.frameLimit) {}

void ToolWindow::ReadArrangement(const ClientOptions& options, nexum::authoring::ToolShell& shell) {
    if (options.userFolder) {
        m_arrangementFolder = std::filesystem::path(*options.userFolder);
    } else if (auto folder = platform::UserFolder(kUserOrganization, kUserProgram)) {
        m_arrangementFolder = std::move(*folder);
    } else {
        m_log->Warning(m_category,
                       "the tools open in the default arrangement, and keep none: " + folder.error().message);
        return;
    }
    shell.ReadLayout(*m_arrangementFolder);
}

void ToolWindow::KeepArrangement(nexum::authoring::ToolShell& shell) const {
    if (m_arrangementFolder && m_toolsFramed) {
        shell.WriteLayout(*m_arrangementFolder);
    }
}

void ToolWindow::FollowTools(const core::Result<void>& drawn, const nexum::authoring::ToolShell& shell) {
    m_toolsFramed = true;
    if (!drawn && !m_toolsRefused) {
        m_log->Warning(m_category, "the frame draws the scene without the tools: " + drawn.error().message);
    } else if (drawn && m_toolsRefused) {
        m_log->Info(m_category, "the frame draws the tools again");
    }
    m_toolsRefused = !drawn;
    if (auto followed = m_textInput.Follow(shell, m_parts.window); !followed) {
        m_log->Warning(kPlatform, "the window does not follow the field of text of the tools: " +
                                      followed.error().message);
    }
}

core::Result<bool> ToolWindow::ShowFrame(const std::function<core::Result<render::FrameOutcome>()>& draw) {
    if (!m_shown) {
        // The window opened hidden, and its first frame shows it (ClientStart.hpp).
        m_shown = true;
        if (auto first = ShowWithFirstFrame(m_parts.window, *m_log, draw); !first) {
            return core::MakeError("could not show the first frame: " + first.error().message);
        }
        return true;
    }
    // A window that is not on the screen gets no frame, as in the foundation screen (FoundationApp.cpp).
    if (!m_parts.window.IsVisible()) {
        return false;
    }
    const core::Result<render::FrameOutcome> shown = draw();
    if (!shown) {
        return core::MakeError("could not show the frame: " + shown.error().message);
    }
    if (*shown == render::FrameOutcome::Shown) {
        m_processor.EndFrame(LastScreenWait());
    }
    return true;
}

core::Result<render::FrameOutcome> ToolWindow::Draw(const render::SceneList& scene,
                                                    const render::OverlayList& overlay) {
    auto shown =
        m_parts.grounds
            ? m_parts.target.PresentScene(scene, m_parts.meshes, m_parts.textures, *m_parts.grounds, overlay)
            : m_parts.target.PresentScene(scene, m_parts.meshes, m_parts.textures, overlay);
    if (shown) {
        render::WarnAboutSamplers(LastFrameStats(), *m_log);
    }
    return shown;
}

bool ToolWindow::CountFrame() noexcept {
    NEXUM_PROFILE_FRAME();
    ++m_frames;
    return m_frameLimit && m_frames >= *m_frameLimit;
}

void ToolWindow::WriteFrameCount() const {
    m_log->Info(kClient, "drew " + std::to_string(m_frames) + " frames, as --frames asked");
}

WindowAnswer ToolWindow::OnEvent(const platform::Event& event) {
    const bool ours = event.window == m_parts.window.Id();
    switch (event.kind) {
    case platform::EventKind::QuitRequested:
        m_log->Info(kClient, "the system asked the client to end");
        return WindowAnswer::Close;
    case platform::EventKind::WindowCloseRequested:
        if (ours) {
            m_log->Info(kClient, "the window was closed");
            return WindowAnswer::Close;
        }
        return WindowAnswer::Continue;
    case platform::EventKind::WindowResized:
        if (ours) {
            m_size = event.size;
        }
        return WindowAnswer::Continue;
    case platform::EventKind::WindowMinimized:
        m_log->Info(kPlatform, "the window was minimized");
        return WindowAnswer::Continue;
    case platform::EventKind::WindowRestored:
        m_log->Info(kPlatform, "the window was restored");
        return WindowAnswer::Continue;
    case platform::EventKind::KeyPressed:
    case platform::EventKind::KeyReleased:
    case platform::EventKind::MouseButtonPressed:
    case platform::EventKind::MouseButtonReleased:
    case platform::EventKind::PointerMoved:
    case platform::EventKind::WheelTurned:
    case platform::EventKind::TextTyped:
        return ours ? WindowAnswer::Input : WindowAnswer::Continue;
    }
    return WindowAnswer::Continue;
}

} // namespace mu::app
