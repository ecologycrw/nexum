#pragma once

// The camera of the model viewer, only in the development build (the plan of slice 4, "O visualizador"): it
// turns around the center of the model, starts looking at its front from a little above, and moves away far
// enough for the model to fit. The axes are those of MU, in the knowledge center's spec of the models ("Eixos
// e rotações"): Z is up, and the front of a model looks to −Y. The camera, its angles and its distances are
// the Nexum's own: the original has no viewer.

#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace mu::viewer {

// The box around the vertices of a model, in the space of the model.
struct ModelBounds {
    nexum::core::Vec3 low{0.0F, 0.0F, 0.0F};
    nexum::core::Vec3 high{0.0F, 0.0F, 0.0F};
};

class ViewerCamera {
public:
    // The vertical angle of the view, in radians, when the image is wider than it is tall; in a taller image,
    // it is the horizontal one, so the model fits either way.
    static constexpr float kFieldOfView = 0.785398163F;
    // How high the camera starts above the center of the model, as an angle, in radians: 20°.
    static constexpr float kStartPitch = 0.349065850F;
    // The camera never goes past 85° above or below the center, where the view would turn over.
    static constexpr float kMostPitch = 1.483529864F;
    // The turn for each pixel the pointer moves while dragging, in radians.
    static constexpr float kTurnPerPixel = 0.01F;
    // Each step of the wheel away from the user takes the camera this much nearer: its distance times 0.9.
    static constexpr float kZoomPerStep = 0.9F;
    // The camera stays between a tenth and 20 times the distance it starts at.
    static constexpr float kNearestZoom = 0.1F;
    static constexpr float kFarthestZoom = 20.0F;
    // A model smaller than this, such as one with no vertex, is framed as a sphere of this radius.
    static constexpr float kSmallestRadius = 0.01F;

    explicit ViewerCamera(const ModelBounds& bounds) noexcept;

    // Turns the camera around the center by the motion of the pointer, in pixels: to the right turns it to
    // the left of the model, as if the model turned with the pointer, and down raises it.
    void Turn(nexum::core::Vec2 motion) noexcept;

    // Moves the camera nearer by `steps` of the wheel, or farther when they are negative.
    void Zoom(float steps) noexcept;

    // Back to where the camera started.
    void Reset() noexcept;

    [[nodiscard]] nexum::core::Vec3 Center() const noexcept { return m_center; }
    [[nodiscard]] nexum::core::Vec3 Eye() const noexcept;
    [[nodiscard]] float Distance() const noexcept { return m_distance; }
    [[nodiscard]] float Pitch() const noexcept { return m_pitch; }

    // The view and then the perspective projection, for an image `aspect` times wider than it is tall.
    [[nodiscard]] nexum::core::Mat4 ViewProjection(float aspect) const noexcept;

    // The view and the projection for the part `area` of an image of `target` pixels, such as the center
    // that the panels of the tools leave free (the decision of the owner in slice 5, T24): the projection of
    // an image of the size of the area, moved and squeezed into it, so the model is framed in the area as it
    // would be in a whole image of that size. What falls outside the area is still drawn, around it. `area`
    // must be inside the target and not empty.
    [[nodiscard]] nexum::core::Mat4 ViewProjection(nexum::render::TargetSize target,
                                                   nexum::render::ClipRect area) const noexcept;

private:
    nexum::core::Vec3 m_center;
    float m_radius;
    float m_startDistance;
    float m_distance;
    // The turn around Z, 0 when the camera looks at the front of the model from −Y.
    float m_yaw = 0.0F;
    float m_pitch = kStartPitch;
};

} // namespace mu::viewer
