#include "Mu/Viewer/AnimationsPanel.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::viewer {

namespace {

// The keys of a clip, after its number counted from 1: "Animação 2 (sem chaves)", "(1 chave)", "(4 chaves)".
void ClipText(std::size_t number, std::uint16_t keys) {
    if (keys == 0) {
        ImGui::Text("Animação %zu (sem chaves)", number);
    } else if (keys == 1) {
        ImGui::Text("Animação %zu (1 chave)", number);
    } else {
        ImGui::Text("Animação %zu (%u chaves)", number, static_cast<unsigned>(keys));
    }
}

} // namespace

AnimationsPanel::AnimationsPanel(ModelViewer& viewer, nexum::authoring::Selection& choice,
                                 nexum::authoring::SelectionKind animationKind)
    : m_viewer(&viewer), m_choice(&choice), m_animationKind(animationKind) {}

void AnimationsPanel::Draw() {
    ForgetClipOfOtherModel();
    if (!m_viewer->ModelShown()) {
        ImGui::TextUnformatted("Nenhum modelo na tela.");
        return;
    }
    const std::size_t count = m_viewer->Clips().size();
    if (count == 1) {
        ImGui::TextUnformatted("1 animação");
    } else {
        ImGui::Text("%zu animações", count);
    }
    if (ImGui::BeginChild("clips")) {
        DrawLines();
    }
    ImGui::EndChild();
}

void AnimationsPanel::DrawLines() {
    const std::span<const nexum::assets::ModelClip> clips = m_viewer->Clips();
    // The clipper gives only the lines in sight.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(std::min<std::size_t>(clips.size(), std::numeric_limits<int>::max())));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto clip = static_cast<std::size_t>(line);
            ImGui::PushID(line);
            // The text is drawn over the line that takes the click, so it is formatted by ImGui, without a
            // label made for it.
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable("##clip", clip == m_viewer->Clip())) {
                Choose(clip);
            }
            ImGui::SameLine(left);
            ClipText(clip + 1, clips[clip].keyCount);
            ImGui::PopID();
        }
    }
}

void AnimationsPanel::Choose(std::size_t clip) {
    if (!m_viewer->ModelShown() || clip >= m_viewer->Clips().size()) {
        return;
    }
    m_viewer->ChooseClip(clip);
    // While a model is shown, the name of the model the viewer opened last is its name.
    m_chosenModel.assign(m_viewer->ModelName());
    m_choice->Choose(m_animationKind, clip);
}

void AnimationsPanel::ForgetClipOfOtherModel() noexcept {
    const std::optional<nexum::authoring::Selected> current = m_choice->Current();
    if (current && current->kind == m_animationKind &&
        (!m_viewer->ModelShown() || m_viewer->ModelName() != m_chosenModel)) {
        m_choice->Clear();
    }
}

} // namespace mu::viewer
