#include "Mu/MapTool/MapPointer.hpp"

#include <cmath>

#include "Nexum/Authoring/Gui.hpp"

namespace mu::maptool {

using nexum::core::Vec2;

namespace {

constexpr float kHalfPixel = 0.5F;

// Whether the pointer went as far as a drag in the frame in which the button went up, which ImGui does not
// count as one: a quick drag may end in the same frame as its motion.
[[nodiscard]] bool LetGoFarFromThePress(ImGuiMouseButton button) {
    const ImVec2 motion = ImGui::GetMouseDragDelta(button, 0.0F);
    const float threshold = ImGui::GetIO().MouseDragThreshold;
    return (motion.x * motion.x) + (motion.y * motion.y) >= threshold * threshold;
}

} // namespace

PointerUse MapPointer::Take(bool letGo) {
    PointerUse use;
    if (ImGui::IsItemHovered()) {
        use.wheel = ImGui::GetIO().MouseWheel;
    }
    if (ImGui::IsItemActivated()) {
        m_dragged = false;
        // ImGui keeps the item for the button that went down first, and gives the left one for both at once.
        m_button = ImGui::IsMouseClicked(ImGuiMouseButton_Left) ? MapButton::Left : MapButton::Right;
    }
    const bool isLeft = m_button == MapButton::Left;
    const ImGuiMouseButton button = isLeft ? ImGuiMouseButton_Left : ImGuiMouseButton_Right;
    if (ImGui::IsItemActive() && ImGui::IsMouseDragging(button)) {
        m_dragged = true;
        if (isLeft) {
            const ImVec2 motion = ImGui::GetMouseDragDelta(button);
            ImGui::ResetMouseDragDelta(button);
            use.drag = Vec2{motion.x, motion.y};
        }
    }
    if (letGo && !m_dragged && !LetGoFarFromThePress(button)) {
        use.click = m_button;
    }
    return use;
}

Vec2 PointerPlace() noexcept {
    const ImVec2 pointer = ImGui::GetMousePos();
    return Vec2{std::floor(pointer.x) + kHalfPixel, std::floor(pointer.y) + kHalfPixel};
}

} // namespace mu::maptool
