#pragma once

// The inspector of an animation in the shell of the authoring tools (CA-12 of slice 5; the plan, "A escolha e
// o Inspetor"), only in the development build: what the Inspector shows when a clip of the model shown is
// chosen (the panel Animations chooses it, with its number counted from 0 as the value). It shows, from what
// the converted cache and the model viewer already have: the clip, counted from 1 as the panel Animations
// counts it, and its model; its keys; the end that the clip plays with (ModelViewer::End): since slice 6, the
// one of the game in a state of a character or of a monster, from its data (ADR 0037), until it is changed by
// hand, and otherwise the one chosen in the viewer (the keys E and the panel Controls); and whether the root
// keeps its X and Y while the clip plays (the lock of the root). The inspector
// draws with ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts
// are in Portuguese, as the menu of the shell.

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
    // "Parar no fim"; and "Trava da raiz (X e Y): sim" or "não". The panel Animations takes back the choice
    // of a clip of another model only in the frames that draw it, so the clip chosen may belong to a model
    // that is no longer shown: a clip that the model shown does not have, or no model shown, only says that
    // the animation chosen is not in the model shown. A frame asks for no memory (INV-13).
    void Draw(std::uint64_t value) override;

private:
    const ModelViewer* m_viewer;
};

} // namespace mu::viewer
