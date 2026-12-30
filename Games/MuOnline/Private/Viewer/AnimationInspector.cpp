#include "Mu/Viewer/AnimationInspector.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "Mu/Assets/CacheNames.hpp"
#include "Mu/Characters/CharactersData.hpp"
#include "Mu/CountText.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/AssetLoading/ModelLoader.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::viewer {

namespace {

// The end, as the panel Controls names it.
[[nodiscard]] const char* EndName(nexum::animation::ClipEnd end) noexcept {
    return end == nexum::animation::ClipEnd::Repeat ? "Repetir" : "Parar no fim";
}

// A state that plays the action chosen: its speed and its end in the game, and where they come from, as the
// panel Controls says them for the state that plays.
void StateText(const StateOfFigure& state) {
    ImGui::Text("Estado %s, no jogo: velocidade %g (chaves por tick), %s", state.name.c_str(),
                static_cast<double>(state.timing.speed), EndName(state.timing.end));
    if (state.speedSource == state.actionSource) {
        ImGui::TextWrapped("Fonte da velocidade e do fim: %s", state.speedSource.c_str());
    } else {
        ImGui::TextWrapped("Fonte da velocidade: %s", state.speedSource.c_str());
        ImGui::TextWrapped("Fonte do fim: %s", state.actionSource.c_str());
    }
    if (state.bonus == characters::SpeedBonus::Attack) {
        ImGui::TextWrapped(
            "O jogo soma à velocidade o bônus da velocidade de ataque, que o visualizador não tem.");
    }
}

} // namespace

AnimationInspector::AnimationInspector(const ModelViewer& viewer) : m_viewer(&viewer) {}

void AnimationInspector::Draw(std::uint64_t value) {
    // None without a model shown.
    const std::span<const nexum::assets::ModelClip> clips = m_viewer->Clips();
    if (value >= clips.size()) {
        ImGui::TextUnformatted("A animação escolhida não está no modelo na tela.");
        return;
    }
    const auto clip = static_cast<std::size_t>(value);
    const nexum::assets::ModelClip& chosen = clips[clip];
    // While a model is shown, the name of the model the viewer opened last is its name; in a character or a
    // monster, the name of its form or of the monster.
    const std::string_view name = m_viewer->ModelName();
    // None for a loose model.
    const std::span<const StateOfFigure> states = m_viewer->States();
    if (states.empty()) {
        ImGui::Text("Animação %zu de %zu do modelo %.*s", clip + 1, clips.size(),
                    static_cast<int>(name.size()), name.data());
    } else {
        // Only a character and a monster have states.
        ImGui::Text("Ação %zu do %s %.*s", clip,
                    m_viewer->Kind() == FigureKind::Character ? "personagem" : "monstro",
                    static_cast<int>(name.size()), name.data());
        // The clips are those of the model shown, which gives the pose.
        const std::string_view model = assets::ModelNameOf(m_viewer->Shown()->name);
        ImGui::Text("Animação %zu de %zu do modelo %.*s", clip + 1, clips.size(),
                    static_cast<int>(model.size()), model.data());
    }
    if (chosen.keyCount == 0) {
        ImGui::TextUnformatted("Sem chaves: a pose de referência");
    } else {
        ImGui::Text("%u %s", static_cast<unsigned>(chosen.keyCount),
                    NameOfCount(chosen.keyCount, "chave", "chaves"));
    }
    ImGui::Text("Fim da animação: %s", EndName(m_viewer->End()));
    ImGui::Text("Trava da raiz (X e Y): %s", chosen.lockRootXY ? "sim" : "não");
    for (const StateOfFigure& state : states) {
        if (state.action == clip) {
            StateText(state);
        }
    }
}

} // namespace mu::viewer
