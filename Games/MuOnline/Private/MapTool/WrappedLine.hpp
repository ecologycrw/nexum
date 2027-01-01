#pragma once

// A line of an inspector of the map tool, a text that is only a text (Mu/PlainText.hpp). A line longer than
// the panel goes on in the next one.

#include "Mu/PlainText.hpp"
#include "Nexum/Authoring/Gui.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace mu::maptool {

inline void DrawWrapped(const nexum::debug::LogLine& line) {
    ImGui::PushTextWrapPos(0.0F);
    DrawPlainText(line.View());
    ImGui::PopTextWrapPos();
}

} // namespace mu::maptool
