#include "Mu/MapTool/GroundView.hpp"

#include <algorithm>
#include <cmath>
#include <cstdint>

#include "Mu/Ground/CameraTarget.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/PartOfTarget.hpp"

namespace mu::maptool {

using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::gridrpg::AerialCamera;
using nexum::gridrpg::ImageSize;
using nexum::render::ClipRect;

namespace {

constexpr float kHalfPixel = 0.5F;
// More steps of the wheel than the camera has distances do nothing more.
constexpr auto kMostSteps = static_cast<float>(ground::kZoomDistances.size());

} // namespace

ImageSize ImageOf(ClipRect area) noexcept {
    return {.width = static_cast<std::uint32_t>(area.width),
            .height = static_cast<std::uint32_t>(area.height)};
}

GroundView::GroundView(std::optional<nexum::gridrpg::GridCell> start) noexcept
    : m_start(start), m_zoom(ground::kZoomRules) {}

void GroundView::StartFrame(nexum::render::TargetSize target, float alpha) noexcept {
    m_target = target;
    m_alpha = alpha;
    m_sight.reset();
}

void GroundView::TurnWheel(float steps) noexcept {
    m_wheel = std::clamp(m_wheel + steps, -kMostSteps, kMostSteps);
    const float whole = std::trunc(m_wheel);
    m_wheel -= whole;
    m_zoom.Step(-static_cast<std::int32_t>(whole));
}

void GroundView::Drag(ClipRect area, Vec2 from, Vec2 to) noexcept {
    if (m_point) {
        *m_point += ReachOf(area, from) - ReachOf(area, to);
    }
}

Vec2 GroundView::ReachOf(ClipRect area, Vec2 place) const noexcept {
    const Vec2 inside{
        std::clamp(place.x - static_cast<float>(area.x), 0.0F, static_cast<float>(area.width) - kHalfPixel),
        std::clamp(place.y - static_cast<float>(area.y), 0.0F, static_cast<float>(area.height) - kHalfPixel)};
    // Around a target at the origin, so what is found is already measured from it.
    const AerialCamera camera(ground::kCameraRules, DVec3{}, Distance());
    const std::optional<DVec3> far =
        camera.PointSeenAt(inside, ImageOf(area), ground::kCameraRules.farDistance);
    if (!far) {
        return {};
    }
    // The camera looks down at every place of the image, also at its top, so each line of sight goes through
    // the level of the target.
    const DVec3 eye = camera.Eye();
    const DVec3 reached = eye + ((*far - eye) * (eye.z / (eye.z - far->z)));
    return Vec2{static_cast<float>(reached.x), static_cast<float>(reached.y)} / ground::kHeightRules.cellSide;
}

const GroundSight& GroundView::See(const nexum::gridrpg::HeightGrid& heights, ClipRect area) noexcept {
    const nexum::gridrpg::GridSize size = heights.Size();
    if (!m_point) {
        m_point = m_start ? MiddlePointOf(*m_start)
                          : Vec2{static_cast<float>(size.columns), static_cast<float>(size.rows)} * 0.5F;
    }
    const Vec2 first = MiddlePointOf({.x = 0, .y = 0});
    const Vec2 last = MiddlePointOf({.x = size.columns - 1, .y = size.rows - 1});
    m_point = Vec2{std::clamp(m_point->x, first.x, last.x), std::clamp(m_point->y, first.y, last.y)};
    const AerialCamera camera(ground::kCameraRules,
                              ground::CameraTargetAt(heights, *m_point * ground::kHeightRules.cellSide),
                              Distance());
    return m_sight.emplace(GroundSight{.target = m_target,
                                       .area = area,
                                       .camera = camera,
                                       .viewProjection = SqueezeInto<DMat4>(m_target, area) *
                                                         camera.Projection(ImageOf(area)) * camera.View()});
}

} // namespace mu::maptool
