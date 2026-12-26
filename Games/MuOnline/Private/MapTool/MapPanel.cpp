#include "Mu/MapTool/MapPanel.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <ranges>
#include <string_view>

#include "GuiShapes.hpp"
#include "MarkDrawing.hpp"
#include "Mu/CountText.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/Rules/HeroWalk.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Authoring/GuiTexture.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;

namespace {

constexpr float kHalfPixel = 0.5F;
// How far the frames around what is chosen go from its pixels. The dark one is the last pixel of them.
constexpr float kChosenFrame = 3.0F;

// The place of the pointer: the middle of the pixel where it is, so the cell under it is the one whose color
// the pixel has.
[[nodiscard]] Vec2 PointerPlace() noexcept {
    const ImVec2 pointer = ImGui::GetMousePos();
    return Vec2{std::floor(pointer.x) + kHalfPixel, std::floor(pointer.y) + kHalfPixel};
}

// Whether the pointer went as far as a drag in the frame in which the button went up, which ImGui does not
// count as one: a quick drag may end in the same frame as its motion.
[[nodiscard]] bool LetGoFarFromThePress(ImGuiMouseButton button) {
    const ImVec2 motion = ImGui::GetMouseDragDelta(button, 0.0F);
    const float threshold = ImGui::GetIO().MouseDragThreshold;
    return (motion.x * motion.x) + (motion.y * motion.y) >= threshold * threshold;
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

// A frame of `width` pixels around the pixels from `low` up to `high`, which are already outside.
void DrawFrame(Vec2 low, Vec2 high, float width, ImU32 color, ImDrawList& list) {
    const ImVec2 outerLow{low.x - width, low.y - width};
    const ImVec2 outerHigh{high.x + width, high.y + width};
    list.AddRectFilled(outerLow, ImVec2{outerHigh.x, low.y}, color);
    list.AddRectFilled(ImVec2{outerLow.x, high.y}, outerHigh, color);
    list.AddRectFilled(ImVec2{outerLow.x, low.y}, ImVec2{low.x, high.y}, color);
    list.AddRectFilled(ImVec2{high.x, low.y}, ImVec2{outerHigh.x, high.y}, color);
}

// The two frames around what is chosen, whose pixels go from `low` up to `high`, which are already outside.
void DrawChosen(Vec2 low, Vec2 high, ImDrawList& list) {
    DrawFrame(low, high, kChosenFrame, GuiColor(kChosenCellEdgeColor), list);
    DrawFrame(low, high, kChosenFrame - 1.0F, GuiColor(kChosenCellColor), list);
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
    DrawChosen(low, high, list);
}

// The way that the character still has, and the cell where the player sends it.
void DrawOrders(const MapView& view, const HeroOrders& orders, ImDrawList& list) {
    if (!orders.Way().empty()) {
        DrawWay(list, view, orders.Way());
    }
    if (const std::optional<GridCell> target = orders.Target()) {
        DrawTarget(list, view.MiddleOf(*target));
    }
}

// The lines of the walks whose way nobody knows, and then the marks, with the frames of the chosen one.
void DrawMarks(const MapView& view, const ObjectMarks& marks, std::optional<world::ObjectId> chosen,
               ImDrawList& list) {
    for (const ObjectMark& mark : marks.Marks()) {
        if (mark.from) {
            DrawWalk(list, view.MiddleOf(*mark.from), view.PlaceOf(mark.middle), mark.kind);
        }
    }
    // The first ones are drawn last, over the others.
    for (const ObjectMark& mark : std::views::reverse(marks.Marks())) {
        const Vec2 place = view.PlaceOf(mark.middle);
        const float radius = RadiusOf(mark.kind);
        // Under the mark and its short line, which goes over the frames.
        if (chosen == mark.id) {
            DrawChosen(Vec2{place.x - radius, place.y - radius}, Vec2{place.x + radius, place.y + radius},
                       list);
        }
        if (mark.facing) {
            DrawFacing(list, place, mark.kind, *mark.facing);
        }
        DrawMark(list, place, mark.kind, radius);
    }
}

// Why a click does not have the character walk.
[[nodiscard]] const char* TextOf(WalkRefusal refusal) noexcept {
    switch (refusal) {
    case WalkRefusal::NoSession:
        return "O personagem não anda: não há uma sessão.";
    case WalkRefusal::NotInWorldYet:
        return "O personagem não anda: ele ainda não entrou no mundo.";
    case WalkRefusal::SessionOver:
        return "O personagem não anda: a sessão terminou.";
    case WalkRefusal::Replay:
        return "O personagem não anda com o clique num replay: ele repete a gravação.";
    case WalkRefusal::OtherMap:
        return "O personagem não anda: o mapa aberto não é o dele.";
    case WalkRefusal::NoGrid:
        return "O personagem não anda: falta a grade do mapa dele.";
    case WalkRefusal::OtherState:
        break;
    }
    return "O personagem não anda: o mapa aberto é outro estado do mapa dele.";
}

// The line under the map: the cell under the pointer, with its attributes when the grid is there, or, without
// a cell, the size of the map.
void DrawCellLine(const std::optional<AttributeGrid>& grid, std::optional<GridCell> cell) {
    nexum::debug::LogLine line;
    if (cell) {
        line.Append("Célula (").AppendNumber(static_cast<std::uint64_t>(cell->x)).Append(", ");
        line.AppendNumber(static_cast<std::uint64_t>(cell->y)).Append(")");
        if (const std::optional<std::uint8_t> value = grid ? grid->At(*cell) : std::nullopt) {
            line.Append(", valor ").AppendNumber(*value).Append(": ");
            AppendAttributeNames(line, *value);
        }
    } else if (grid) {
        const std::size_t cells = std::size_t{grid->Columns()} * grid->Rows();
        line.AppendNumber(grid->Columns()).Append(" × ").AppendNumber(grid->Rows()).Append(" ");
        line.Append(NameOfCount(cells, "célula", "células"));
        line.Append(". Passe o ponteiro sobre uma delas.");
    }
    const std::string_view text = line.View();
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

} // namespace

MapPanel::MapPanel(const MapOpening& opening, MapView& view, const SessionOnMap& session,
                   const MapChoice& choice, nexum::render::TextureStore& textures, nexum::debug::Logger& log)
    : m_opening(&opening), m_view(&view), m_session(session.map), m_client(session.client), m_choice(choice),
      m_orders(session.client, *session.map), m_image(textures, log) {}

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
    if (showsObjects) {
        m_marks.Follow(m_session->Places(), *m_view);
        DrawNotices();
    } else {
        m_marks.Clear();
    }
    m_orders.Follow(*m_view);
    DrawWalkNotices();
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

void MapPanel::DrawNotices() const {
    if (const auto changes = static_cast<std::size_t>(m_session->World().TerrainChanges()); changes > 0) {
        ImGui::TextWrapped("Nesta sessão, o servidor mudou células %zu %s. O que mudou não está pintado.",
                           changes, NameOfCount(changes, "vez", "vezes"));
    }
    if (const std::size_t outside = m_marks.OutsideTheMap(); outside > 0) {
        ImGui::TextWrapped("%zu %s fora deste mapa, sem marca.", outside,
                           NameOfCount(outside, "objeto", "objetos"));
    }
    if (const std::size_t past = m_marks.PastTheMost(); past > 0) {
        ImGui::TextWrapped("O mapa mostra até %zu marcas: %zu %s sem marca.", ObjectMarks::kMost, past,
                           NameOfCount(past, "objeto ficou", "objetos ficaram"));
    }
}

void MapPanel::DrawWalkNotices() const {
    if (const std::optional<WalkRefusal> refusal = m_orders.Refusal()) {
        ImGui::TextWrapped("%s", TextOf(*refusal));
    }
    const rules::HeroWalk* const hero = m_client != nullptr ? m_client->WalkOfHero() : nullptr;
    if (hero == nullptr) {
        return;
    }
    if (const std::size_t corrections = m_client->CorrectionsOfHero(); corrections > 0) {
        ImGui::TextWrapped("O servidor corrigiu a posição do personagem %zu %s.", corrections,
                           NameOfCount(corrections, "vez", "vezes"));
    }
    if (const std::size_t unanswered = hero->Counts().unanswered; unanswered > 0) {
        ImGui::TextWrapped("O servidor não respondeu a %zu %s de andar.", unanswered,
                           NameOfCount(unanswered, "pedido", "pedidos"));
    }
}

void MapPanel::TakePointer(const AskedMap& asked, bool letGo) {
    const float wheel = ImGui::GetIO().MouseWheel;
    if (ImGui::IsItemHovered() && wheel != 0.0F) {
        m_view->ZoomAround(PointerPlace(), wheel);
    }
    if (ImGui::IsItemActivated()) {
        m_dragged = false;
        // ImGui keeps the item for the button that went down first, and gives the left one for both at once.
        m_button = ImGui::IsMouseClicked(ImGuiMouseButton_Left) ? MapButton::Left : MapButton::Right;
    }
    const bool isLeft = m_button == MapButton::Left;
    const ImGuiMouseButton button = isLeft ? ImGuiMouseButton_Left : ImGuiMouseButton_Right;
    // A press that never went farther than the threshold of ImGui is a click, and does not move the map. The
    // first motion of a drag has what the pointer moved since the press.
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(button)) {
        m_dragged = true;
        if (isLeft) {
            const ImVec2 motion = ImGui::GetMouseDragDelta(button);
            ImGui::ResetMouseDragDelta(button);
            m_view->MoveBy(Vec2{motion.x, motion.y});
            m_session->SetFollowsHero(false);
        }
    }
    if (!letGo || m_dragged || LetGoFarFromThePress(button)) {
        return;
    }
    if (isLeft) {
        ChooseAt(asked, PointerPlace());
    } else {
        WalkTo(PointerPlace());
    }
}

void MapPanel::ChooseAt(const AskedMap& asked, Vec2 place) {
    // The mark of the character may come before its object, which is then not there to be chosen.
    const std::optional<world::ObjectId> object = m_marks.At(place, *m_view);
    if (object && m_session->World().Find(*object) != nullptr) {
        m_choice.ChooseObject(*object);
        return;
    }
    const std::optional<GridCell> cell = m_view->CellAt(place);
    if (cell && asked.grid) {
        m_choice.ChooseCell(asked.opening, *cell);
    }
}

void MapPanel::WalkTo(Vec2 place) {
    // The mark of the character itself, which may cover many cells of a map seen from far, is no target.
    const std::optional<world::ObjectId> object = m_marks.At(place, *m_view);
    if (object && !IsHero(m_session->World().HeroState(), *object)) {
        if (const std::optional<ObjectPlace> there = m_session->Places().PlaceOf(*object)) {
            m_orders.WalkTo(there->cell);
        }
        return;
    }
    if (const std::optional<GridCell> cell = m_view->CellAt(place)) {
        m_orders.WalkTo(*cell);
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
    TakePointer(asked, letGo);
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
    if (m_session->ShowsObjects()) {
        DrawOrders(*m_view, m_orders, list);
    }
    DrawMarks(*m_view, m_marks, m_choice.Object(), list);
    list.PopClipRect();
    DrawCellLine(asked.grid, pointed ? m_view->CellAt(PointerPlace()) : std::nullopt);
}

} // namespace mu::maptool
