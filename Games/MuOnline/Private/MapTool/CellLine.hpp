#pragma once

// The line under a picture of the map that says which cell is under the pointer, the same in the two tabs of
// the map tool.

#include <cstdint>
#include <optional>

#include "Mu/CellText.hpp"
#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/PlainText.hpp"
#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::maptool {

// Its place and, with the attributes of the map, its value and the names of all its attributes. `cells` may
// be null. It asks for no memory (INV-13).
inline void DrawCellLine(const nexum::gridrpg::AttributeGrid* cells, nexum::gridrpg::GridCell cell) {
    nexum::debug::LogLine line;
    AppendCell(line.Append("Célula "), cell);
    if (const std::optional<std::uint8_t> value = cells != nullptr ? cells->At(cell) : std::nullopt) {
        line.Append(", valor ").AppendNumber(*value).Append(": ");
        AppendAttributeNames(line, *value);
    }
    DrawPlainText(line.View());
}

} // namespace mu::maptool
