#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

#include "Nexum/Authoring/Inspector.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolArrangement.hpp"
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
// writes what must be kept, the arrangement of the windows, at the moments the program chooses, outside the
// frames (INV-06).
//
// ImGui keeps its current context and its memory functions in globals of its own, so a shell is used on the
// main thread, one at a time. Each function of the shell makes its context the current one before it calls
// ImGui. A shell that was moved from is only destroyed or given another shell.
class ToolShell {
public:
    // The most panels a shell holds, the Inspector included.
    static constexpr std::size_t kMaxPanels = 32;

    // The most kinds of thing a shell chooses.
    static constexpr std::size_t kMaxSelectionKinds = 32;
    // The fixed name of the Inspector panel of the shell, which no panel of a game takes.
    static constexpr std::string_view kInspectorPanelName = "Inspector";

    // The largest arrangement the shell reads, in bytes: 1 MiB.
    static constexpr std::size_t kMaxLayoutBytes = std::size_t{1024} * 1024;

    // Creates the context of ImGui and makes it the current one, then writes the mark of the shell in the
    // log, so the mark is in the bytes of every program that carries the shell (CA-03 of slice 5). The shell
    // writes its warnings in `log`, which must outlive it. The shell has the arrangement of a tool that
    // chooses nothing: the values of ToolArrangement, with the file kDefaultLayoutFileName.
    explicit ToolShell(debug::Logger& log);

    // The same shell with the arrangement that its tool chooses (P-0054): the proportions of the sides in the
    // default arrangement and the name of the file where the arrangement is kept, of which the shell keeps a
    // copy. Returns an error with the reason, before it makes anything, for a name outside the rule of
    // ToolArrangement, for a share that is not more than 0 and less than 1, and for a left and a right side
    // that leave nothing of the width to the center.
    [[nodiscard]] static core::Result<ToolShell> Create(debug::Logger& log,
                                                        const ToolArrangement& arrangement);

    ToolShell(ToolShell&& other) noexcept;
    ToolShell& operator=(ToolShell&& other) noexcept;
    ToolShell(const ToolShell&) = delete;
    ToolShell& operator=(const ToolShell&) = delete;
    // Destroys the panels, then the context of ImGui, with all the memory it asked for.
    ~ToolShell();

    // Adds a panel to the shell, open, with its line in the Tools menu and its side in the default
    // arrangement (CA-07 of slice 5). The shell owns the panel from then on. The panels are added before the
    // first frame, which builds the default arrangement with them, and the lines of the menu keep the order
    // in which they were added. Returns an error with the reason, and keeps only the panels it had, for a
    // name that is empty, outside the rule of PanelEntry or already in the shell, for a text of the menu that
    // is empty or has "##", for a panel beyond kMaxPanels, for a second panel that shows the scene and for a
    // panel added after the first frame.
    [[nodiscard]] core::Result<void> AddPanel(const PanelEntry& entry, std::unique_ptr<Panel> panel);

    // Whether the shell has an open panel of that name: false for a closed one and for a name it does not
    // have.
    [[nodiscard]] bool IsPanelOpen(std::string_view name) const noexcept;

    // Whether the last frame that drew the tools drew the content of the panel of that name: false for a
    // closed one, for one behind another tab and for a name that the shell does not have.
    [[nodiscard]] bool IsPanelSeen(std::string_view name) const noexcept;

    // Puts the panel of that name in front of the ones that share its place as tabs, as a click on its tab
    // does, from the next frame on that finds it docked. Before the first frame, the tools open with it in
    // front, whatever tab the kept arrangement had there. A closed panel stays closed, and a name that the
    // shell does not have changes nothing. The last one asked for is the one that counts.
    void BringToFront(std::string_view name) noexcept;

    // Adds a kind of thing that the panels choose, such as a model, with the `title` that the Inspector
    // shows, in UTF-8, and the inspector that shows the details of a thing of the kind (CA-09 of slice 5).
    // The inspector may be empty, for a kind whose inspector does not exist yet: the Inspector then says that
    // the kind has none. The shell owns the inspector from then on.
    //
    // The first kind adds the Inspector panel of the shell, named kInspectorPanelName, with the text
    // "Inspetor" in the Tools menu, after the panels the shell has then and on the right side of the default
    // arrangement: a shell without kinds has nothing to choose, and no Inspector. The kinds are added before
    // the first frame, like the panels. Returns the kind, or an error with the reason, keeping only the kinds
    // and the panels it had, for an empty title, for a kind beyond kMaxSelectionKinds, for a kind added after
    // the first frame, and for a first kind when the Inspector cannot be added as a panel (AddPanel).
    [[nodiscard]] core::Result<SelectionKind> AddSelectionKind(std::string_view title,
                                                               std::unique_ptr<Inspector> inspector);

    // The one choice of the shell, which the panels and the program change and the Inspector shows. It lives
    // as long as the shell, which a move does not change, so a panel may keep it.
    [[nodiscard]] Selection& Choice() noexcept;
    [[nodiscard]] const Selection& Choice() const noexcept;

