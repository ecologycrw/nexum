#include "Mu/Viewer/MonstersPanel.hpp"

#include <algorithm>
#include <cstddef>
#include <limits>
#include <optional>

#include "Mu/CountText.hpp"
#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::viewer {

MonstersPanel::MonstersPanel(const nexum::core::Result<characters::CharactersData>& data, bool cacheOpen,
                             ModelViewer& viewer, nexum::authoring::Selection& choice,
                             nexum::authoring::SelectionKind modelKind)
    : m_data(&data), m_cacheOpen(cacheOpen), m_viewer(&viewer), m_choice(&choice), m_modelKind(modelKind) {
    if (data) {
        m_middles.resize(data->monsters.size());
    }
}

void MonstersPanel::Draw() {
    std::ranges::fill(m_middles, std::nullopt);
    DrawFailure();
    if (!m_cacheOpen) {
        ImGui::TextWrapped("Nenhum cache aberto: os monstros vêm do cache.");
        return;
    }
    if (!*m_data) {
        ImGui::TextWrapped("Sem os dados dos personagens e dos monstros: %s",
                           m_data->error().message.c_str());
        return;
    }
    const characters::CharactersData& data = **m_data;
    const std::size_t count = data.monsters.size();
    ImGui::Text("%zu %s", count, NameOfCount(count, "monstro", "monstros"));
    const std::optional<std::size_t> marked = Marked();
    if (marked) {
        ImGui::TextWrapped("Fonte: %s", data.monsters[*marked].source.c_str());
    }
    if (ImGui::BeginChild("monsters")) {
        DrawLines(data, marked);
    }
    ImGui::EndChild();
}

void MonstersPanel::DrawFailure() const {
    if (const std::optional<OpenFailure>& failure = m_viewer->Failure();
        failure && failure->kind == FigureKind::Monster) {
        ImGui::TextWrapped("O monstro %s não abriu: %s", failure->name.c_str(), failure->reason.c_str());
    }
}

void MonstersPanel::DrawLines(const characters::CharactersData& data, std::optional<std::size_t> marked) {
    // The clipper gives only the lines in sight.
    ImGuiListClipper clipper;
    clipper.Begin(
        static_cast<int>(std::min<std::size_t>(data.monsters.size(), std::numeric_limits<int>::max())));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const auto monster = static_cast<std::size_t>(line);
            const characters::Monster& read = data.monsters[monster];
            ImGui::PushID(line);
            // The text is drawn over the line that takes the click, so it is formatted by ImGui, without a
            // label made for it, and a name with "##" shows whole.
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable("##monster", marked == monster)) {
                Choose(monster);
            }
            m_middles[monster] = LastItemMiddle();
            ImGui::SameLine(left);
            ImGui::Text("Nº %u, %s: %s, nível %u", static_cast<unsigned>(read.number), read.name.c_str(),
                        read.map.c_str(), static_cast<unsigned>(read.level));
            ImGui::PopID();
        }
    }
}

void MonstersPanel::Choose(std::size_t monster) {
    if (!m_cacheOpen || !*m_data || monster >= (*m_data)->monsters.size()) {
        return;
    }
    const bool open = Marked() == monster && (m_viewer->ModelShown() || m_viewer->Loading());
    if (!open) {
        // The monster is in the data, and the reader takes only names that make paths of the cache
        // (Mu/Characters/CharactersData.hpp).
        const auto asked = m_viewer->OpenMonster(**m_data, monster);
        NEXUM_ASSERT(asked.has_value());
    }
    m_chosen = monster;
    m_choice->Choose(m_modelKind, monster);
}

std::optional<std::size_t> MonstersPanel::Marked() const noexcept {
    // The panel chose a monster only with data.
    if (!m_chosen || m_viewer->Kind() != FigureKind::Monster ||
        m_viewer->ModelName() != (*m_data)->monsters[*m_chosen].name) {
        return std::nullopt;
    }
    return m_chosen;
}

std::optional<nexum::core::Vec2> MonstersPanel::LineMiddle(std::size_t monster) const noexcept {
    return monster < m_middles.size() ? m_middles[monster] : std::nullopt;
}

} // namespace mu::viewer
