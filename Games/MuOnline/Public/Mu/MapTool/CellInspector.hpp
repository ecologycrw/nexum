#pragma once

// The inspector of a cell in the shell of the map tool (CA-13 of slice 8; the plan, "A ferramenta do mapa"),
// only in the development build: what the Inspector shows when a cell of the map is chosen (MapChoice.hpp).
// It draws with ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its
// texts are in Portuguese, as the menu of the shell. What each bit means, and the two rules of walking, are
// in Mu/World/MapAttributes.hpp, and the names of the attributes in MapLayers.hpp.

#include <cstdint>

#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Authoring/Inspector.hpp"

namespace mu::maptool {

class CellInspector final : public nexum::authoring::Inspector {
public:
    // `opening` must outlive the inspector.
    explicit CellInspector(const MapOpening& opening);

    // Draws the cell with this value of the choice (ValueOfCell): its place, its map, its value, the names of
    // all its attributes, whatever the layers of color that are on, what the rule of the client and the one
    // of the server say of walking there, and a warning when only the client walks, because the server would
    // refuse the step. A cell that is not of the map that is open says only that. A frame asks for no memory
    // (INV-13).
    void Draw(std::uint64_t value) override;

private:
    const MapOpening* m_opening;
};

} // namespace mu::maptool
