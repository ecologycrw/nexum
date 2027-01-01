#include "Mu/MapTool/MapPanel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>

#include "CellLine.hpp"
#include "GuiShapes.hpp"
#include "MarkDrawing.hpp"
#include "Mu/CountText.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/PlainText.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;

namespace {

constexpr float kHalfPixel = 0.5F;

// The part of the image that is in the area.
void DrawImage(const MapView& view, const AttributeGrid& grid, nexum::render::TextureHandle texture,
               ImDrawList& list) {
    const CellRange cells = view.CellsInArea();
    const auto left = static_cast<float>(cells.left);
    const auto right = static_cast<float>(cells.right);
    const auto bottom = static_cast<float>(cells.bottom);
    const auto top = static_cast<float>(cells.top);
    const auto columns = static_cast<float>(grid.Columns());
    const auto rows = static_cast<float>(grid.Rows());
    // The image has the last row of the map at its top.
    list.AddImage(ImTextureRef(static_cast<ImTextureID>(nexum::authoring::GuiTexture(texture))),
                  GuiPlace(view.PlaceOf(Vec2{left, top})), GuiPlace(view.PlaceOf(Vec2{right, bottom})),
                  ImVec2{left / columns, (rows - top) / rows},
                  ImVec2{right / columns, (rows - bottom) / rows});
}

// The first pixel of a cell whose edge is at `edge`: the first one whose middle is not before the edge, as
// the GPU gives each pixel to the cell where its middle is.
[[nodiscard]] float FirstPixelFrom(float edge) noexcept {
    return std::ceil(edge - kHalfPixel);
}

// A line one pixel wide on each edge of the cells that are in the area, those of the map included.
void DrawLines(const MapView& view, ImDrawList& list) {
    const CellRange cells = view.CellsInArea();
    const ImU32 color = GuiColor(kGridLineColor);
    const Vec2 low = view.PlaceOf(Vec2{static_cast<float>(cells.left), static_cast<float>(cells.bottom)});
    const Vec2 high = view.PlaceOf(Vec2{static_cast<float>(cells.right), static_cast<float>(cells.top)});
    for (std::int32_t column = cells.left; column <= cells.right; ++column) {
        const float x = FirstPixelFrom(view.PlaceOf(Vec2{static_cast<float>(column), 0.0F}).x);
        list.AddRectFilled(ImVec2{x, high.y}, ImVec2{x + 1.0F, low.y}, color);
    }
    for (std::int32_t row = cells.bottom; row <= cells.top; ++row) {
        const float y = FirstPixelFrom(view.PlaceOf(Vec2{0.0F, static_cast<float>(row)}).y);
        list.AddRectFilled(ImVec2{low.x, y}, ImVec2{high.x, y + 1.0F}, color);
    }
}

// The frames of the chosen cell, which has at least one pixel, however far it is seen.
void DrawChosenCell(const MapView& view, GridCell cell, ImDrawList& list) {
    const auto x = static_cast<float>(cell.x);
    const auto y = static_cast<float>(cell.y);
    const Vec2 topLeft = view.PlaceOf(Vec2{x, y + 1.0F});
    const Vec2 bottomRight = view.PlaceOf(Vec2{x + 1.0F, y});
    const Vec2 low{FirstPixelFrom(topLeft.x), FirstPixelFrom(topLeft.y)};
    const Vec2 high{std::max(FirstPixelFrom(bottomRight.x), low.x + 1.0F),
                    std::max(FirstPixelFrom(bottomRight.y), low.y + 1.0F)};
    DrawChosenFrames(list, low, high);
}

// The line under the map without a cell under the pointer: the size of the map, when it has its cells.
void DrawSizeLine(const std::optional<AttributeGrid>& grid) {
    nexum::debug::LogLine line;
    if (grid) {
        const std::size_t cells = std::size_t{grid->Columns()} * grid->Rows();
        line.AppendNumber(grid->Columns()).Append(" × ").AppendNumber(grid->Rows()).Append(" ");
        line.Append(NameOfCount(cells, "célula", "células"));
        line.Append(". Passe o ponteiro sobre uma delas.");
    }
    DrawPlainText(line.View());
}

} // namespace

MapPanel::MapPanel(const MapOpening& opening, MapView& view, const SessionOnMap& session,
                   const MapChoice& choice, nexum::render::TextureStore& textures, nexum::debug::Logger& log)
    : m_opening(&opening), m_view(&view), m_session(session.map), m_choice(choice), m_people(session, choice),
      m_image(textures, log) {}

