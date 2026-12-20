#include "Mu/Viewer/CharactersPanel.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>

#include "Mu/Viewer/FigureOpening.hpp"
#include "Mu/Viewer/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::viewer {

namespace {

// "1 forma", "3 formas".
[[nodiscard]] const char* Forms(std::size_t count) noexcept {
    return count == 1 ? "forma" : "formas";
}

} // namespace

CharactersPanel::CharactersPanel(const nexum::core::Result<characters::CharactersData>& data, bool cacheOpen,
                                 ModelViewer& viewer, nexum::authoring::Selection& choice,
                                 nexum::authoring::SelectionKind modelKind)
    : m_data(&data), m_cacheOpen(cacheOpen), m_viewer(&viewer), m_choice(&choice), m_modelKind(modelKind) {
    if (!data) {
        return;
    }
    std::size_t lines = 0;
    m_firstLines.reserve(data->classes.size());
    for (const characters::CharacterClass& characterClass : data->classes) {
        m_firstLines.push_back(lines);
        lines += characterClass.forms.size();
    }
    m_middles.resize(lines);
}

void CharactersPanel::Draw() {
    std::ranges::fill(m_middles, std::nullopt);
    DrawFailure();
    if (!m_cacheOpen) {
        ImGui::TextWrapped("Nenhum cache aberto: os personagens vêm do cache.");
        return;
    }
    if (!*m_data) {
        ImGui::TextWrapped("Sem os dados dos personagens e dos monstros: %s",
                           m_data->error().message.c_str());
        return;
    }
    const characters::CharactersData& data = **m_data;
    const std::size_t classes = data.classes.size();
    ImGui::Text("%zu %s, %zu %s", classes, classes == 1 ? "classe" : "classes", m_middles.size(),
                Forms(m_middles.size()));
    const std::optional<FormPlace> marked = Marked();
    if (marked) {
        ImGui::TextWrapped("Fonte: %s", data.classes[marked->characterClass].source.c_str());
    }
    if (ImGui::BeginChild("forms")) {
        DrawForms(data, marked);
    }
    ImGui::EndChild();
}

void CharactersPanel::DrawFailure() const {
    if (const std::optional<OpenFailure>& failure = m_viewer->Failure();
        failure && failure->kind == FigureKind::Character) {
        ImGui::TextWrapped("O personagem %s não abriu: %s", failure->name.c_str(), failure->reason.c_str());
    }
}

void CharactersPanel::DrawForms(const characters::CharactersData& data,
                                const std::optional<FormPlace>& marked) {
    for (std::size_t characterClass = 0; characterClass < data.classes.size(); ++characterClass) {
        const characters::CharacterClass& read = data.classes[characterClass];
        // A class is known by its first form (the spec of the animations of the knowledge center, section 9);
        // the reader gives each class at least one.
        const std::string& title = read.forms.empty() ? read.id : read.forms.front().name;
        ImGui::Text("%s (%zu %s)", title.c_str(), read.forms.size(), Forms(read.forms.size()));
        ImGui::Indent();
        for (std::size_t form = 0; form < read.forms.size(); ++form) {
            const FormPlace place{.characterClass = characterClass, .form = form};
            const std::size_t line = m_firstLines[characterClass] + form;
            ImGui::PushID(static_cast<int>(line));
            // The name is drawn as a text over the line that takes the click, so a name with "##", which
            // ImGui would hide in a label, shows whole.
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable("##form", marked == place)) {
                Choose(place);
            }
            m_middles[line] = LastItemMiddle();
            ImGui::SameLine(left);
            const std::string& name = read.forms[form].name;
            ImGui::TextUnformatted(name.data(), name.data() + name.size());
            ImGui::PopID();
        }
        ImGui::Unindent();
    }
}

void CharactersPanel::Choose(FormPlace place) {
    const std::optional<std::size_t> line = LineOf(place);
    if (!m_cacheOpen || !*m_data || !line) {
        return;
    }
    const bool open = Marked() == place && (m_viewer->ModelShown() || m_viewer->Loading());
    if (!open) {
        // The place is in the data, and the reader takes only names that make paths of the cache
        // (Mu/Characters/CharactersData.hpp).
        const auto asked = m_viewer->OpenCharacter(**m_data, place.characterClass, place.form);
        NEXUM_ASSERT(asked.has_value());
    }
    m_chosen = place;
    m_choice->Choose(m_modelKind, *line);
}

std::optional<FormPlace> CharactersPanel::Marked() const noexcept {
    if (!m_chosen || m_viewer->Kind() != FigureKind::Character) {
        return std::nullopt;
    }
    // The panel chose a form only with data.
    const characters::ClassForm& form = (*m_data)->classes[m_chosen->characterClass].forms[m_chosen->form];
    if (m_viewer->ModelName() != form.name) {
        return std::nullopt;
    }
    return m_chosen;
}

std::optional<nexum::core::Vec2> CharactersPanel::LineMiddle(FormPlace place) const noexcept {
    const std::optional<std::size_t> line = LineOf(place);
    return line ? m_middles[*line] : std::nullopt;
}

std::optional<std::size_t> CharactersPanel::LineOf(FormPlace place) const noexcept {
    if (!*m_data || place.characterClass >= (*m_data)->classes.size() ||
        place.form >= (*m_data)->classes[place.characterClass].forms.size()) {
        return std::nullopt;
    }
    return m_firstLines[place.characterClass] + place.form;
}

} // namespace mu::viewer
