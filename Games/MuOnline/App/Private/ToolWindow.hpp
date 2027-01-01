#pragma once

// The window of an authoring tool, only in the development build (the plan of slice 8, item 15): what every
// tool of MuClient does with its window, whatever the tool shows. It starts the GPU, opens the window hidden,
// shows it with its first frame, reads and keeps the arrangement of the tools, and makes the window take text
// while a field of text of the tools is active. The model viewer (ViewerApp.hpp) is the first program that
// uses it. It knows the shell of the tools (Engine/Authoring), and neither the panels of a tool nor what they
// show.

#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>

#include "Mu/App/ClientOptions.hpp"
#include "Mu/Foundation/ProcessorTimes.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/SdlLogRoute.hpp"
#include "Nexum/Platform/VideoSystem.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Render/WindowTarget.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace mu::app {

// Makes a window take text while a field of text of the shell of the tools is active, and stop when none is
// (nexum::authoring::ToolShell::WantsText).
class TextInputFollower {
public:
    // Follows the shell after a frame of the tools. The window opens without taking text, and a field of text
    // is active only after a frame, so the first call finds the window as it opened. A change that the window
    // refuses is returned once, with the reason, and asked again only when the field changes again.
    [[nodiscard]] nexum::core::Result<void> Follow(const nexum::authoring::ToolShell& shell,
                                                   nexum::platform::Window& window);

private:
    // Whether the last change asked of the window was to take text.
    bool m_asked = false;
};

// What a tool chooses for its window.
struct ToolWindowOptions {
    // The size of the drawing area of the window when it opens, in points.
    std::uint32_t width = 0;
    std::uint32_t height = 0;
    // The places of the stores of what the tool draws: its meshes, and its textures with those of ImGui.
    std::uint32_t meshCapacity = 0;
    std::uint32_t textureCapacity = 0;
    // The places of the store of the ground of a map; nothing for a tool whose scene never has one.
    std::optional<nexum::render::GroundCounts> groundRoom = std::nullopt;
    // The category of the lines of the log about the tools of this window.
    nexum::debug::LogCategory category;
};

// What the program does after an event of the platform.
enum class WindowAnswer : std::uint8_t {
    // Nothing: the window took what it needed of the event, or the event is not for it.
    Continue,
    // End: the system asked the program to end, or the window was closed. The log says which.
    Close,
    // Give the event to the tools: it is an input of this window.
    Input,
};

class ToolWindow {
public:
    // Starts the video and the GPU, opens the window hidden, with the title "MuClient" until the tool gives
    // its own, makes the stores and connects the window to the GPU, and writes to the log the video driver,
    // the GPU backend and the graphics card. `log` must outlive the window.
    [[nodiscard]] static nexum::core::Result<ToolWindow>
    Open(const ClientOptions& options, const ToolWindowOptions& choices, nexum::debug::Logger& log);

    [[nodiscard]] nexum::platform::Window& PlatformWindow() noexcept { return m_parts.window; }
    // The GPU of the window and of its stores.
    [[nodiscard]] nexum::render::GpuDevice& Device() noexcept { return m_parts.device; }
    [[nodiscard]] nexum::render::MeshStore& Meshes() noexcept { return m_parts.meshes; }
    [[nodiscard]] nexum::render::TextureStore& Textures() noexcept { return m_parts.textures; }
    // Null when the tool asked for no room for a ground.
    [[nodiscard]] nexum::render::GroundStore* Grounds() noexcept {
        return m_parts.grounds ? &*m_parts.grounds : nullptr;
    }
    // The size in pixels of the drawing area, as the last WindowResized event gave it.
    [[nodiscard]] nexum::platform::PixelSize Size() const noexcept { return m_size; }

    // Reads the arrangement of the tools, before the first frame (INV-06), from the folder of --user-folder
    // or, without it, from the user folder of the program, where KeepArrangement writes it. A user folder
    // that the system cannot give leaves the tools in the default arrangement, without keeping it, and writes
    // a warning. The log never names the folder, which has the name of the user.
    void ReadArrangement(const ClientOptions& options, nexum::authoring::ToolShell& shell);
    // Writes the arrangement of the tools, after the last frame (INV-06), if they drew a frame, so there is
    // one worth keeping. A writing that fails only writes a warning.
    void KeepArrangement(nexum::authoring::ToolShell& shell) const;

