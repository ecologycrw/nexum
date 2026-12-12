#pragma once

#include <cstdint>
#include <memory>

#include "Nexum/Core/Result.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Window.hpp"
#include "Nexum/Render/OverlayList.hpp"
#include "Nexum/Render/TextureStore.hpp"
#include "Nexum/Time/Seconds.hpp"

namespace nexum::authoring {

// Who uses an event of the window, as the shell answers for each one (ToolShell::OnEvent).
enum class EventUse : std::uint8_t {
    // Only the shell: the pointer is over one of its windows, or one of its fields of text has the keyboard.
    // The program leaves the event alone, so a drag over a panel does not turn its camera, and a key typed in
    // a field does not run its shortcuts.
    Shell,
    // The program too, as if the shell were not there.
    Program,
};

// The shell of the authoring tools (docs/adr/0049-imgui-no-engine-authoring.md): the home of every tool of
// the development build, each one a panel drawn with Dear ImGui. It owns the context of ImGui, the place
// where ImGui keeps the state of its windows, and its API has no type of ImGui.
//
// The memory of ImGui is asked through the global new of C++, as the rest of the engine asks it, so the
// allocation counter of the tests sees it (INV-13). ImGui never writes a file of its own: the shell reads and
// writes what must be kept, at the moments it chooses, outside the frames (INV-06).
//
// ImGui keeps its current context and its memory functions in globals of its own, so a shell is used on the
// main thread, one at a time. Each function of the shell makes its context the current one before it calls
// ImGui. A shell that was moved from is only destroyed or given another shell.
class ToolShell {
public:
    // Creates the context of ImGui and makes it the current one, then writes the mark of the shell in the
    // log, so the mark is in the bytes of every program that carries the shell (CA-03 of slice 5).
    explicit ToolShell(debug::Logger& log);

    ToolShell(ToolShell&& other) noexcept;
    ToolShell& operator=(ToolShell&& other) noexcept;
    ToolShell(const ToolShell&) = delete;
    ToolShell& operator=(const ToolShell&) = delete;
    // Destroys the context of ImGui, with all the memory it asked for.
    ~ToolShell();

    // Gives an event of the window where the shell is drawn to ImGui, before the program sees it, and says
    // who uses it (CA-10 of slice 5). The program gives the shell every event of that window, in order, and
    // uses the event itself only when the answer is EventUse::Program.
    //
    // ImGui sees every input: the pointer, the buttons, the wheel, the keys with Ctrl, Shift, Alt and the
    // system key as modifiers, and the typed text. It takes them at the start of the next frame, so the
    // answer follows what ImGui knew at the start of the last frame:
    // - the pointer, a button that goes down and the wheel are the shell's while the pointer is over one of
    //   its windows, and while a drag that started over one goes on. A drag that started over the scene stays
    //   with the program, even over a panel;
    // - a key that goes down is the shell's while one of its fields of text, or another of its controls, is
    //   active; the typed text, while a field of text is;
    // - a button or a key that goes up always reaches the program too, so a drag or a held key that started
    //   on one side never stays held on the other.
    // The other events are not input: the program uses them, and the shell does not look at them.
    [[nodiscard]] EventUse OnEvent(const platform::Event& event) noexcept;

    // Whether a field of text of the shell is active, as ImGui said at the start of the last frame. While it
    // is, the program makes the window take text (platform::Window::StartTextInput), and stops when it is
    // not.
    [[nodiscard]] bool WantsText() const noexcept;

    // Starts a frame of the shell for a target of `targetSize` pixels, `sincePrevious` after the start of the
    // frame before. ImGui takes the events given since the frame before. Between BeginFrame and EndFrame, the
    // panels draw with ImGui (Nexum/Authoring/Gui.hpp). Each BeginFrame is followed by one EndFrame.
    void BeginFrame(platform::PixelSize targetSize, time::Seconds sincePrevious) noexcept;

    // Ends the frame that BeginFrame started without drawing it: nothing is drawn, and ImGui keeps asking for
    // its textures.
    void EndFrame() noexcept;

    // Ends the frame that BeginFrame started and fills `overlay`, emptied first, with what ImGui draws, for
    // the target to draw it over the scene with `textures` (render::OffscreenTarget::DrawScene and
    // render::WindowTarget::PresentScene) (CA-14 and CA-15 of slice 5):
    // - the textures ImGui asks for, such as the atlas of its letters, go to `textures`, the store of the
    //   screen, the same at every frame until ReleaseTextures. A texture is sent again, whole, only when
    //   ImGui adds letters to it or makes a larger one, so a frame like the one before sends nothing; the old
    //   texture is released, and a frame already sent to the GPU still draws it. Draw only the overlay of the
    //   last EndFrame, whose commands name the textures of now;
    // - the commands keep their order, each with its texture and its clip rectangle cut to the target, and a
    //   command with nothing inside the target is left out;
    // - a panel shows a texture of `textures` with the image functions of ImGui
    // (Nexum/Authoring/GuiTexture.hpp). Returns an error, with the reason, and leaves `overlay` empty, so the
    // frame draws only the scene, when the store refuses a texture of ImGui, which ImGui asks for again at
    // the next frame, when a command draws a texture that is not in `textures`, when a panel adds a callback
    // to the drawing of ImGui, which the overlay cannot hold, and when the overlay is full. After the first
    // frames, only a frame that sends a texture asks for memory (INV-13).
    [[nodiscard]] core::Result<void> EndFrame(render::TextureStore& textures, render::OverlayList& overlay);

    // Releases from `textures` every texture that the shell sent there, before the store goes away or the
    // shell draws with another one; ImGui asks for them again at the next frame drawn. A shell destroyed
    // without it leaves them in the store until the store is destroyed.
    void ReleaseTextures(render::TextureStore& textures) noexcept;

private:
    struct State;

    std::unique_ptr<State> m_state;
};

} // namespace nexum::authoring
