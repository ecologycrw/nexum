#include "Mu/Viewer/AnimationInspector.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::viewer {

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
    // While a model is shown, the name of the model the viewer opened last is its name.
    const std::string_view name = m_viewer->ModelName();
    ImGui::Text("Animação %zu de %zu do modelo %.*s", clip + 1, clips.size(), static_cast<int>(name.size()),
                name.data());
    if (chosen.keyCount == 0) {
        ImGui::TextUnformatted("Sem chaves: a pose de referência");
    } else if (chosen.keyCount == 1) {
        ImGui::TextUnformatted("1 chave");
    } else {
        ImGui::Text("%u chaves", static_cast<unsigned>(chosen.keyCount));
    }
    ImGui::Text("Fim da animação: %s",
                m_viewer->End() == nexum::animation::ClipEnd::Repeat ? "Repetir" : "Parar no fim");
    ImGui::Text("Trava da raiz (X e Y): %s", chosen.lockRootXY ? "sim" : "não");
}

} // namespace mu::viewer
