#pragma once

// What the pointer does over a picture of the map, by one rule for the two tabs of the map tool (CA-13 of
// slice 8, CA-14 of slice 9 and CA-21 of slice 10): which press is a click, which one is a drag, and which
// button counts. Only in the development build. The panels that use it draw with ImGui, and ask it about the
// item that ImGui has just made, the place of the picture.

#include <cstdint>
#include <optional>

#include "Nexum/Core/Math.hpp"

namespace mu::maptool {

// The buttons that do something over the map.
enum class MapButton : std::uint8_t { Left, Right };

// What the pointer did over the place in one frame.
struct PointerUse {
    // How much the wheel turned over it, in steps.
    float wheel = 0.0F;
    // How far a drag with the left button went since the frame before, in pixels; nothing without one.
    std::optional<nexum::core::Vec2> drag;
    // The button of a click that ended in this frame.
    std::optional<MapButton> click;
};

class MapPointer {
public:
    // Looks at the last item that ImGui made, which takes the presses of both buttons. `letGo` says that a
    // press that started there ended there in this frame, as ImGui::InvisibleButton returns it.
    //
    // A press that never went farther than the threshold of ImGui for a drag is a click, when the button goes
    // up over the place, and moves nothing. The first motion of a drag has what the pointer moved since the
    // press. A drag is never a click, not even when it comes back to where it started, or ends in the frame
    // of its motion. Only one button counts at a time: the one that went down first.
    [[nodiscard]] PointerUse Take(bool letGo);

    // The press that is held now is no click anymore, for a place where the map that was pressed is gone.
    void DropPress() noexcept { m_dragged = true; }

private:
    // The button of the press that is held, or that ended last, and whether it was a drag.
    MapButton m_button = MapButton::Left;
    bool m_dragged = false;
};

// The place of the pointer: the middle of the pixel where it is, so what is found under it is what the pixel
// shows.
[[nodiscard]] nexum::core::Vec2 PointerPlace() noexcept;

} // namespace mu::maptool
