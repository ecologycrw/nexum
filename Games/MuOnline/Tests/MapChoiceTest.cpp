// What is chosen in the map tool, with nothing of ImGui drawn and without the GPU: the value of a cell, which
// is of one opening of a map only (CA-13 of slice 8), the value of an object (CA-14), and the choice that is
// dropped when what was chosen is gone.
#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Selection.hpp"
#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/TestSupport/MemoryLogSink.hpp"

#include "WorldEvents.hpp"

namespace {

namespace world = mu::world;
using mu::maptool::AskedMap;
using mu::maptool::AskedMapState;
using mu::maptool::CellOfMap;
using mu::maptool::ChosenCellOf;
using mu::maptool::ValueOfCell;
using nexum::authoring::SelectionKind;
using nexum::gridrpg::GridCell;

// A map with the value 9 in the cell `marked` and 0 in the others.
[[nodiscard]] AskedMap OpenMap(std::uint16_t columns, std::uint16_t rows, std::uint64_t opening,
                               GridCell marked) {
    std::vector<std::uint8_t> cells(std::size_t{columns} * rows);
    cells[(static_cast<std::size_t>(marked.y) * columns) + static_cast<std::size_t>(marked.x)] = 9;
    auto grid = nexum::gridrpg::AttributeGrid::FromValues(columns, rows, std::move(cells));
    REQUIRE(grid.has_value());
    AskedMap asked;
    asked.state = AskedMapState::Open;
    asked.opening = opening;
    asked.grid = std::move(*grid);
    return asked;
}

// The choice of a shell with the two kinds of the map tool and another one, and a view of the world.
struct Tool {
    nexum::test_support::MemoryLogSink sink;
    nexum::debug::Logger log{sink};
    world::WorldView view{log};
    nexum::authoring::ToolShell shell{log};
    SelectionKind cellKind = Kind(mu::maptool::kCellKindTitle);
    SelectionKind objectKind = Kind(mu::maptool::kObjectKindTitle);
    SelectionKind otherKind = Kind("Outro");
    mu::maptool::MapChoice choice{shell.Choice(), cellKind, objectKind};

    [[nodiscard]] SelectionKind Kind(std::string_view title) {
        const auto kind = shell.AddSelectionKind(title, nullptr);
        REQUIRE_MESSAGE(kind.has_value(), (kind ? "" : kind.error().message));
        return *kind;
    }

    void Apply(std::initializer_list<world::WorldEvent> events) {
        for (const world::WorldEvent& event : events) {
            view.Apply(event);
        }
    }

    // Whether something is still chosen after a frame without a map.
    [[nodiscard]] bool StillChosen() {
        choice.DropGone(AskedMap{}, view);
        return shell.Choice().Current().has_value();
    }
};

} // namespace

TEST_CASE("[0008-CA-13] the value of a cell gives the same cell back, with its attributes, on a map of any "
          "size, and nothing for a place outside the map") {
    struct Case {
        std::uint16_t columns;
        std::uint16_t rows;
        GridCell cell;
    };
    for (const Case& map : {Case{.columns = 1, .rows = 1, .cell = {.x = 0, .y = 0}},
                            Case{.columns = 300, .rows = 7, .cell = {.x = 299, .y = 2}},
                            Case{.columns = 2, .rows = 4096, .cell = {.x = 1, .y = 4095}},
                            Case{.columns = 65535, .rows = 1, .cell = {.x = 65534, .y = 0}},
                            Case{.columns = 1, .rows = 65535, .cell = {.x = 0, .y = 65534}}}) {
        CAPTURE(map.columns);
        CAPTURE(map.rows);
        const AskedMap asked = OpenMap(map.columns, map.rows, 3, map.cell);
        const std::optional<CellOfMap> chosen = ChosenCellOf(ValueOfCell(3, map.cell), asked);
        REQUIRE(chosen.has_value());
        CHECK(chosen->cell == map.cell);
        CHECK(int{chosen->value} == 9);
        for (const GridCell outside : {GridCell{.x = map.columns, .y = 0}, GridCell{.x = 0, .y = map.rows},
                                       GridCell{.x = -1, .y = 0}, GridCell{.x = 0, .y = -1}}) {
            CHECK_FALSE(ChosenCellOf(ValueOfCell(3, outside), asked).has_value());
        }
    }
}

