#include "Mu/MapTool/MapPanel.hpp"

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>

#include "Mu/CountText.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;

namespace {

constexpr float kHalfPixel = 0.5F;

[[nodiscard]] ImVec2 GuiPlace(Vec2 place) noexcept {
    return ImVec2{place.x, place.y};
}

[[nodiscard]] ImU32 GuiColor(nexum::core::Rgba8 color) noexcept {
    return IM_COL32(color.r, color.g, color.b, color.a);
}

// The place of the pointer: the middle of the pixel where it is, so the cell under it is the one whose color
// the pixel has.
[[nodiscard]] Vec2 PointerPlace() noexcept {
    const ImVec2 pointer = ImGui::GetMousePos();
    return Vec2{std::floor(pointer.x) + kHalfPixel, std::floor(pointer.y) + kHalfPixel};
}

// The wheel and the drag over the item that ImGui has just made, the place of the map.
void TakePointer(MapView& view) {
    const float wheel = ImGui::GetIO().MouseWheel;
    if (ImGui::IsItemHovered() && wheel != 0.0F) {
        view.ZoomAround(PointerPlace(), wheel);
    }
    // A press that never went farther than the threshold of ImGui is a click, and does not move the map. The
    // first motion of a drag has what the pointer moved since the press.
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(ImGuiMouseButton_Left)) {
        const ImVec2 motion = ImGui::GetMouseDragDelta(ImGuiMouseButton_Left);
        ImGui::ResetMouseDragDelta(ImGuiMouseButton_Left);
        view.MoveBy(Vec2{motion.x, motion.y});
    }
}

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

// The line under the map: the cell under the pointer, or the size of the map without one.
void DrawCellLine(const AttributeGrid& grid, std::optional<GridCell> cell) {
    nexum::debug::LogLine line;
    const std::optional<std::uint8_t> value = cell ? grid.At(*cell) : std::nullopt;
    if (value) {
        line.Append("Célula (").AppendNumber(static_cast<std::uint64_t>(cell->x)).Append(", ");
        line.AppendNumber(static_cast<std::uint64_t>(cell->y)).Append("), valor ").AppendNumber(*value);
        line.Append(": ");
        AppendAttributeNames(line, *value);
    } else {
        const std::size_t cells = std::size_t{grid.Columns()} * grid.Rows();
        line.AppendNumber(grid.Columns()).Append(" × ").AppendNumber(grid.Rows()).Append(" ");
        line.Append(NameOfCount(cells, "célula", "células"));
        line.Append(". Passe o ponteiro sobre uma delas.");
    }
    const std::string_view text = line.View();
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

} // namespace

MapPanel::MapPanel(const MapOpening& opening, MapView& view, nexum::render::TextureStore& textures,
                   nexum::debug::Logger& log)
    : m_opening(&opening), m_view(&view), m_image(textures, log) {}

void MapPanel::Draw() {
    const AskedMap& asked = m_opening->Asked();
    m_view->Follow(asked);
    m_image.Follow(asked, m_view->Layers());
    const std::optional<nexum::render::TextureHandle> texture = m_image.Texture();
    if (asked.state != AskedMapState::Open || !asked.grid || !texture) {
        DrawWithoutMap(asked);
        return;
    }
    DrawMap(*asked.grid, *texture);
}

void MapPanel::DrawWithoutMap(const AskedMap& asked) const {
    switch (asked.state) {
    case AskedMapState::None:
        ImGui::TextUnformatted("Nenhum mapa aberto.");
        break;
    case AskedMapState::Reading:
        ImGui::TextUnformatted("Lendo o mapa...");
        break;
    case AskedMapState::Refused:
        ImGui::TextWrapped("O mapa não abriu: %s", asked.refusal.c_str());
        break;
    case AskedMapState::Open:
        ImGui::TextWrapped("A placa de vídeo recusou a imagem do mapa: %s", m_image.Refusal().c_str());
        break;
    }
}

void MapPanel::DrawMap(const AttributeGrid& grid, nexum::render::TextureHandle texture) {
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const Vec2 size{std::floor(room.x), std::floor(room.y - ImGui::GetTextLineHeightWithSpacing())};
    if (size.x < 1.0F || size.y < 1.0F) {
        return;
    }
    m_view->SetArea(ScreenArea{.corner = Vec2{corner.x, corner.y}, .size = size});
    // It takes the drag, which would move the window of the panel.
    ImGui::InvisibleButton("map", GuiPlace(size));
    TakePointer(*m_view);
    const bool pointed = ImGui::IsItemHovered();
    ImDrawList& list = *ImGui::GetWindowDrawList();
    list.PushClipRect(corner, ImVec2{corner.x + size.x, corner.y + size.y}, true);
    DrawImage(*m_view, grid, texture, list);
    if (m_view->ShowsLines()) {
        DrawLines(*m_view, list);
    }
    list.PopClipRect();
    DrawCellLine(grid, pointed ? m_view->CellAt(PointerPlace()) : std::nullopt);
}

} // namespace mu::maptool
