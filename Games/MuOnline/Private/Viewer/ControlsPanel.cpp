#include "Mu/Viewer/ControlsPanel.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::viewer {

namespace animation = nexum::animation;

ControlsPanel::ControlsPanel(ModelViewer& viewer) : m_viewer(&viewer) {}

void ControlsPanel::Draw() {
    DrawState();
    DrawPause();
    DrawSpeed();
    DrawEnd();
    DrawLightAndCamera();
}

void ControlsPanel::DrawState() const {
    const std::span<const nexum::assets::ModelClip> clips = m_viewer->Clips();
    if (!m_viewer->ModelShown()) {
        ImGui::TextUnformatted("Nenhum modelo na tela.");
        return;
    }
    if (clips.empty()) {
        ImGui::TextUnformatted("O modelo não tem animações.");
        return;
    }
    const std::size_t clip = m_viewer->Clip();
    const std::uint16_t keys = clips[clip].keyCount;
    if (keys == 0) {
        ImGui::Text("Animação %zu de %zu, sem chaves: a pose de referência", clip + 1, clips.size());
    } else {
        ImGui::Text("Animação %zu de %zu, chave %.2f de %u", clip + 1, clips.size(),
                    static_cast<double>(m_viewer->Cursor().frame), static_cast<unsigned>(keys));
    }
}

void ControlsPanel::DrawPause() {
    bool paused = m_viewer->Paused();
    if (ImGui::Checkbox("Pausa", &paused)) {
        m_viewer->SetPaused(paused);
    }
    KeepMiddle(Control::Pause);
    ImGui::SameLine();
    ImGui::BeginDisabled(!m_viewer->Paused());
    if (ImGui::Button("Um tick")) {
        m_viewer->StepOneTick();
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::OneTick);
}

void ControlsPanel::DrawSpeed() {
    const std::uint32_t steps = m_viewer->SpeedSteps();
    // A held button repeats its step, as a held key does.
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    ImGui::BeginDisabled(steps == 0);
    if (ImGui::Button("-") && steps > 0) {
        m_viewer->SetSpeedSteps(steps - 1);
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::Slower);
    ImGui::SameLine();
    ImGui::BeginDisabled(steps >= kMostSpeedSteps);
    if (ImGui::Button("+")) {
        m_viewer->SetSpeedSteps(steps + 1);
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::Faster);
    ImGui::PopItemFlag();
    ImGui::SameLine();
    ImGui::Text("Velocidade: %.2f (chaves por tick)", static_cast<double>(m_viewer->Speed()));
}

void ControlsPanel::DrawEnd() {
    const animation::ClipEnd end = m_viewer->End();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Fim da animação:");
    ImGui::SameLine();
    if (ImGui::RadioButton("Repetir", end == animation::ClipEnd::Repeat)) {
        m_viewer->SetEnd(animation::ClipEnd::Repeat);
    }
    KeepMiddle(Control::Repeat);
    ImGui::SameLine();
    if (ImGui::RadioButton("Parar no fim", end == animation::ClipEnd::StopAtEnd)) {
        m_viewer->SetEnd(animation::ClipEnd::StopAtEnd);
    }
    KeepMiddle(Control::StopAtEnd);
}

void ControlsPanel::DrawLightAndCamera() {
    bool lightOn = m_viewer->LightOn();
    if (ImGui::Checkbox("Luz pela direção", &lightOn)) {
        m_viewer->SetLightOn(lightOn);
    }
    KeepMiddle(Control::Light);
    ImGui::SameLine();
    ImGui::BeginDisabled(m_viewer->Camera() == nullptr);
    if (ImGui::Button("Câmera ao começo")) {
        m_viewer->ResetCamera();
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::Camera);
}

void ControlsPanel::KeepMiddle(Control control) noexcept {
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    m_middles[static_cast<std::size_t>(control)] =
        nexum::core::Vec2{(min.x + max.x) / 2.0F, (min.y + max.y) / 2.0F};
}

std::optional<nexum::core::Vec2> ControlsPanel::Middle(Control control) const noexcept {
    return m_middles[static_cast<std::size_t>(control)];
}

} // namespace mu::viewer