TEST_CASE("[0008-CA-13] a cell is of one opening of a map: neither of the next one, nor of a map that is "
          "not open") {
    constexpr GridCell kCell{.x = 2, .y = 1};
    const std::uint64_t value = ValueOfCell(1, kCell);
    CHECK(ChosenCellOf(value, OpenMap(4, 3, 1, kCell)).has_value());
    CHECK_FALSE(ChosenCellOf(value, OpenMap(4, 3, 2, kCell)).has_value());
    CHECK_FALSE(ChosenCellOf(value, AskedMap{}).has_value());
    for (const AskedMapState state : {AskedMapState::Reading, AskedMapState::Refused}) {
        AskedMap asked;
        asked.state = state;
        asked.opening = 1;
        CHECK_FALSE(ChosenCellOf(value, asked).has_value());
    }
    // A number past the 32 bits that the value keeps.
    constexpr std::uint64_t kFar = 0x1'0000'0002;
    CHECK(ChosenCellOf(ValueOfCell(kFar, kCell), OpenMap(4, 3, kFar, kCell)).has_value());
}

TEST_CASE("[0008-CA-13] the choice of a cell goes when its map does, and only then") {
    constexpr GridCell kCell{.x = 1, .y = 2};
    Tool tool;
    const AskedMap first = OpenMap(4, 3, 1, kCell);
    CHECK_FALSE(tool.choice.Cell(first).has_value());
    tool.choice.ChooseCell(1, kCell);
    tool.choice.DropGone(first, tool.view);
    REQUIRE(tool.choice.Cell(first).has_value());
    CHECK(tool.choice.Cell(first)->cell == kCell);

    // The next map has the same size, and the choice is gone before and after the tool drops it.
    const AskedMap second = OpenMap(4, 3, 2, kCell);
    CHECK_FALSE(tool.choice.Cell(second).has_value());
    tool.choice.DropGone(second, tool.view);
    CHECK_FALSE(tool.shell.Choice().Current().has_value());

    // While the next map is read.
    tool.choice.ChooseCell(2, kCell);
    CHECK_FALSE(tool.StillChosen());
}

TEST_CASE("[0008-CA-14] the choice of an object stays while it is in view, whatever it does, and goes when "
          "it leaves: another object with its id is not chosen") {
    for (const std::uint16_t id : std::initializer_list<std::uint16_t>{0x0000, 0x0021, 0x7FFF, 0xFFFF}) {
        CHECK(mu::maptool::ObjectOfValue(mu::maptool::ValueOfObject(world::ObjectId{id})) ==
              world::ObjectId{id});
    }
    Tool tool;
    tool.Apply({world_events::Monster(world_events::kMonster, 14, {135, 124})});
    CHECK_FALSE(tool.choice.Object().has_value());
    tool.choice.ChooseObject(world_events::kMonster);
    CHECK(tool.StillChosen());
    CHECK(tool.choice.Object() == world_events::kMonster);
    CHECK_FALSE(tool.choice.Cell(OpenMap(256, 256, 1, {.x = 135, .y = 124})).has_value());
    tool.Apply({world::ObjectStartedWalking{
        .id = world_events::kMonster, .source = {135, 124}, .target = {137, 125}}});
    CHECK(tool.StillChosen());
    tool.Apply({world::PositionCorrected{.id = world_events::kMonster, .position = {136, 124}},
                world_events::Monster(world_events::kMonster, 14, {100, 100}),
                world::ObjectLeft{.id = world::ObjectId{0x0022}}});
    CHECK(tool.StillChosen());

    tool.Apply({world::ObjectLeft{.id = world_events::kMonster}});
    CHECK_FALSE(tool.StillChosen());
    tool.Apply({world_events::Monster(world_events::kMonster, 3, {10, 10})});
    CHECK_FALSE(tool.StillChosen());

    // The choice of another tool is not of the map tool, and stays.
    tool.shell.Choice().Choose(tool.otherKind, mu::maptool::ValueOfObject(world::ObjectId{0x0033}));
    CHECK(tool.StillChosen());
    CHECK_FALSE(tool.choice.Object().has_value());
    // Nor is a cell an object, though its value would name one.
    tool.choice.ChooseCell(1, GridCell{.x = 0x21, .y = 0});
    CHECK_FALSE(tool.choice.Object().has_value());
}
