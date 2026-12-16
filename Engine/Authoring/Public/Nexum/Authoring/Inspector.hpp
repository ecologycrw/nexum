#pragma once

#include <cstdint>

namespace nexum::authoring {

// What the Inspector panel of the shell shows of a thing of one kind, such as the bones, the meshes and the
// textures of a model (ToolShell::AddSelectionKind). A game writes one for each kind it adds, and the shell
// knows nothing of what it shows (INV-03).
class Inspector {
public:
    virtual ~Inspector() = default;

    // Draws the details of the chosen thing of its kind, whose value is `value` (Selected::value), in the
    // window of the Inspector, with ImGui (Nexum/Authoring/Gui.hpp), at each frame in which the Inspector is
    // open and its window is seen. The shell calls it between ToolShell::BeginFrame and ToolShell::EndFrame,
    // so it never runs during the drawing of the frame (INV-04).
    virtual void Draw(std::uint64_t value) = 0;

protected:
    Inspector() = default;
    Inspector(const Inspector&) = default;
    Inspector& operator=(const Inspector&) = default;
    Inspector(Inspector&&) = default;
    Inspector& operator=(Inspector&&) = default;
};

} // namespace nexum::authoring
