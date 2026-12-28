#include "Mu/MapTool/CellInspector.hpp"

#include <optional>

#include "Mu/CellText.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/PlainText.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "WrappedLine.hpp"

namespace mu::maptool {

namespace {

// What a rule says of walking on a cell with this value.
[[nodiscard]] const char* AnswerOf(nexum::gridrpg::WalkRule rule, std::uint8_t value) noexcept {
    return rule.Allows(value) ? "anda" : "não anda";
}

} // namespace

CellInspector::CellInspector(const MapOpening& opening) : m_opening(&opening) {}

void CellInspector::Draw(std::uint64_t value) {
    const AskedMap& asked = m_opening->Asked();
    const std::optional<CellOfMap> chosen = ChosenCellOf(value, asked);
    if (!chosen) {
        ImGui::TextWrapped("A célula escolhida não é do mapa aberto.");
        return;
    }
    const std::uint8_t attributes = chosen->value;
    nexum::debug::LogLine title;
    DrawPlainText(AppendCell(title.Append("Célula "), chosen->cell).View());
    ImGui::Text("Mapa: World%u, grade %u", static_cast<unsigned>(asked.numbers.folder),
                static_cast<unsigned>(asked.numbers.grid));
    ImGui::Text("Valor: %u (0x%02X)", static_cast<unsigned>(attributes), static_cast<unsigned>(attributes));
    nexum::debug::LogLine names;
    names.Append("Atributos: ");
    AppendAttributeNames(names, attributes);
    DrawWrapped(names);
    ImGui::TextWrapped("Regra do cliente: %s", AnswerOf(world::kClientWalkRule, attributes));
    ImGui::TextWrapped("Regra do servidor: %s", AnswerOf(world::kServerWalkRule, attributes));
    if (world::OnlyClientWalks(attributes)) {
        ImGui::TextWrapped("Atenção: %s nesta célula, e o servidor recusaria o passo.", kOnlyClientWalksName);
    }
}

} // namespace mu::maptool
