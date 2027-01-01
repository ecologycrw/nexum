#include "Mu/MapTool/LayersPanel.hpp"

#include <cstdint>

#include "GuiShapes.hpp"
#include "Mu/CountText.hpp"
#include "Mu/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::maptool {

using ground::SlopeLight;
using nexum::core::Rgba8;
using nexum::core::Vec2;

namespace {

// The color, the key with the name, and the count.
constexpr int kColumns = 3;
// The count of every cell of the largest map, 4,096 by 4,096, which the column of the counts has room for.
constexpr const char* kWidestCount = "16777216";

// A square of the color, as tall as a key.
void DrawColor(Rgba8 color) {
    const float side = ImGui::GetFrameHeight();
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    ImGui::GetWindowDrawList()->AddRectFilled(corner, ImVec2{corner.x + side, corner.y + side},
                                              GuiColor(color));
    ImGui::Dummy(ImVec2{side, side});
}

} // namespace

LayersPanel::LayersPanel(const MapOpening& opening, MapView& view, ground::GroundLoading* ground)
    : m_opening(&opening), m_view(&view), m_ground(ground) {}

void LayersPanel::Draw() {
    m_middles = {};
    m_slopesKey.reset();
    if (m_ground != nullptr) {
        DrawSlopes();
    }
    const AskedMap& asked = m_opening->Asked();
    const LayerCounts* const counts = asked.state == AskedMapState::Open ? &asked.counts : nullptr;
    if (counts != nullptr) {
        ImGui::Text("%zu %s no mapa", counts->cells, NameOfCount(counts->cells, "célula", "células"));
    } else {
        ImGui::TextWrapped("Sem um mapa aberto, não há o que contar.");
    }
    // The arrangement keeps the windows, and not the columns of a table.
    if (ImGui::BeginTable("layers", kColumns,
                          ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_NoSavedSettings)) {
        DrawLines(counts);
        ImGui::EndTable();
    }
    ImGui::TextWrapped("Em \"%s\", o servidor recusa o passo.", kOnlyClientWalksName);
    ImGui::TextWrapped("Uma célula com mais de um atributo conta em cada um deles: a soma pode passar do "
                       "total do mapa.");
}

// In one line: in the window that the arrangement was chosen for, the rest of the panel then still fits, also
// before a map opens, and no bar to scroll it covers the last digit of the counts.
void LayersPanel::DrawSlopes() {
    bool isShaded = m_ground->Slopes() == SlopeLight::Source2021;
    if (ImGui::Checkbox("Sombra nas encostas (2021)", &isShaded)) {
        m_ground->UseSlopes(isShaded ? SlopeLight::Source2021 : SlopeLight::MuMain);
    }
    m_slopesKey = LastItemMiddle();
    ImGui::Separator();
}

void LayersPanel::DrawLines(const LayerCounts* counts) {
    ImGui::TableSetupColumn("color");
    ImGui::TableSetupColumn("key");
    ImGui::TableSetupColumn("count", ImGuiTableColumnFlags_WidthFixed, ImGui::CalcTextSize(kWidestCount).x);
    LayersOn layers = m_view->Layers();
    for (std::size_t line = 0; line < kAttributeLayers.size(); ++line) {
        const AttributeLayer& layer = kAttributeLayers[line];
        const int others = layers.attributes & ~layer.bit;
        bool on = (layers.attributes & layer.bit) != 0;
        DrawLine(line, layer.name, layer.color, on, counts != nullptr ? &counts->attributes[line] : nullptr);
        layers.attributes = static_cast<std::uint8_t>(on ? others | layer.bit : others);
    }
    DrawLine(kGroundLine, kGroundName, kGroundColor, layers.ground,
             counts != nullptr ? &counts->ground : nullptr);
    DrawLine(kOnlyClientWalksLine, kOnlyClientWalksName, kOnlyClientWalksColor, layers.onlyClientWalks,
             counts != nullptr ? &counts->onlyClientWalks : nullptr);
    m_view->SetLayers(layers);
}

void LayersPanel::DrawLine(std::size_t line, const char* name, Rgba8 color, bool& on,
                           const std::size_t* count) {
    ImGui::TableNextRow();
    ImGui::TableNextColumn();
    DrawColor(color);
    const Vec2 colorMiddle = LastItemMiddle();
    ImGui::TableNextColumn();
    ImGui::Checkbox(name, &on);
    m_middles[line] = LineMiddles{.color = colorMiddle, .key = LastItemMiddle()};
    ImGui::TableNextColumn();
    if (count != nullptr) {
        ImGui::AlignTextToFramePadding();
        // The last digit at the right edge of the column, which is narrower in a window so low that a bar
        // scrolls the panel: then the spaces before the digits begin before it.
        const float room = ImGui::GetContentRegionAvail().x;
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + room - ImGui::CalcTextSize(kWidestCount).x);
        ImGui::Text("%8zu", *count);
    }
}

std::optional<LayersPanel::LineMiddles> LayersPanel::Middles(std::size_t line) const noexcept {
    return line < m_middles.size() ? m_middles[line] : std::nullopt;
}

} // namespace mu::maptool