void MapPanel::Draw() {
    m_drawnOpening = 0;
    const AskedMap& asked = m_opening->Asked();
    const bool showsObjects = m_session->ShowsObjects();
    if (showsObjects && asked.state == AskedMapState::Refused) {
        m_view->FollowEmpty(asked.opening);
    } else {
        m_view->Follow(asked);
    }
    m_image.Follow(asked, m_view->Layers());
    const std::optional<nexum::render::TextureHandle> texture = m_image.Texture();
    if (!texture) {
        DrawWithoutMap(asked);
    }
    if (!m_view->HasMap() || (!texture && !showsObjects)) {
        return;
    }
    m_people.Follow(m_view->Size());
    if (showsObjects) {
        DrawChangesOfTheServer();
    }
    m_people.DrawNotices();
    DrawMap(asked, texture);
}

void MapPanel::DrawWithoutMap(const AskedMap& asked) const {
    switch (asked.state) {
    case AskedMapState::None:
        ImGui::TextWrapped("Nenhum mapa aberto. A lista está no painel Mapas.");
        break;
    case AskedMapState::Reading:
        ImGui::TextUnformatted("Lendo o mapa...");
        break;
    case AskedMapState::Refused:
        if (m_session->ShowsObjects()) {
            ImGui::TextWrapped("Falta a grade do mapa do personagem (World%u, grade %u): %s",
                               static_cast<unsigned>(asked.numbers.folder),
                               static_cast<unsigned>(asked.numbers.grid), asked.refusal.c_str());
        } else {
            ImGui::TextWrapped("O mapa não abriu: %s", asked.refusal.c_str());
        }
        break;
    case AskedMapState::Open:
        ImGui::TextWrapped("A placa de vídeo recusou a imagem do mapa: %s", m_image.Refusal().c_str());
        break;
    }
}

void MapPanel::DrawChangesOfTheServer() const {
    if (const auto changes = static_cast<std::size_t>(m_session->World().TerrainChanges()); changes > 0) {
        ImGui::TextWrapped("Nesta sessão, o servidor mudou células %zu %s. O que mudou não está pintado.",
                           changes, NameOfCount(changes, "vez", "vezes"));
    }
}

void MapPanel::TakePointer(const AskedMap& asked, const PointerUse& use) {
    if (use.wheel != 0.0F) {
        m_view->ZoomAround(PointerPlace(), use.wheel);
    }
    if (use.drag) {
        m_view->MoveBy(*use.drag);
        m_session->SetFollowsHero(false);
    }
    if (use.click) {
        m_people.Click(*use.click, asked, *m_view,
                       {.place = PointerPlace(), .cell = m_view->CellAt(PointerPlace())});
    }
}

void MapPanel::DrawMap(const AskedMap& asked, std::optional<nexum::render::TextureHandle> texture) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const Vec2 size{std::floor(room.x), std::floor(room.y - ImGui::GetTextLineHeightWithSpacing())};
    if (size.x < 1.0F || size.y < 1.0F) {
        return;
    }
    m_view->SetArea(ScreenArea{.corner = Vec2{corner.x, corner.y}, .size = size});
    // It takes the drag, which would move the window of the panel.
    const bool letGo = ImGui::InvisibleButton(
        "map", GuiPlace(size), ImGuiButtonFlags_MouseButtonLeft | ImGuiButtonFlags_MouseButtonRight);
    TakePointer(asked, m_pointer.Take(letGo));
    m_session->PlaceView();
    const bool pointed = ImGui::IsItemHovered();
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.PushClipRect(corner, ImVec2{corner.x + size.x, corner.y + size.y}, true);
    if (asked.grid && texture) {
        DrawImage(*m_view, *asked.grid, *texture, list);
        m_drawnOpening = asked.opening;
    }
    if (m_view->ShowsLines()) {
        DrawLines(*m_view, list);
    }
    if (const std::optional<CellOfMap> chosen = m_choice.Cell(asked)) {
        DrawChosenCell(*m_view, chosen->cell, list);
    }
    m_people.DrawOver(*m_view);
    list.PopClipRect();
    if (const std::optional<GridCell> cell = pointed ? m_view->CellAt(PointerPlace()) : std::nullopt) {
        DrawCellLine(asked.grid ? &*asked.grid : nullptr, *cell);
    } else {
        DrawSizeLine(asked.grid);
    }
}

} // namespace mu::maptool
