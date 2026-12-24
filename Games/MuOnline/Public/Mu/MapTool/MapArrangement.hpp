#pragma once

// The arrangement of the windows of the map tool (CA-11 and CA-14 of slice 8), only in the development build:
// what the tool gives to its shell (nexum::authoring::ToolShell::Create), apart from the arrangement of the
// model viewer.

#include "Nexum/Authoring/ToolArrangement.hpp"

namespace mu::maptool {

// The proportions leave the most room to the map, and have room for the texts of the other panels in a window
// 1,280 pixels wide: the lines of the layers at the left, and at the right the longest name of a monster in
// the data file of the characters, beside its cell and its steps.
inline constexpr nexum::authoring::ToolArrangement kMapToolArrangement{
    .fileName = "map-layout.ini",
    .shares = {.left = 0.2F, .right = 0.24F, .lowerLeft = 0.48F, .lowerRight = 0.48F}};

} // namespace mu::maptool
