#pragma once

// What is chosen in the map tool (CA-13 and CA-14 of slice 8; the plan, "A ferramenta do mapa"), only in the
// development build and with nothing of ImGui: a cell of the map that is open, or an object that the view of
// the world has. It is the one choice of the shell (Nexum/Authoring/Selection.hpp), with a kind for each of
// the two, whose details the Inspector of the shell shows (CellInspector.hpp and ObjectInspector.hpp).
//
// The choice of the shell keeps only a number, so what it names may be gone when somebody reads it: another
// map opened, or the object left the view. The value of a cell has the opening of its map
// (AskedMap::opening), so a cell of the map before is never read as one of the map that is open, not even
// when the same map opens again. The value of an object is its id, which the server gives to another object
// later, so the tool drops the choice at the first frame without the object (DropGone).

#include <cstdint>
#include <optional>
#include <string_view>

#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

// The titles of the two kinds, as the Inspector shows them (nexum::authoring::ToolShell::AddSelectionKind).
inline constexpr std::string_view kCellKindTitle = "Célula";
inline constexpr std::string_view kObjectKindTitle = "Objeto";

// A cell of the map that is open.
struct CellOfMap {
    nexum::gridrpg::GridCell cell;
    // Its value in the grid of the map, with the bits of Mu/World/MapAttributes.hpp.
    std::uint8_t value = 0;
};

// The value of the choice of a cell of the map with this opening (AskedMap::opening).
[[nodiscard]] std::uint64_t ValueOfCell(std::uint64_t opening, nexum::gridrpg::GridCell cell) noexcept;
// The cell with this value of the choice, or nothing when it is not one of the map that is open now.
[[nodiscard]] std::optional<CellOfMap> ChosenCellOf(std::uint64_t value, const AskedMap& asked) noexcept;

// The value of the choice of an object, and the object that a value names.
[[nodiscard]] std::uint64_t ValueOfObject(world::ObjectId id) noexcept;
[[nodiscard]] world::ObjectId ObjectOfValue(std::uint64_t value) noexcept;

// It is small and only points to the choice of the shell, so each panel keeps a copy.
class MapChoice {
public:
    // `choice` is the one of the shell that gave the two kinds, and must outlive this one.
    MapChoice(nexum::authoring::Selection& choice, nexum::authoring::SelectionKind cellKind,
              nexum::authoring::SelectionKind objectKind) noexcept;

    // Chooses a cell of the map with this opening, or an object, in place of what was chosen before.
    void ChooseCell(std::uint64_t opening, nexum::gridrpg::GridCell cell) noexcept;
    void ChooseObject(world::ObjectId id) noexcept;

    // The cell that is chosen, when it is one of the map that is open now.
    [[nodiscard]] std::optional<CellOfMap> Cell(const AskedMap& asked) const noexcept;
    // The object that is chosen, which may have left the view since the last DropGone.
    [[nodiscard]] std::optional<world::ObjectId> Object() const noexcept;

    // Leaves nothing chosen when what was chosen is gone: a cell of a map that is no longer the open one, or
    // an object that is no longer in view. The tool calls it at every frame, before the panels draw. An
    // object that left and one that came with its id between two calls are the same to it.
    void DropGone(const AskedMap& asked, const world::WorldView& world) noexcept;

private:
    nexum::authoring::Selection* m_choice;
    nexum::authoring::SelectionKind m_cellKind;
    nexum::authoring::SelectionKind m_objectKind;
};

} // namespace mu::maptool
