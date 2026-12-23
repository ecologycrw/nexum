#pragma once

#include "Nexum/Authoring/ToolArrangement.hpp"
#include "Nexum/Core/Result.hpp"

namespace nexum::authoring {

// Checks what a tool chooses for its arrangement. Returns an error with the reason for a name of a file
// outside the rule of ToolArrangement, for a share that is not more than 0 and less than 1, and for a left
// and a right side that leave nothing of the width to the center.
[[nodiscard]] core::Result<void> CheckArrangement(const ToolArrangement& arrangement);

} // namespace nexum::authoring