    // Takes what a frame of the tools gave, `drawn`, before the frame is shown: the window takes text only
    // while a field of text of `shell` is active (CA-10 of slice 5), and the log says once that the frames
    // draw no tools, with the reason, and once that they draw them again.
    void FollowTools(const nexum::core::Result<void>& drawn, const nexum::authoring::ToolShell& shell);

    // A frame of the program starts, before the tools and everything else that it does: the time that the
    // processor works on it counts from here.
    void StartFrame() noexcept { m_processor.StartFrame(); }

    // Shows a frame, which `draw` draws with Draw. The first one shows the window, which opened hidden, and
    // may draw twice (ShowWithFirstFrame). After it, a window that is not on the screen gets no frame, and
    // each frame that the window shows counts for the times of the processor.
    // Returns whether the window was on the screen, or, with the reason, that the frame could not be shown.
    [[nodiscard]] nexum::core::Result<bool>
    ShowFrame(const std::function<nexum::core::Result<nexum::render::FrameOutcome>()>& draw);
    // Draws a scene into the window, with the overlay of the tools over it, and warns about its samplers.
    [[nodiscard]] nexum::core::Result<nexum::render::FrameOutcome>
    Draw(const nexum::render::SceneList& scene, const nexum::render::OverlayList& overlay);
    // What the last frame of Draw asked of the GPU.
    [[nodiscard]] nexum::render::FrameStats LastFrameStats() const noexcept {
        return m_parts.target.LastFrameStats();
    }
    // How long the last frame of Draw waited for the screen.
    [[nodiscard]] nexum::time::Seconds LastScreenWait() const noexcept {
        return m_parts.target.LastScreenWait();
    }

    // Counts a frame, on the screen or not. Returns whether it is the last one that --frames asked for: the
    // program then ends, and WriteFrameCount writes to the log how many frames it drew.
    [[nodiscard]] bool CountFrame() noexcept;
    void WriteFrameCount() const;

    // Writes to the log how long the processor worked on the frames, once, after the last one
    // (ProcessorTimes::WriteRunSummary).
    void WriteProcessorTimes() noexcept { m_processor.WriteRunSummary(*m_log); }

    // Takes an event of the platform and says what the program does with it. Only the events of this window
    // change it or go to the tools.
    [[nodiscard]] WindowAnswer OnEvent(const nexum::platform::Event& event);

private:
    // In the order they start: the GPU before the window, as in the foundation screen (FoundationApp.hpp).
    // They stop in the reverse order: the window target and the stores before the window, the device before
    // the video system, and the route of the SDL messages last.
    struct Parts {
        std::unique_ptr<nexum::platform::SdlLogRoute> sdlLog;
        nexum::platform::VideoSystem video;
        nexum::render::GpuDevice device;
        nexum::platform::Window window;
        nexum::render::MeshStore meshes;
        nexum::render::TextureStore textures;
        std::optional<nexum::render::GroundStore> grounds;
        nexum::render::WindowTarget target;
    };

    ToolWindow(Parts parts, const ClientOptions& options, const ToolWindowOptions& choices,
               nexum::debug::Logger& log);

    nexum::debug::Logger* m_log;
    nexum::debug::LogCategory m_category;
    Parts m_parts;
    // From the WindowResized events.
    nexum::platform::PixelSize m_size;
    // Whether the first frame showed the window, which opened hidden.
    bool m_shown = false;
    std::optional<std::uint32_t> m_frameLimit;
    std::uint32_t m_frames = 0;
    foundation::ProcessorTimes m_processor;
    // Where the arrangement of the tools is kept; nothing when the system gave no folder.
    std::optional<std::filesystem::path> m_arrangementFolder;
    // Whether the tools drew a frame, so their arrangement is worth keeping.
    bool m_toolsFramed = false;
    // Whether the last frame of the tools could not fill its overlay, so the warning is written once.
    bool m_toolsRefused = false;
    TextInputFollower m_textInput;
};

} // namespace mu::app
