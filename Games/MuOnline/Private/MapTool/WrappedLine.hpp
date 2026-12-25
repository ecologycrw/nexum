#pragma once

// A line of an inspector of the map tool: a text that is only a text, never a format nor an identifier of
// ImGui, as a name that came from outside must be (INV-12). A line longer than the panel goes on in the next
// one.

#include <string_view>

#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

inline void DrawWrapped(const nexum::debug::LogLine& line) {
    const std::string_view text = line.View();
    ImGui::PushTextWrapPos(0.0F);
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
    ImGui::PopTextWrapPos();
}

} // namespace mu::maptool
