#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Nexum/Core/Result.hpp"

namespace nexum::authoring {

// The deepest node of a docking that the shell gives to ImGui, with 1 for a node without a parent. Each split
// that a person makes needs one more window, and the shell holds 32 panels, so a real docking stays far below
// it. ImGui walks the tree by recursion and counts its depth in a char.
inline constexpr std::size_t kMaxDockingDepth = 64;

// Checks the settings of an arrangement (SettingsOf) before ImGui reads them (INV-12). The reader of ImGui
// trusts the lines of the docking, "[Docking][Data]": it leaves out a line it does not understand and builds
// the tree with the others, and a tree with a piece missing stops the program or never ends. The sum of the
// arrangement does not say that the docking makes sense, only that the text is the one that was summed.
//
// It takes every docking that ImGui writes (DockSettingsHandler_WriteAll of imgui.cpp), and returns an error
// with the line, counted in the whole arrangement, and the reason for:
// - a section that is not one of ImGui or `panelSection`, the one of the panels of the shell, and a control
//   character: ImGui could read as the docking a line that this function did not see as such;
// - a line of the docking that is not a node in the exact form that ImGui writes, a comment or an empty line;
// - a node that comes twice, and one whose parent does not come before it;
// - a node that is split without two children, or that has children without being split, and children without
//   a size along the split;
// - a node without a parent whose size is not positive, and one with a parent whose size is negative;
// - a space of docking with a parent, and the node `background`, where the shell draws its own, when it is
//   not a space of docking;
// - two centers in the same tree, a center that is split and one in the tree of a node that is not a space
//   of docking;
// - the window that ImGui keeps for what is drawn outside the others, which no one sees, when it is docked;
// - a node deeper than kMaxDockingDepth.
// The other sections do not depend on each other, and the reader of ImGui bounds each value of them.
[[nodiscard]] core::Result<void> CheckDocking(std::string_view settings, std::string_view panelSection,
                                              std::uint32_t background);

} // namespace nexum::authoring
