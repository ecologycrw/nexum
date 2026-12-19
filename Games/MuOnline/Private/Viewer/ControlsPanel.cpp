#include "Mu/Viewer/ControlsPanel.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/Viewer/ItemMiddle.hpp"
#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Assets/Model.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::viewer {

namespace animation = nexum::animation;

namespace {

// The fastest speed of the buttons, as ModelViewer::SpeedUp takes it.
constexpr float kMostSpeed = static_cast<float>(kMostSpeedSteps) * kSpeedStep;

// The end, as the radio buttons name it.
[[nodiscard]] const char* EndName(animation::ClipEnd end) noexcept {
    return end == animation::ClipEnd::Repeat ? "Repetir" : "Parar no fim";
}

// The state that plays, or none.
[[nodiscard]] const StateOfFigure* PlayingState(const ModelViewer& viewer) noexcept {
    const std::optional<std::size_t> state = viewer.State();
    return state ? &viewer.States()[*state] : nullptr;
}

} // namespace

ControlsPanel::ControlsPanel(ModelViewer& viewer) : m_viewer(&viewer) {}

void ControlsPanel::Draw() {
    m_middles[static_cast<std::size_t>(Control::BackToGame)].reset();
    DrawState();
    DrawPause();
    DrawSpeed();
    DrawEnd();
    DrawGame();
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
    if (const StateOfFigure* playing = PlayingState(*m_viewer)) {
        const auto action = static_cast<unsigned>(playing->action);
        if (keys == 0) {
            ImGui::Text("Estado %s (ação %u), sem chaves: a pose de referência", playing->name.c_str(),
                        action);
        } else {
            ImGui::Text("Estado %s (ação %u), chave %.2f de %u", playing->name.c_str(), action,
                        static_cast<double>(m_viewer->Cursor().frame), static_cast<unsigned>(keys));
        }
        return;
    }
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
    const float speed = m_viewer->Speed();
    // A held button repeats its step, as a held key does.
    ImGui::PushItemFlag(ImGuiItemFlags_ButtonRepeat, true);
    ImGui::BeginDisabled(speed <= 0.0F);
    if (ImGui::Button("-")) {
        m_viewer->SlowDown();
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::Slower);
    ImGui::SameLine();
    ImGui::BeginDisabled(speed >= kMostSpeed);
    if (ImGui::Button("+")) {
        m_viewer->SpeedUp();
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::Faster);
    ImGui::PopItemFlag();
    ImGui::SameLine();
    // The speed after the click, if there was one.
    const auto shown = static_cast<double>(m_viewer->Speed());
    const StateOfFigure* playing = PlayingState(*m_viewer);
    if (playing == nullptr) {
        ImGui::Text("Velocidade: %.2f (chaves por tick)", shown);
    } else if (m_viewer->SpeedByHand()) {
        ImGui::Text("Velocidade: %.2f (chaves por tick), à mão; a do jogo: %g", shown,
                    static_cast<double>(playing->timing.speed));
    } else {
        ImGui::Text("Velocidade: %g (chaves por tick), a do jogo", shown);
    }
}

void ControlsPanel::DrawEnd() {
    const animation::ClipEnd end = m_viewer->End();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Fim da animação:");
    ImGui::SameLine();
    if (ImGui::RadioButton("Repetir", end == animation::ClipEnd::Repeat) &&
        end != animation::ClipEnd::Repeat) {
        m_viewer->SetEnd(animation::ClipEnd::Repeat);
    }
    KeepMiddle(Control::Repeat);
    ImGui::SameLine();
    if (ImGui::RadioButton("Parar no fim", end == animation::ClipEnd::StopAtEnd) &&
        end != animation::ClipEnd::StopAtEnd) {
        m_viewer->SetEnd(animation::ClipEnd::StopAtEnd);
    }
    KeepMiddle(Control::StopAtEnd);
    if (const StateOfFigure* playing = PlayingState(*m_viewer)) {
        ImGui::SameLine();
        if (m_viewer->EndByHand()) {
            ImGui::Text("(à mão; o do jogo: %s)", EndName(playing->timing.end));
        } else {
            ImGui::TextUnformatted("(o do jogo)");
        }
    }
}

void ControlsPanel::DrawGame() {
    const StateOfFigure* playing = PlayingState(*m_viewer);
    if (playing == nullptr) {
        return;
    }
    if (playing->speedSource == playing->actionSource) {
        ImGui::TextWrapped("Fonte da velocidade e do fim: %s", playing->speedSource.c_str());
    } else {
        ImGui::TextWrapped("Fonte da velocidade: %s", playing->speedSource.c_str());
        ImGui::TextWrapped("Fonte do fim: %s", playing->actionSource.c_str());
    }
    if (playing->bonus == characters::SpeedBonus::Attack) {
        ImGui::TextWrapped(
            "O jogo soma à velocidade o bônus da velocidade de ataque, que o visualizador não tem.");
    }
    ImGui::BeginDisabled(!m_viewer->SpeedByHand() && !m_viewer->EndByHand());
    if (ImGui::Button("Voltar à do jogo")) {
        m_viewer->BackToGame();
    }
    ImGui::EndDisabled();
    KeepMiddle(Control::BackToGame);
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
    m_middles[static_cast<std::size_t>(control)] = LastItemMiddle();
}

std::optional<nexum::core::Vec2> ControlsPanel::Middle(Control control) const noexcept {
    return m_middles[static_cast<std::size_t>(control)];
}

} // namespace mu::viewer
