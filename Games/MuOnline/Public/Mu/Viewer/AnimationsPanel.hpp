#pragma once

// The panel Animations of the shell of the authoring tools (CA-12 of slice 5; the plan, "O visualizador com
// os painéis"), only in the development build: the clips of the model that the viewer shows, a line each,
// marked for the clip that plays, and a click on one plays it as the arrows do (ModelViewer::ChooseClip) and
// chooses it, for the Inspector. The choice of a clip belongs to its model: when the viewer opens another
// model, the panel takes the choice back (the notes of T16 and T18 of slice 5). The panel draws with ImGui
// through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its command, which the
// clicks call, has nothing of ImGui. The texts of the panel are in Portuguese, as the menu of the shell, and
// the clips are counted from 1, as the log of the viewer counts them.

#include <cstddef>
#include <string>
#include <string_view>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"

namespace mu::viewer {

// The title of the kind of thing that the panel chooses, a clip of the model shown, as the Inspector shows it
// (nexum::authoring::ToolShell::AddSelectionKind).
inline constexpr std::string_view kAnimationKindTitle = "Animação";

class AnimationsPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the left side of the default arrangement, in a tab beside the panel Models.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Animations", .title = "Animações", .side = nexum::authoring::PanelSide::Left};

    // `viewer` and `choice` must outlive the panel. `animationKind` is the kind of a clip in the shell whose
    // choice is `choice`, and the value of a clip chosen is its number in the model, counted from 0.
    AnimationsPanel(ModelViewer& viewer, nexum::authoring::Selection& choice,
                    nexum::authoring::SelectionKind animationKind);

    // Takes back the choice of a clip whose model the viewer no longer shows, then draws: without a model
    // shown, that there is none; with one, how many clips it has, and the line of each clip, with its number
    // counted from 1 and its keys, marked for the clip that plays (ModelViewer::Clip). Only the lines in
    // sight are drawn. A click on a line does what Choose does. A frame asks for no memory (INV-13).
    void Draw() override;

    // Plays the clip `clip` of the model shown, counted from 0, from its key 0, as the arrows do
    // (ModelViewer::ChooseClip), and chooses it. A clip that the model does not have, or no model shown,
    // changes nothing.
    void Choose(std::size_t clip);

private:
    // Takes back the choice of a clip when the viewer no longer shows the model it belongs to: no model, or
    // another one (ModelViewer::ModelName). A choice of another kind stays.
    void ForgetClipOfOtherModel() noexcept;
    void DrawLines();

    ModelViewer* m_viewer;
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_animationKind;
    // The model shown when the panel chose a clip last.
    std::string m_chosenModel;
};

} // namespace mu::viewer
