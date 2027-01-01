#pragma once

// Where the camera of the map tool is over the ground in 3D (CA-20 of slice 10; the plan, "A ferramenta do
// mapa"), only in the development build and with nothing of ImGui: the point of the map that it looks at, how
// far it is, and what it sees in one frame, in the part of the target that the panel gives it. The camera is
// the one of the game (Mu/Ground/GroundNumbers.hpp), with its angles and its 8 distances; only the zoom,
// which starts locked in the game, is free here.
//
// A point of the map is counted in cells, from its corner, as in the map seen from above (MapView.hpp).

#include <optional>

#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Camera/AerialCamera.hpp"
#include "Nexum/GridRpg/Camera/CameraZoom.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace mu::maptool {

// What the camera sees in one frame. Everything that the frame draws over the ground is placed with it, so
// nothing of the image is of another moment.
struct GroundSight {
    // The size of the target, and the part of it where the ground is seen, in pixels.
    nexum::render::TargetSize target;
    nexum::render::ClipRect area;
    nexum::gridrpg::AerialCamera camera;
    // From the world to the clip space of the whole target.
    nexum::core::DMat4 viewProjection;
};

// The size of the image that the camera fills in this part of a target.
[[nodiscard]] nexum::gridrpg::ImageSize ImageOf(nexum::render::ClipRect area) noexcept;

class GroundView {
public:
    // Looks at the middle of `start` whenever another map opens, or of the nearest cell that the map has.
    // Without it, at the middle of the map.
    explicit GroundView(std::optional<nexum::gridrpg::GridCell> start = std::nullopt) noexcept;

    // Another map was asked for: the camera goes to where it starts in it.
    void StartAgain() noexcept { m_point.reset(); }

    // A tick goes by: the camera goes on to the distance that the wheel asked for.
    void Tick() noexcept { m_zoom.Advance(); }

    // A frame starts, drawn into a target of this size, `alpha` after the last tick
    // (nexum::time::TickClock::Alpha). Nothing is seen in it until See.
    void StartFrame(nexum::render::TargetSize target, float alpha) noexcept;

    // Turns the wheel: each whole step away from the person goes to the next nearer distance, and towards
    // them, to the next farther one. The parts of a step add up, as the ones of a touchpad.
    void TurnWheel(float steps) noexcept;

    // The camera looks at this point of the map from now on.
    void LookAt(nexum::core::Vec2 point) noexcept { m_point = point; }

    // The pointer drags the ground from one place of the target to another, both in pixels: the point of the
    // ground that was at the first one goes to the second one, as if the ground were level at the height of
    // what the camera looks at. A place outside the area counts as the nearest one inside it.
    void Drag(nexum::render::ClipRect area, nexum::core::Vec2 from, nexum::core::Vec2 to) noexcept;

    // What the camera sees now of the ground with these heights, in this area, which has at least one pixel
    // and is inside the target. The point that it looks at stays on the map: never past the middle of the
    // cells at its edge. The answer is the one of Sight, until the next See or StartFrame.
    const GroundSight& See(const nexum::gridrpg::HeightGrid& heights, nexum::render::ClipRect area) noexcept;

    // What this frame sees; nothing without a See since StartFrame.
    [[nodiscard]] const std::optional<GroundSight>& Sight() const noexcept { return m_sight; }

private:
    // How far the camera is now.
    [[nodiscard]] double Distance() const noexcept { return m_zoom.DistanceAt(m_alpha); }
    // The point of level ground under a place of the target, from the point that the camera looks at, in
    // cells.
    [[nodiscard]] nexum::core::Vec2 ReachOf(nexum::render::ClipRect area,
                                            nexum::core::Vec2 place) const noexcept;

    std::optional<nexum::gridrpg::GridCell> m_start;
    // Nothing until the camera sees the map that was asked for.
    std::optional<nexum::core::Vec2> m_point;
    nexum::gridrpg::CameraZoom m_zoom;
    // The part of a step of the wheel that did not move the camera yet.
    float m_wheel = 0.0F;
    nexum::render::TargetSize m_target;
    float m_alpha = 0.0F;
    std::optional<GroundSight> m_sight;
};

} // namespace mu::maptool
