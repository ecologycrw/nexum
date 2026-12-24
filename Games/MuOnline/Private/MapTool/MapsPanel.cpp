#include "Mu/MapTool/MapsPanel.hpp"

#include <algorithm>
#include <limits>
#include <span>

#include "Mu/CountText.hpp"
#include "Mu/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"

namespace mu::maptool {

namespace {

// What the user does when the cache does not give the maps: a cache of before slice 8 has none, and an index
// that is missing or not valid comes from an import that did not end or from another folder.
void DrawHowToHaveTheMaps() {
    ImGui::TextWrapped(
        "Para ter os mapas, importe de novo a pasta do jogo com o muimport, para este mesmo cache, e abra a "
        "ferramenta outra vez.");
}

} // namespace

MapsPanel::MapsPanel(const MapList& list, MapOpening& opening) : m_list(&list), m_opening(&opening) {}

void MapsPanel::Draw() {
    m_lines.clear();
    const char* const reason = m_list->Refusal().c_str();
    switch (m_list->State()) {
    case MapListState::Reading:
        ImGui::TextUnformatted("Lendo a lista dos mapas...");
        break;
    case MapListState::NoCache:
        ImGui::TextWrapped("Nenhum cache aberto, e a lista dos mapas vem dele: %s", reason);
        break;
    case MapListState::NoMaps:
        ImGui::TextWrapped("O cache não tem nenhum mapa: %s", reason);
        DrawHowToHaveTheMaps();
        break;
    case MapListState::Refused:
        ImGui::TextWrapped("Sem a lista dos mapas: %s", reason);
        DrawHowToHaveTheMaps();
        break;
    case MapListState::Listed:
        DrawList();
        break;
    }
}

void MapsPanel::DrawList() {
    const std::size_t count = m_list->Maps().size();
    ImGui::Text("%zu %s", count, NameOfCount(count, "mapa", "mapas"));
    if (ImGui::BeginChild("maps")) {
        DrawLines();
    }
    ImGui::EndChild();
}

void MapsPanel::DrawLines() {
    const std::span<const assets::AttributeGridNumbers> maps = m_list->Maps();
    // The clipper gives only the lines in sight. With the height of a line, it does not draw the first one to
    // measure it.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(std::min<std::size_t>(maps.size(), std::numeric_limits<int>::max())),
                  ImGui::GetTextLineHeightWithSpacing());
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto place = static_cast<std::size_t>(line);
            const assets::AttributeGridNumbers map = maps[place];
            ImGui::PushID(line);
            // The text is drawn over the line that takes the click, so ImGui formats it, without a label made
            // for it.
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable("##map", IsAskedFor(map))) {
                Choose(place);
            }
            m_lines.push_back(DrawnLine{.place = place, .middle = LastItemMiddle()});
            ImGui::SameLine(left);
            ImGui::Text("World%u, grade %u", static_cast<unsigned>(map.folder),
                        static_cast<unsigned>(map.grid));
            ImGui::PopID();
        }
    }
}

void MapsPanel::Choose(std::size_t place) {
    const std::span<const assets::AttributeGridNumbers> maps = m_list->Maps();
    if (place < maps.size()) {
        m_opening->Open(maps[place]);
    }
}

bool MapsPanel::IsAskedFor(assets::AttributeGridNumbers map) const noexcept {
    const AskedMap& asked = m_opening->Asked();
    return asked.state != AskedMapState::None && asked.numbers == map;
}

std::optional<nexum::core::Vec2> MapsPanel::LineMiddle(std::size_t place) const noexcept {
    const auto line = std::ranges::find(m_lines, place, &DrawnLine::place);
    return line == m_lines.end() ? std::nullopt : std::optional(line->middle);
}

} // namespace mu::maptool
