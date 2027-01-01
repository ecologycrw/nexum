#pragma once

#include <cstdint>
#include <string_view>

#include "Nexum/Render/OverlayList.hpp"

namespace nexum::authoring {

// The side of the default arrangement of the shell where a panel goes. The shell builds the default
// arrangement when there is none kept: the panels of the left and of the right side, each side as tall as the
// background, those of the lower left and of the lower right side under them, as wide as them, those of the
// bottom under the center, and those of the center in what the sides leave. Panels of the same side share it
// as tabs. Without panels on the left side, those of the lower left side take all of it, and so do those of
// the lower right side on the right. The tool chooses how large each side is (SideShares).
//
// Without panels of the center, the center is always left to the scene, and no window docks over it. A tool
// with one covers the scene with it, and the scene is seen there again while the center has no panel
// (ToolShell::SceneArea).
enum class PanelSide : std::uint8_t {
    Left,
    Right,
    Bottom,
    LowerLeft,
    LowerRight,
    Center,
};

// How a panel is known to the shell (ToolShell::AddPanel).
struct PanelEntry {
    // The fixed name of the panel, which identifies it in the arrangement the shell keeps: ASCII letters,
    // digits and spaces, not empty and without a space at either end. Keep it the same from one version of
    // the program to the next, so a kept arrangement still finds the panel.
    std::string_view name;
    // The text of its line in the Tools menu and of the title of its window, in UTF-8, not empty and without
    // "##", which ImGui does not show.
    std::string_view title;
    // Where the default arrangement puts it.
    PanelSide side = PanelSide::Left;
    // Whether the scene of the program is seen through the panel, in the part of its window that it says
    // (Panel::SceneArea). A shell has at most one such panel. Its window is always docked, so nothing is
    // between it and the scene: it is not dragged out, and an arrangement that does not have it, such as one
    // kept before the panel existed, gets it in the center.
    bool showsScene = false;
};

// One tool of the shell: a window that the Tools menu opens and closes, which the developer drags, docks on
// an edge, stacks with others as tabs or lets float (docs/adr/0049-imgui-no-engine-authoring.md). A game
// writes its panels and adds them to the shell, which knows nothing of what they show (INV-03).
class Panel {
public:
    virtual ~Panel() = default;

    // Draws the content of the panel in its window, with ImGui (Nexum/Authoring/Gui.hpp), at each frame in
    // which the panel is open and its window is seen: a panel in a tab that is not chosen is not drawn. The
    // shell calls it between ToolShell::BeginFrame and ToolShell::EndFrame, so it never runs during the
    // drawing of the frame (INV-04).
    virtual void Draw() = 0;

    // The part of its window where the scene of the program is seen, in pixels of the target, as the last
    // Draw left it. The shell asks it only of a panel that shows the scene (PanelEntry::showsScene), after
    // each Draw, and paints the rest of the window under what the panel drew. An empty one shows no scene.
    [[nodiscard]] virtual render::ClipRect SceneArea() const noexcept { return {}; }

protected:
    Panel() = default;
    Panel(const Panel&) = default;
    Panel& operator=(const Panel&) = default;
    Panel(Panel&&) = default;
    Panel& operator=(Panel&&) = default;
};

} // namespace nexum::authoring
