#include "Mu/MapTool/GroundPanel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <span>

#include "CellLine.hpp"
#include "GuiShapes.hpp"
#include "MarkDrawing.hpp"
#include "Mu/CountText.hpp"
#include "Mu/ItemMiddle.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace mu::maptool {

using ground::AskedGround;
using ground::AskedGroundState;
using nexum::core::Rgba8;
using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::HeightGrid;

namespace {

constexpr float kPointedEdgeWidth = 1.5F;
// The line around a cell goes as far to each side of its edge.
constexpr float kBothSides = 2.0F;

void DrawAround(ImDrawList& list, const CellSeen& cell, float width, Rgba8 color) {
    for (const Vec2 corner : std::span(cell.corners).first(cell.count)) {
        list.PathLineTo(GuiPlace(corner));
    }
    list.PathStroke(GuiColor(color), ImDrawFlags_Closed, width);
}

// The cell under the pointer: a light over its triangles, and a line around it.
void DrawPointedCell(ImDrawList& list, const CellSeen& cell) {
    // The soft edges of the two triangles would show as a line between them.
    const ImDrawListFlags flags = list.Flags;
    list.Flags &= ~ImDrawListFlags_AntiAliasedFill;
    const ImU32 color = GuiColor(kPointedCellColor);
    for (std::size_t last = 2; last < cell.count; ++last) {
        list.AddTriangleFilled(GuiPlace(cell.corners[0]), GuiPlace(cell.corners[last - 1]),
                               GuiPlace(cell.corners[last]), color);
    }
    list.Flags = flags;
    DrawAround(list, cell, kPointedEdgeWidth, kPointedCellEdgeColor);
}

// The two frames of the chosen cell, over its edges, which are slanted here.
void DrawChosenCell(ImDrawList& list, const CellSeen& cell) {
    DrawAround(list, cell, kBothSides * kChosenFrame, kChosenCellEdgeColor);
    DrawAround(list, cell, kBothSides * (kChosenFrame - 1.0F), kChosenCellColor);
}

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

GroundPanel::GroundPanel(const ground::GroundLoading& loading, const MapOpening& opening, GroundView& view,
                         const SessionOnMap& session, const MapChoice& choice)
    : m_loading(&loading), m_opening(&opening), m_view(&view), m_session(session.map), m_choice(choice),
      m_people(session, choice) {}

void GroundPanel::Draw() {
    m_area = {};
    m_followButton.reset();
    if (m_session->World().HeroState().loaded) {
        DrawFollowButton();
    }
    const AskedGround& asked = m_loading->Asked();
    if (asked.ground) {
        m_people.Follow(asked.ground->heights.Size());
        DrawNotices(asked.ground->heights);
    } else {
        DrawWithoutGround(asked);
    }
    const PointerUse use = TakePlace();
    if (!asked.ground || m_area.width == 0) {
        m_pointer.DropPress();
        return;
    }
    const bool isOver = ImGui::IsItemHovered();
    MoveCamera(use);
    // After the pointer, so the camera is already where the person put it.
    m_session->PlaceCamera(*m_view);
    const HeightGrid& heights = asked.ground->heights;
    const GroundPicture picture(m_view->See(heights, m_area), heights, Cells());
    ClickedPlace pointed{.place = PointerPlace(), .cell = std::nullopt};
    if (isOver) {
        pointed.cell = picture.CellAt(pointed.place);
    }
    if (use.click) {
        m_people.Click(*use.click, m_opening->Asked(), picture, pointed);
    }
    DrawOver(picture, pointed);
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

void GroundPanel::DrawNotices(const HeightGrid& heights) const {
    m_people.DrawNotices();
    std::size_t without = 0;
    for (const ObjectMark& mark : m_people.Marks()) {
        if (!IsOnGround(heights, Cells(), mark.middle)) {
            ++without;
        }
    }
    if (without > 0) {
        ImGui::TextWrapped("%zu %s em célula sem chão ou de altura especial, sem marca.", without,
                           NameOfCount(without, "objeto", "objetos"));
    }
}

PointerUse GroundPanel::TakePlace() {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const ImVec2 size{std::floor(room.x), std::floor(room.y - ImGui::GetTextLineHeightWithSpacing())};
    if (size.x < 1.0F || size.y < 1.0F) {
        return {};
    }
    // It takes the drag, which would move the window of the panel.
    const bool letGo = ImGui::InvisibleButton(
        "ground", size, ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    m_area = {.x = static_cast<std::int32_t>(std::floor(corner.x)),
              .y = static_cast<std::int32_t>(std::floor(corner.y)),
              .width = static_cast<std::int32_t>(size.x),
              .height = static_cast<std::int32_t>(size.y)};
    return m_pointer.Take(letGo);
}

void GroundPanel::MoveCamera(const PointerUse& use) {
    if (use.wheel != 0.0F) {
        m_view->TurnWheel(use.wheel);
    }
    if (use.drag) {
        const ImVec2 pointer = ImGui::GetMousePos();
        const Vec2 to{pointer.x, pointer.y};
        m_view->Drag(m_area, to - *use.drag, to);
        m_session->SetFollowsHero(false);
    }
}

void GroundPanel::DrawOver(const GroundPicture& picture, const ClickedPlace& pointed) const {
    ImDrawList& list = *ImGui::GetWindowDrawList();
    const ImVec2 corner{static_cast<float>(m_area.x), static_cast<float>(m_area.y)};
    const ImVec2 farCorner{corner.x + static_cast<float>(m_area.width),
                           corner.y + static_cast<float>(m_area.height)};
    list.PushClipRect(corner, farCorner, true);
    if (const auto marked = pointed.cell ? picture.CellOnGround(*pointed.cell) : std::nullopt) {
        DrawPointedCell(list, *marked);
    }
    const std::optional<CellOfMap> chosen = m_choice.Cell(m_opening->Asked());
    if (const auto marked = chosen ? picture.CellOnGround(chosen->cell) : std::nullopt) {
        DrawChosenCell(list, *marked);
    }
    m_people.DrawOver(picture);
    list.PopClipRect();
    if (pointed.cell) {
        DrawCellLine(Cells(), *pointed.cell);
    } else {
        ImGui::TextUnformatted("Arraste para andar pelo mapa. A roda aproxima e afasta.");
    }
}

const AttributeGrid* GroundPanel::Cells() const noexcept {
    const AskedMap& asked = m_opening->Asked();
    return asked.grid ? &*asked.grid : nullptr;
}

} // namespace mu::maptool
