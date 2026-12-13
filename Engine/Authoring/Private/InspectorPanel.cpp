#include "InspectorPanel.hpp"

#include <optional>
#include <string>
#include <utility>

#include <imgui.h>

#include "Nexum/Core/Assert.hpp"

namespace nexum::authoring {

core::Result<void> SelectionKinds::CheckRoom(std::string_view title) const {
    if (title.empty()) {
        return core::MakeError("the title of a kind of selection is empty");
    }
    if (m_count == kCapacity) {
        return core::MakeError("the shell holds at most " + std::to_string(kCapacity) +
                               " kinds of selection, so \"" + std::string(title) + "\" does not fit");
    }
    return {};
}

std::uint8_t SelectionKinds::Add(std::string_view title, std::unique_ptr<Inspector> inspector) {
    NEXUM_ASSERT(!title.empty());
    NEXUM_ASSERT(m_count < kCapacity);
    Slot& slot = m_slots.at(m_count);
    slot.title = title;
    slot.inspector = std::move(inspector);
    const auto index = static_cast<std::uint8_t>(m_count);
    ++m_count;
    return index;
}

const char* SelectionKinds::Title(std::size_t index) const noexcept {
    NEXUM_ASSERT(index < m_count);
    return m_slots.at(index).title.c_str();
}

Inspector* SelectionKinds::InspectorOf(std::size_t index) const noexcept {
    NEXUM_ASSERT(index < m_count);
    return m_slots.at(index).inspector.get();
}

void InspectorPanel::Draw() {
    const std::optional<Selected> selected = m_selection->Current();
    if (!selected) {
        ImGui::TextUnformatted(kNothingChosen);
        return;
    }
    // A kind of another shell is a mistake of the program, which the kinds of this one do not have.
    const std::size_t index = selected->kind.Index();
    NEXUM_ASSERT(index < m_kinds->Count());
    Inspector* const inspector = m_kinds->InspectorOf(index);
    if (inspector == nullptr) {
        ImGui::Text("Sem inspetor para \"%s\".", m_kinds->Title(index));
        return;
    }
    inspector->Draw(selected->value);
}

} // namespace nexum::authoring
