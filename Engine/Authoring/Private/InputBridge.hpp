#pragma once

#include <cstdint>

#include <imgui.h>

#include "Nexum/Authoring/ToolShell.hpp"
#include "Nexum/Platform/Application.hpp"
#include "Nexum/Platform/Input.hpp"

namespace nexum::authoring {

// The input bridge of the shell (CA-10 of slice 5): the events of the platform become those of ImGui, and the
// shell says who uses each one. It uses only what the platform gives every module, so the library of the
// platform never appears here (INV-10).

// The modifier keys held now, each side apart: a Ctrl stays held while the other Ctrl is.
class HeldModifiers {
public:
    // Notes a key that went down or up. A key that is not a modifier changes nothing.
    void Note(platform::Key key, bool down) noexcept;

    [[nodiscard]] bool Control() const noexcept;
    [[nodiscard]] bool Shift() const noexcept;
    [[nodiscard]] bool Alt() const noexcept;
    // The Windows key, or Command on a Mac.
    [[nodiscard]] bool System() const noexcept;

private:
    // One bit for each of the eight modifier keys, in the order of their values in Nexum/Platform/Input.hpp,
    // from Key::LeftControl (bit 0) to Key::RightSystem (bit 7).
    std::uint8_t m_held = 0;
};

// Gives an event of the window to ImGui, which takes it at the start of the next frame. The events that are
// not input change nothing.
void GiveToGui(ImGuiIO& io, const platform::Event& event, HeldModifiers& modifiers) noexcept;

// Who uses an event of the window, by what ImGui said at the start of the last frame (ToolShell::OnEvent).
[[nodiscard]] EventUse UseOf(const ImGuiIO& io, const platform::Event& event) noexcept;

} // namespace nexum::authoring