    // The arrangement of the windows and which panels are open, as a text in UTF-8 (CA-08 of slice 5): a
    // first line that names the text and its version, the text of the settings of ImGui with a section of the
    // shell for the panels, and a last line with the SHA-256 of those settings, so a text that was cut or
    // changed afterwards shows. It asks for memory, so it is taken outside the frames, such as after the last
    // one.
    [[nodiscard]] std::string LayoutText();

    // Takes the arrangement of a text of LayoutText, before the first frame, which then shows it instead of
    // building the default one. A panel that the text does not name keeps its state, and a name that the
    // shell does not have is left out. Returns an error with the reason, and changes nothing, for a text
    // given after the first frame, larger than kMaxLayoutBytes, that is not UTF-8, without the first line of
    // this version, without the last line, whose settings do not have the sum of the last line, as a text
    // changed after LayoutText gave it, or whose docking is not one that ImGui writes, even with the right
    // sum (INV-12): the reader of ImGui trusts the docking, and another one may stop the program.
    [[nodiscard]] core::Result<void> TakeLayout(std::string_view text);

    // Reads the arrangement from the file of the shell (ToolArrangement::fileName) in `folder`, such as the
    // user folder of the program (platform::UserFolder), and takes it, before the first frame. It reads no
    // other file, so the tools of a program may share the folder. Without the file, the shell keeps the
    // default arrangement, and writes nothing in the log. A file that cannot be read, that is larger than
    // kMaxLayoutBytes or that TakeLayout refuses leaves the default arrangement too, with a warning in the
    // log with the reason, and so does a reading asked after the first frame, which does not read the file.
    // The log names the file only by its name, never `folder`, which may have the name of the user.
    // It waits for the disk, so it runs before the frames (INV-06).
    void ReadLayout(const std::filesystem::path& folder);

    // Writes LayoutText to the file of the shell (ToolArrangement::fileName) in `folder`, through a new file
    // next to it that then takes its place (platform::ReplaceFileBytes), so a program that stops in the
    // middle never leaves a part of the arrangement, and a cut that a failure of the system leaves is refused
    // by the reading. It changes no other file. A writing that fails leaves the file as it was and writes a
    // warning in the log with the reason, without `folder`: the program goes on as before, and its exit code
    // does not change. It waits for the disk, so it runs after the last frame (INV-06).
    void WriteLayout(const std::filesystem::path& folder);

    // Gives an event of the window where the shell is drawn to ImGui, before the program sees it, and says
    // who uses it (CA-10 of slice 5). The program gives the shell every event of that window, in order, and
    // uses the event itself only when the answer is EventUse::Program.
    //
    // ImGui sees every input: the pointer, the buttons, the wheel, the keys with Ctrl, Shift, Alt and the
    // system key as modifiers, and the typed text. It takes them at the start of the next frame, so the
    // answer follows what ImGui knew at the start of the last frame:
    // - the pointer, a button that goes down and the wheel are the shell's while the pointer is over one of
    //   its windows, a panel in the center like any other, and while a drag that started over one goes on. A
    //   drag that started over the scene stays with the program, even over a panel;
    // - a key that goes down is the shell's while one of its fields of text, or another of its controls, is
    //   active, and while the Tools menu is open, which Esc closes; the typed text, while a field of text is;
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

    // Draws the tools of the shell in the frame that BeginFrame started, before EndFrame (CA-07 of slice 5):
    // - the "Ferramentas" (Tools) menu at the top of the target, with a line for each panel, marked while the
    //   panel is open: choosing a line opens or closes its panel;
    // - the background with docking, as large as the target under the menu, where the windows of the panels
    //   dock. While its center is empty, it is transparent, so the scene shows through, and the pointer over
    //   it reaches the program (OnEvent). No window docks over the center, which then stays empty, unless the
    //   tool has a panel there (PanelSide::Center): a panel in the center covers the scene and has the
    //   pointer over it. The scene is also seen through the panel that shows it (PanelEntry::showsScene),
    //   which has the pointer over the scene too;
    // - the window of each open panel, which the button of the window closes too.
    // The first frame that draws the tools without an arrangement builds the default one, with each panel on
    // the side its entry gives and each side as large as the shares of the tool say. The panels draw their
    // content here, so they may run the commands of the program, between its ticks.
    void DrawTools();

    // The center of the background with docking in the last frame that drew the tools, in pixels of the
    // target: the part of the target under the menu that no panel covers, where the scene is seen, and where
    // the program frames what it shows (the decision of the owner in slice 5, T24). It grows when a panel
    // closes or moves away, and is empty, with no width and no height, while a panel is docked in the center,
    // which covers it all, or when the panels take every pixel. A panel that floats over the center does not
    // count. While the panel that shows the scene (PanelEntry::showsScene) is drawn, it is the part of its
    // window that it leaves to the scene (Panel::SceneArea). Nothing before a frame drew the tools.
    [[nodiscard]] std::optional<render::ClipRect> SceneArea() const noexcept;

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

    // The arrangement was checked by Create.
    ToolShell(debug::Logger& log, const ToolArrangement& arrangement);

    std::unique_ptr<State> m_state;
};

} // namespace nexum::authoring
