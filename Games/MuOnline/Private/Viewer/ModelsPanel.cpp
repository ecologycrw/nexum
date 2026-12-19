#include "Mu/Viewer/ModelsPanel.hpp"

#include <algorithm>
#include <cstddef>
#include <functional>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <string_view>

#include "Mu/Viewer/ItemMiddle.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Assert.hpp"

namespace mu::viewer {

namespace {

// The ASCII letter in its small form, and every other byte as it is.
[[nodiscard]] char SmallLetter(char letter) noexcept {
    return letter >= 'A' && letter <= 'Z' ? static_cast<char>(letter - 'A' + 'a') : letter;
}

[[nodiscard]] bool HasPart(std::string_view name, std::string_view part) noexcept {
    return part.empty() ||
           !std::ranges::search(name, part, std::ranges::equal_to{}, SmallLetter, SmallLetter).empty();
}

[[nodiscard]] bool SameName(std::string_view name, std::string_view other) noexcept {
    return std::ranges::equal(name, other, std::ranges::equal_to{}, SmallLetter, SmallLetter);
}

// A byte after the first of a character of UTF-8 has the high bits 10.
[[nodiscard]] bool InsideCharacter(char byte) noexcept {
    constexpr unsigned kHighBits = 0xC0U;
    constexpr unsigned kFollowing = 0x80U;
    return (static_cast<unsigned char>(byte) & kHighBits) == kFollowing;
}

} // namespace

ModelsPanel::ModelsPanel(const ModelList& list, ModelViewer& viewer, nexum::authoring::Selection& choice,
                         nexum::authoring::SelectionKind modelKind)
    : m_list(&list), m_viewer(&viewer), m_choice(&choice), m_modelKind(modelKind) {}

void ModelsPanel::Draw() {
    m_linesDrawn = 0;
    TakeList();
    DrawFailure();
    switch (m_list->State()) {
    case ModelListState::Reading:
        ImGui::TextUnformatted("Lendo a lista dos modelos...");
        break;
    case ModelListState::Refused:
        ImGui::TextWrapped("Sem a lista dos modelos: %s", m_list->Refusal().c_str());
        break;
    case ModelListState::NoCache:
        ImGui::TextWrapped("Nenhum cache aberto: a lista dos modelos vem do cache.");
        break;
    case ModelListState::Listed:
        DrawList();
        break;
    }
}

void ModelsPanel::DrawFailure() const {
    // A character or a monster says its failure in its own panel.
    if (const std::optional<OpenFailure>& failure = m_viewer->Failure();
        failure && failure->kind == FigureKind::Model) {
        ImGui::TextWrapped("O modelo %s não abriu: %s", failure->name.c_str(), failure->reason.c_str());
    }
}

void ModelsPanel::DrawList() {
    ImGui::SetNextItemWidth(-std::numeric_limits<float>::min());
    if (ImGui::InputTextWithHint("##search", "Buscar", m_search.data(), m_search.size())) {
        ApplySearch();
    }
    m_searchMiddle = LastItemMiddle();
    ImGui::Text("%zu de %zu modelos", m_shown.size(), m_list->Names().size());
    if (ImGui::BeginChild("lines")) {
        DrawLines();
    }
    ImGui::EndChild();
}

void ModelsPanel::DrawLines() {
    const std::span<const std::string> names = m_list->Names();
    // The clipper gives only the lines in sight.
    ImGuiListClipper clipper;
    clipper.Begin(static_cast<int>(std::min<std::size_t>(m_shown.size(), std::numeric_limits<int>::max())));
    while (clipper.Step()) {
        for (int line = clipper.DisplayStart; line < clipper.DisplayEnd; ++line) {
            const std::size_t place = m_shown[static_cast<std::size_t>(line)];
            const std::string& name = names[place];
            ImGui::PushID(line);
            // The name is drawn as a text over the line that takes the click, so a name with "##", which
            // ImGui would hide in a label, shows whole.
            const float left = ImGui::GetCursorPosX();
            if (ImGui::Selectable("##model", IsOpened(name))) {
                Choose(place);
            }
            ImGui::SameLine(left);
            ImGui::TextUnformatted(name.data(), name.data() + name.size());
            ImGui::PopID();
            ++m_linesDrawn;
        }
    }
}

void ModelsPanel::TakeList() {
    if (m_listTaken || m_list->State() != ModelListState::Listed) {
        return;
    }
    m_shown.reserve(m_list->Names().size());
    m_listTaken = true;
    ApplySearch();
}

void ModelsPanel::ApplySearch() noexcept {
    m_shown.clear();
    const std::span<const std::string> names = m_list->Names();
    const std::string_view part = SearchText();
    // The room was made for every name, so this asks for no memory.
    for (std::size_t place = 0; place < names.size(); ++place) {
        if (HasPart(names[place], part)) {
            m_shown.push_back(place);
        }
    }
}

void ModelsPanel::Search(std::string_view part) {
    std::size_t size = std::min(part.size(), kSearchRoom - 1);
    while (size > 0 && size < part.size() && InsideCharacter(part[size])) {
        --size;
    }
    std::ranges::fill(m_search, '\0');
    std::ranges::copy(part.substr(0, size), m_search.begin());
    TakeList();
    ApplySearch();
}

std::string_view ModelsPanel::SearchText() const noexcept {
    return std::string_view(m_search.data());
}

void ModelsPanel::Choose(std::size_t place) {
    const std::span<const std::string> names = m_list->Names();
    if (place >= names.size()) {
        return;
    }
    const std::string& name = names[place];
    const bool open = IsOpened(name) && (m_viewer->ModelShown() || m_viewer->Loading());
    if (!open) {
        // The list holds only names that the viewer takes (mu::assets::ModelNameOfPath).
        const auto asked = m_viewer->Open(name);
        NEXUM_ASSERT(asked.has_value());
    }
    m_choice->Choose(m_modelKind, place);
}

bool ModelsPanel::IsOpened(std::string_view name) const noexcept {
    return m_viewer->Kind() == FigureKind::Model && SameName(name, m_viewer->ModelName());
}

std::optional<std::size_t> ModelsPanel::Marked() const noexcept {
    const std::span<const std::string> names = m_list->Names();
    const auto found =
        std::ranges::find_if(names, [this](const std::string& name) { return IsOpened(name); });
    if (found == names.end()) {
        return std::nullopt;
    }
    return static_cast<std::size_t>(found - names.begin());
}

} // namespace mu::viewer
