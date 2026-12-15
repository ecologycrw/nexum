#include "Mu/Viewer/ViewerCamera.hpp"

#include <algorithm>
#include <cmath>

namespace mu::viewer {

namespace core = nexum::core;
namespace render = nexum::render;

namespace {

// The nearest the camera sees, as a part of its distance, so the near distance is never 0.
constexpr float kNearestPart = 0.01F;

} // namespace

ViewerCamera::ViewerCamera(const ModelBounds& bounds) noexcept
    : m_center((bounds.low + bounds.high) * 0.5F),
      m_radius(std::max(core::Length(bounds.high - bounds.low) * 0.5F, kSmallestRadius)),
      // The sphere around the model touches the edges of the view.
      m_startDistance(m_radius / std::sin(kFieldOfView * 0.5F)), m_distance(m_startDistance) {}

void ViewerCamera::Turn(core::Vec2 motion) noexcept {
    m_yaw -= motion.x * kTurnPerPixel;
    m_pitch = std::clamp(m_pitch + (motion.y * kTurnPerPixel), -kMostPitch, kMostPitch);
}

void ViewerCamera::Zoom(float steps) noexcept {
    m_distance = std::clamp(m_distance * std::pow(kZoomPerStep, steps), m_startDistance * kNearestZoom,
                            m_startDistance * kFarthestZoom);
}

void ViewerCamera::Reset() noexcept {
    m_distance = m_startDistance;
    m_yaw = 0.0F;
    m_pitch = kStartPitch;
}

core::Vec3 ViewerCamera::Eye() const noexcept {
    const float flat = std::cos(m_pitch);
    // At yaw 0, on the side of −Y, where the front of the model looks.
    const core::Vec3 direction{flat * std::sin(m_yaw), -flat * std::cos(m_yaw), std::sin(m_pitch)};
    return m_center + (direction * m_distance);
}

core::Mat4 ViewerCamera::ViewProjection(float aspect) const noexcept {
    const float width = std::isfinite(aspect) && aspect > 0.0F ? aspect : 1.0F;
    // In an image taller than wide, the horizontal angle keeps kFieldOfView.
    const float fieldOfViewY =
        width >= 1.0F ? kFieldOfView : 2.0F * std::atan(std::tan(kFieldOfView * 0.5F) / width);
    const float nearDistance = std::max(m_distance - m_radius, m_distance * kNearestPart) * 0.5F;
    const float farDistance = m_distance + (m_radius * 2.0F);
    return core::Perspective(fieldOfViewY, width, nearDistance, farDistance) *
           core::LookAt(Eye(), m_center, core::Vec3{0.0F, 0.0F, 1.0F});
}

core::Mat4 ViewerCamera::ViewProjection(render::TargetSize target, render::ClipRect area) const noexcept {
    const auto targetWidth = static_cast<float>(target.width);
    const auto targetHeight = static_cast<float>(target.height);
    const auto left = static_cast<float>(area.x);
    const auto top = static_cast<float>(area.y);
    const auto width = static_cast<float>(area.width);
    const auto height = static_cast<float>(area.height);
    // The clip space of the GPU goes from −1 to 1 across the target, with Y up, and the pixels go down from
    // the top: the squeeze takes the whole clip space to the area. It moves x and y by multiples of w, so the
    // division by w that follows keeps them in the area.
    core::Mat4 squeeze{1.0F};
    squeeze[0][0] = width / targetWidth;
    squeeze[1][1] = height / targetHeight;
    squeeze[3][0] = (((2.0F * left) + width) / targetWidth) - 1.0F;
    squeeze[3][1] = 1.0F - (((2.0F * top) + height) / targetHeight);
    return squeeze * ViewProjection(width / height);
}

} // namespace mu::viewer
