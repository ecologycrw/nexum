#pragma once

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::viewer {

// The middle of the last item that ImGui drew, in pixels of the target. The panels of the viewer keep it for
// the items that the tests click, so a fake click goes where the panel drew the item. It came from the third
// copy in the panels (docs/CONVENTIONS.md, "Regra de três").
[[nodiscard]] inline nexum::core::Vec2 LastItemMiddle() {
    const ImVec2 min = ImGui::GetItemRectMin();
    const ImVec2 max = ImGui::GetItemRectMax();
    return nexum::core::Vec2{(min.x + max.x) / 2.0F, (min.y + max.y) / 2.0F};
}

} // namespace mu::viewer
