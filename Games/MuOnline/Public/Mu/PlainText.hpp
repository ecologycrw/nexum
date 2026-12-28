#pragma once

// A text of the panels of the authoring tools that is only a text: never a format nor an identifier of ImGui,
// as a name that came from outside must be (INV-12). It is header-only and uses no area of the module, so the
// panels of every area may include it (areas.txt). Only the development build has panels.

#include <string_view>

#include "Nexum/Authoring/Gui.hpp"

namespace mu {

// Draws the text where the panel is, as it is.
inline void DrawPlainText(std::string_view text) {
    ImGui::TextUnformatted(text.data(), text.data() + text.size());
}

} // namespace mu
