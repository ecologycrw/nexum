#pragma once

// The panel Controls of the shell of the authoring tools (CA-12 of slice 5; the plan, "O visualizador com os
// painéis"), only in the development build: the controls of the clip, the light and the camera of the model
// viewer, each one calling the command that its key calls (ModelViewer.hpp): the pause (Space), one tick
// while paused (.), the speed lower and higher (- and +, repeated while the button is held, as a held key
// repeats them), the end of the clip (E), the light (L) and the camera back to where it started (Home). Above
// them, the clip that plays and its key. Since slice 6 (CA-09), while a state of a character or of a monster
// plays, the panel also says whether its speed and its end are those of the game or were changed by hand,
// with those of the game and their sources, and has the button "Voltar à do jogo"
// (ModelViewer::BackToGame); with a loose model, it is as in slice 5. The panel draws with ImGui through the
// single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts are in Portuguese, as the
// menu of the shell; the sources come from the data.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::viewer {

class ControlsPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the bottom of the default arrangement, under the scene.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Controls", .title = "Controles", .side = nexum::authoring::PanelSide::Bottom};

    // The controls of the panel, and the command each one calls.
    enum class Control : std::uint8_t {
        // A box: SetPaused.
        Pause,
        // A button, only while paused: StepOneTick.
        OneTick,
        // Two buttons, which repeat while held: SetSpeedSteps one step lower and one higher, as - and +.
        Slower,
        Faster,
        // Two choices of the end of the clip: SetEnd.
        Repeat,
        StopAtEnd,
        // A box: SetLightOn.
        Light,
        // A button, only with the camera of a model shown: ResetCamera.
        Camera,
        // A button, drawn only while a state plays, which takes a click only when its speed or its end was
        // changed by hand: BackToGame.
        BackToGame,
    };
    static constexpr std::size_t kControlCount = 9;
    static_assert(static_cast<std::size_t>(Control::BackToGame) + 1 == kControlCount);

    // `viewer` must outlive the panel.
    explicit ControlsPanel(ModelViewer& viewer);

    // Draws, from the top: the clip that plays, counted from 1, and its key, or the state that plays, with
    // its action, and its key, or that no model is shown; then the controls, each with the state of the
    // viewer: "Pausa" and "Um tick"; the speed, with "-" and "+" and the keys per tick; the end, "Repetir" or
    // "Parar no fim"; while a state plays, after the speed and after the end, "a do jogo" and "o do jogo", or
    // that they are by hand, with those of the game, then the sources of the speed and of the end, that the
    // game adds a bonus to the speed when it does (TD-0063), and "Voltar à do jogo"; "Luz pela direção"; and
    // "Câmera ao começo". A control whose command would change nothing is drawn, but takes no click: "Um
    // tick" without the pause, "-" at the speed 0, "+" at 5 or faster, "Voltar à do jogo" with the speed and
    // the end of the game, and "Câmera ao começo" without a model shown. A speed of the game is written as
    // the data give it (0.231), and a speed by hand with two decimals (0.25). A frame asks for no memory
    // (INV-13).
    void Draw() override;

    // The middle of `control` in the last frame that drew the panel, in pixels of the target of the shell,
    // where a click reaches it; nothing before the first. The tests click the controls there.
    [[nodiscard]] std::optional<nexum::core::Vec2> Middle(Control control) const noexcept;

private:
    void DrawState() const;
    void DrawPause();
    void DrawSpeed();
    void DrawEnd();
    // While a state plays: the sources of its speed and of its end, the bonus, and "Voltar à do jogo".
    void DrawGame();
    void DrawLightAndCamera();
    // Keeps the middle of the item that ImGui drew last, the control `control`.
    void KeepMiddle(Control control) noexcept;

    ModelViewer* m_viewer;
    std::array<std::optional<nexum::core::Vec2>, kControlCount> m_middles{};
};

} // namespace mu::viewer
