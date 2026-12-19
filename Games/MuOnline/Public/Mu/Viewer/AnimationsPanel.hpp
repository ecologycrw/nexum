#pragma once

// The panel Animations of the shell of the authoring tools (CA-12 of slice 5; the plan, "O visualizador com
// os painéis"), only in the development build: the clips of the model that the viewer shows, a line each,
// marked for the clip that plays, and a click on one plays it as the arrows do (ModelViewer::ChooseClip) and
// chooses it, for the Inspector. Since slice 6 (CA-08), a character or a monster shows its states instead,
// each with the number of its action, marked for the state that plays, and a click on one plays it at the
// speed and with the end of the game (ModelViewer::ChooseState) and chooses its clip, for the Inspector. The
// choice of a clip belongs to its model: when the viewer opens another model, the panel takes the choice
// back (the notes of T16 and T18 of slice 5). The panel draws with ImGui through the single header of the
// shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its commands, which the clicks call, have nothing of ImGui.
// The texts of the panel are in Portuguese, as the menu of the shell; the clips are counted from 1, as the
// log of the viewer counts them, and the actions from 0, as the data of the game number them.

#include <array>
#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

#include "Mu/Characters/FigureStates.hpp"
#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::viewer {

// The title of the kind of thing that the panel chooses, a clip of the model shown, as the Inspector shows it
// (nexum::authoring::ToolShell::AddSelectionKind).
inline constexpr std::string_view kAnimationKindTitle = "Animação";

class AnimationsPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the lower left side of the default arrangement, under the tabs of the panels Models, Characters and
    // Monsters, so the states of a figure show with the list it came from and with the panel Controls (CA-13
    // of slice 6).
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Animations", .title = "Animações", .side = nexum::authoring::PanelSide::LowerLeft};

    // `viewer` and `choice` must outlive the panel. `animationKind` is the kind of a clip in the shell whose
    // choice is `choice`, and the value of a clip chosen is its number in the model, counted from 0.
    AnimationsPanel(ModelViewer& viewer, nexum::authoring::Selection& choice,
                    nexum::authoring::SelectionKind animationKind);

    // Takes back the choice of a clip whose model the viewer no longer shows, then draws: without a model
    // shown, that there is none; with a loose model, how many clips it has, and the line of each clip, with
    // its number counted from 1 and its keys, marked for the clip that plays (ModelViewer::Clip), of which
    // only the lines in sight are drawn; and with a figure with states, how many states it has, and the line
    // of each state, with its name and its action ("Andar (ação 15)"), marked for the state that plays
    // (ModelViewer::State), or, for a state whose action the model does not have, that it has not, in a line
    // that takes no click. A click on a line does what Choose or ChooseState does. A frame asks for no memory
    // (INV-13).
    void Draw() override;

    // Plays the clip `clip` of the model shown, counted from 0, from its key 0, as the arrows do
    // (ModelViewer::ChooseClip), and chooses it. A clip that the model does not have, or no model shown,
    // changes nothing.
    void Choose(std::size_t clip);
    // Plays the state at `state` of the figure shown (ModelViewer::ChooseState), and chooses the clip of its
    // action. A state that the figure does not have or cannot play, or no figure shown, changes nothing.
    void ChooseState(std::size_t state);

    // The middle of the line of the state at `state` in the last frame that drew the panel, in pixels of the
    // target of the shell, where a click reaches it; nothing for a state that it did not draw. The tests
    // click the lines there.
    [[nodiscard]] std::optional<nexum::core::Vec2> StateMiddle(std::size_t state) const noexcept;

private:
    // Takes back the choice of a clip when the viewer no longer shows the model it belongs to: no model, or
    // another one (ModelViewer::ModelName). A choice of another kind stays.
    void ForgetClipOfOtherModel() noexcept;
    void DrawLines();
    void DrawStates();
    // Chooses the clip `clip` of the model shown for the Inspector.
    void ChooseClipOfModel(std::size_t clip);

    ModelViewer* m_viewer;
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_animationKind;
    // The model shown when the panel chose a clip last.
    std::string m_chosenModel;
    // The middle of the line of each state in the last frame.
    std::array<std::optional<nexum::core::Vec2>, characters::kMostFigureStates> m_stateMiddles{};
};

} // namespace mu::viewer
