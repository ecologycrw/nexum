// The heights of the ground with the numbers of the MU (Mu/Ground/GroundNumbers.hpp), against the examples of
// the plan of slice 10 ("A altura de um ponto"), which come from the spec of the heights of the maps of the
// knowledge center ("Altura num ponto qualquer"). The rule itself is proved in the kit, with other numbers
// (Kit/GridRpg/Tests/HeightGridTest.cpp).
#include <doctest/doctest.h>

#include <cstdint>
#include <optional>

#include "GroundOfTests.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"

namespace {

using ground_of_tests::MapOfTests;
using ground_of_tests::MiddleOf;
using nexum::gridrpg::CellGround;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::HeightGrid;

} // namespace

TEST_CASE("[0010-CA-15] the height in the middle of a cell of Lorencia is the mix of its four corners") {
    constexpr GridCell kCell{.x = 184, .y = 121};
    MapOfTests map(165.0F);
    map.SetCell(kCell, 219.0F, 223.5F, 208.5F, 202.5F);
    const HeightGrid heights = map.Read();
    CHECK(heights.HeightAt(MiddleOf(kCell)) == 213.375F);
    // The ground that is drawn there is higher: the middle of the diagonal, between 219 and 208.5.
    const std::optional<CellGround> ground = heights.GroundOf(kCell);
    REQUIRE(ground.has_value());
    CHECK(ground->HeightAt(0.5, 0.5) == 213.75);
}

TEST_CASE("[0010-CA-15] outside the map of the MU, the height is 0 before it and 1,200 after it") {
    const HeightGrid heights = MapOfTests(165.0F).Read();
    CHECK(heights.HeightAt({-1.0F, 50.0F}) == 0.0F);
    CHECK(heights.HeightAt({50.0F, -1.0F}) == 0.0F);
    CHECK(heights.HeightAt({25'700.0F, 50.0F}) == 1'200.0F);
    CHECK(heights.HeightAt({50.0F, 25'600.0F}) == 1'200.0F);
    // The last point of the map is still inside it.
    CHECK(heights.HeightAt({25'599.0F, 25'599.0F}) == 165.0F);
}

TEST_CASE("[0010-CA-15] only the bit 0x40 of the attributes gives a cell the height 1,200") {
    MapOfTests map(165.0F);
    constexpr GridCell kSpecialCell{.x = 40, .y = 50};
    constexpr GridCell kOtherCell{.x = 60, .y = 50};
    map.SetAttribute(kSpecialCell, std::uint8_t{0x40});
    map.SetAttribute(kOtherCell, std::uint8_t{0xBF});
    const HeightGrid heights = map.Read();
    CHECK(heights.HeightAt(MiddleOf(kSpecialCell)) == 1'200.0F);
    CHECK(heights.HeightAt(MiddleOf(kOtherCell)) == 165.0F);
}

TEST_CASE("[0010-CA-15] the last column and the last row of the MU go on into the first ones") {
    MapOfTests map(100.0F);
    // The corners of the first column and of the first row, beside the cells asked for below.
    map.SetHeight({.x = 0, .y = 30}, 300.0F);
    map.SetHeight({.x = 0, .y = 31}, 300.0F);
    map.SetHeight({.x = 30, .y = 0}, 500.0F);
    map.SetHeight({.x = 31, .y = 0}, 500.0F);
    const HeightGrid heights = map.Read();
    CHECK(heights.HeightAt(MiddleOf({.x = 255, .y = 30})) == 200.0F);
    CHECK(heights.HeightAt(MiddleOf({.x = 30, .y = 255})) == 300.0F);
}
