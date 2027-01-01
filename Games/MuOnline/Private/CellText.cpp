#include "Mu/CellText.hpp"

#include <cstdint>
#include <cstdlib>

namespace mu {

using nexum::debug::LogLine;

namespace {

LogLine& AppendCoordinate(LogLine& line, std::int32_t coordinate) noexcept {
    // In 64 bits, the lowest number has its opposite too.
    const std::int64_t distance = std::abs(std::int64_t{coordinate});
    return line.Append(coordinate < 0 ? "-" : "").AppendNumber(static_cast<std::uint64_t>(distance));
}

} // namespace

LogLine& AppendCell(LogLine& line, nexum::gridrpg::GridCell cell) noexcept {
    AppendCoordinate(line.Append("("), cell.x).Append(", ");
    return AppendCoordinate(line, cell.y).Append(")");
}

std::string CellText(nexum::gridrpg::GridCell cell) {
    LogLine line;
    return std::string(AppendCell(line, cell).View());
}

} // namespace mu
