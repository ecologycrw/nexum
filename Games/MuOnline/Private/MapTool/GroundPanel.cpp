#include "Mu/MapTool/GroundPanel.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Mu/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::maptool {

using ground::AskedGround;
using ground::AskedGroundState;
using nexum::core::Vec2;

namespace {

// Why there is no ground.
void DrawWithoutGround(const AskedGround& asked) {
    switch (asked.state) {
    case AskedGroundState::None:
        ImGui::TextWrapped("Nenhum mapa aberto. A lista está no painel Mapas.");
        break;
    case AskedGroundState::Reading:
    case AskedGroundState::Sending:
        ImGui::TextUnformatted("Carregando o chão...");
        break;
    case AskedGroundState::Refused:
        ImGui::TextWrapped("O chão deste mapa não aparece em 3D: %s", asked.refusal.c_str());
        ImGui::TextWrapped("O mapa em 2D fica na aba Mapa.");
        break;
    case AskedGroundState::Ready:
        break;
    }
}

} // namespace

GroundPanel::GroundPanel(const ground::GroundLoading& loading, GroundView& view, SessionMap& session)
    : m_loading(&loading), m_view(&view), m_session(&session) {}

void GroundPanel::Draw() {
    m_area = {};
    m_followButton.reset();
    if (m_session->World().HeroState().loaded) {
        DrawFollowButton();
    }
    const AskedGround& asked = m_loading->Asked();
    if (!asked.ground) {
        DrawWithoutGround(asked);
    }
    DrawPlace();
    if (!asked.ground || m_area.width == 0) {
        return;
    }
    TakePointer();
    // After the pointer, so the camera is already where the person put it.
    m_session->PlaceCamera(*m_view);
    m_view->See(asked.ground->heights, m_area);
    ImGui::TextUnformatted("Arraste para andar pelo mapa. A roda aproxima e afasta.");
}

void GroundPanel::DrawFollowButton() {
    // It stays there while the camera follows the character, so the place of the ground does not change.
    ImGui::BeginDisabled(m_session->FollowsHero());
    if (ImGui::Button("Seguir o personagem")) {
        m_session->SetFollowsHero(true);
    }
    ImGui::EndDisabled();
    m_followButton = LastItemMiddle();
}

void GroundPanel::DrawPlace() {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const ImVec2 size{std::floor(room.x), std::floor(room.y - ImGui::GetTextLineHeightWithSpacing())};
    if (size.x < 1.0F || size.y < 1.0F) {
        return;
    }
    // It takes the drag, which would move the window of the panel.
    ImGui::InvisibleButton("ground", size);
    m_area = {.x = static_cast<std::int32_t>(std::floor(corner.x)),
              .y = static_cast<std::int32_t>(std::floor(corner.y)),
              .width = static_cast<std::int32_t>(size.x),
              .height = static_cast<std::int32_t>(size.y)};
}

void GroundPanel::TakePointer() {
    const float wheel = ImGui::GetIO().MouseWheel;
    if (ImGui::IsItemHovered() && wheel != 0.0F) {
        m_view->TurnWheel(wheel);
    }
    // The first motion of a drag has what the pointer moved since the press.
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const ImVec2 pointer = ImGui::GetMousePos();
        const ImVec2 motion = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
        ImGui::ResetMouseDragDelta(ImGuiMouseButton_Left);
        const Vec2 to{pointer.x, pointer.y};
        m_view->Drag(m_area, to - Vec2{motion.x, motion.y}, to);
        m_session->SetFollowsHero(false);
    }
}

} // namespace mu::maptool
