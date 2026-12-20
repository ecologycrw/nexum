#pragma once

// The inspector of an animation in the shell of the authoring tools (CA-12 of slice 5; the plan, "A escolha e
// o Inspetor"), only in the development build: what the Inspector shows when a clip of the model shown is
// chosen (the panel Animations chooses it, with its number counted from 0 as the value). It shows, from what
// the converted cache and the model viewer already have: the clip, counted from 1 as the panel Animations
// counts it, and its model; its keys; the end that the clip plays with (ModelViewer::End): since slice 6, the
// one of the game in a state of a character or of a monster, from its data (ADR 0037), until it is changed by
// hand, and otherwise the one chosen in the viewer (the keys E and the panel Controls); and whether the root
// keeps its X and Y while the clip plays (the lock of the root). Since slice 6, in a character or a monster
// (CA-08 of slice 6; the plan, "Os painéis"), whose clips are the actions that its states play, it shows also
// the action, and the data of each state that plays it (ModelViewer::States): the speed and the end of the
// game, where they come from, and the bonus of the speed that the viewer does not add (TD-0063). The
// inspector draws with ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and
// its texts are in Portuguese, as the menu of the shell.

#include <cstdint>

#include "Mu/Viewer/ModelViewer.hpp"
#include "Nexum/Authoring/Inspector.hpp"

namespace mu::viewer {

class AnimationInspector final : public nexum::authoring::Inspector {
public:
    // `viewer` must outlive the inspector.
    explicit AnimationInspector(const ModelViewer& viewer);

    // Draws the clip numbered `value` of the model shown: "Animação 2 de 3 do modelo monster/monster01"; its
    // keys ("4 chaves", "1 chave", or "Sem chaves: a pose de referência"); "Fim da animação: Repetir" or
    // "Parar no fim"; and "Trava da raiz (X e Y): sim" or "não". In a character or a monster, the clip is
    // the action `value` of the figure, and the first line names the figure ("Ação 2 do personagem Dark
    // Knight"), before the line of the clip, which names the model whose bones give the pose
    // ("Animação 3 de 280 do modelo player/player"); after the lines of the clip, each state of the figure
    // that plays the action, in the order of the states, with the speed and the end of the game ("Estado
    // Andar, no jogo: velocidade 0.33 (chaves por tick), Repetir"), the sources of the speed and of the end,
    // as the panel Controls says them, and the bonus of the speed, when the game adds one. Two states may
    // play the same action, as the idle and the idle in the safe zone of the Skeleton. The panel Animations
    // takes back the choice of a clip of another model only in the frames that draw it, so the clip chosen
    // may belong to a model that is no longer shown: a clip that the model shown does not have, or no model
    // shown, only says that the animation chosen is not in the model shown. A frame asks for no memory
    // (INV-13).
    void Draw(std::uint64_t value) override;

private:
    const ModelViewer* m_viewer;
};

} // namespace mu::viewer
