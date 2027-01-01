#pragma once

// How the texts of the module write a cell of the map: "(100, 113)". The lines of the log, the reasons and
// the panels of the authoring tools share it. It uses no area of the module, so every area may include it
// (areas.txt).

#include <string>

#include "Nexum/Debug/LogLine.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu {

// Writes the cell at the end of the line, and gives the line back. It asks for no memory, so the hot path and
// the panels write their cells with it (INV-13). A cell outside the map keeps its sign: "(-1, 5)".
nexum::debug::LogLine& AppendCell(nexum::debug::LogLine& line, nexum::gridrpg::GridCell cell) noexcept;

// The same text by itself, for a message that is a std::string.
[[nodiscard]] std::string CellText(nexum::gridrpg::GridCell cell);

} // namespace mu
