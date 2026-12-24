#pragma once

// The places and the colors of the map tool as ImGui takes them, for the panels that draw shapes. It came
// from the third panel that needed them (docs/CONVENTIONS.md, "Regra de três").

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace mu::maptool {

[[nodiscard]] inline ImVec2 GuiPlace(nexum::core::Vec2 place) noexcept {
    return ImVec2{place.x, place.y};
}

[[nodiscard]] inline ImU32 GuiColor(nexum::core::Rgba8 color) noexcept {
    return IM_COL32(color.r, color.g, color.b, color.a);
}

} // namespace mu::maptool
