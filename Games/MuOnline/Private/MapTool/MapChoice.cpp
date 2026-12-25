#include "Mu/MapTool/MapChoice.hpp"

namespace mu::maptool {

using nexum::authoring::Selected;
using nexum::gridrpg::GridCell;

namespace {

// The value of a cell: the low half of the opening, then Y, then X. A side of a grid has 16 bits
// (AttributeGrid::Columns), and nobody opens four thousand million maps.
constexpr unsigned kBitsOfSide = 16;
constexpr unsigned kBitsOfCell = 2 * kBitsOfSide;
constexpr std::uint64_t kSideMask = 0xFFFF;
constexpr std::uint64_t kOpeningMask = 0xFFFF'FFFF;

} // namespace

std::uint64_t ValueOfCell(std::uint64_t opening, GridCell cell) noexcept {
    const std::uint64_t x = static_cast<std::uint64_t>(cell.x) & kSideMask;
    const std::uint64_t y = static_cast<std::uint64_t>(cell.y) & kSideMask;
    return ((opening & kOpeningMask) << kBitsOfCell) | (y << kBitsOfSide) | x;
}

std::optional<CellOfMap> ChosenCellOf(std::uint64_t value, const AskedMap& asked) noexcept {
    const bool ofThisMap = (value >> kBitsOfCell) == (asked.opening & kOpeningMask);
    if (asked.state != AskedMapState::Open || !asked.grid || !ofThisMap) {
        return std::nullopt;
    }
    const GridCell cell{.x = static_cast<std::int32_t>(value & kSideMask),
                        .y = static_cast<std::int32_t>((value >> kBitsOfSide) & kSideMask)};
    const std::optional<std::uint8_t> attributes = asked.grid->At(cell);
    if (!attributes) {
        return std::nullopt;
    }
    return CellOfMap{.cell = cell, .value = *attributes};
}

std::uint64_t ValueOfObject(world::ObjectId id) noexcept {
    return id.value;
}

world::ObjectId ObjectOfValue(std::uint64_t value) noexcept {
    return world::ObjectId{static_cast<std::uint16_t>(value)};
}

MapChoice::MapChoice(nexum::authoring::Selection& choice, nexum::authoring::SelectionKind cellKind,
                     nexum::authoring::SelectionKind objectKind) noexcept
    : m_choice(&choice), m_cellKind(cellKind), m_objectKind(objectKind) {}

void MapChoice::ChooseCell(std::uint64_t opening, GridCell cell) noexcept {
    m_choice->Choose(m_cellKind, ValueOfCell(opening, cell));
}

void MapChoice::ChooseObject(world::ObjectId id) noexcept {
    m_choice->Choose(m_objectKind, ValueOfObject(id));
}

std::optional<CellOfMap> MapChoice::Cell(const AskedMap& asked) const noexcept {
    const std::optional<Selected> chosen = m_choice->Current();
    return chosen && chosen->kind == m_cellKind ? ChosenCellOf(chosen->value, asked) : std::nullopt;
}

std::optional<world::ObjectId> MapChoice::Object() const noexcept {
    const std::optional<Selected> chosen = m_choice->Current();
    return chosen && chosen->kind == m_objectKind ? std::optional(ObjectOfValue(chosen->value))
                                                  : std::nullopt;
}

void MapChoice::DropGone(const AskedMap& asked, const world::WorldView& world) noexcept {
    const std::optional<Selected> chosen = m_choice->Current();
    if (!chosen) {
        return;
    }
    const bool cellGone = chosen->kind == m_cellKind && !ChosenCellOf(chosen->value, asked);
    const bool objectGone =
        chosen->kind == m_objectKind && world.Find(ObjectOfValue(chosen->value)) == nullptr;
    if (cellGone || objectGone) {
        m_choice->Clear();
    }
}

} // namespace mu::maptool
