#include "Nexum/GridRpg/Camera/AerialCamera.hpp"

#include <cmath>
#include <limits>
#include <numbers>

#include "Nexum/Core/Assert.hpp"

namespace nexum::gridrpg {

namespace {

constexpr double kLargest = std::numeric_limits<float>::max();

[[nodiscard]] constexpr double Radians(double degrees) noexcept {
    return degrees * std::numbers::pi / 180.0;
}

// The number, or 0 when no float can hold it. A number that is not a number is not between the two either.
[[nodiscard]] double Counted(double number) noexcept {
    return number >= -kLargest && number <= kLargest ? number : 0.0;
}

// How the eye is turned. The tilt comes first, around its own X, which is still the one of the world.
[[nodiscard]] core::DQuat RotationOf(const AerialCameraRules& rules) noexcept {
    return core::RotationFromEuler(core::DVec3{Radians(rules.tiltDegrees), 0.0, Radians(rules.turnDegrees)});
}

// The eye is behind its target, against the way it looks when seen from above.
[[nodiscard]] core::DVec3 EyeOf(const AerialCameraRules& rules, const core::DVec3& target,
                                double distance) noexcept {
    const double turn = Radians(rules.turnDegrees);
    return {target.x + (std::sin(turn) * distance), target.y - (std::cos(turn) * distance),
            target.z + (rules.heightPerDistance * distance) + rules.heightAdded};
}

[[nodiscard]] double AspectOf(ImageSize image) noexcept {
    return image.width > 0 && image.height > 0 ? static_cast<double>(image.width) / image.height : 1.0;
}

} // namespace

AerialCamera::AerialCamera(const AerialCameraRules& rules, const core::DVec3& target,
                           double distance) noexcept
    : m_eye(EyeOf(rules, {Counted(target.x), Counted(target.y), Counted(target.z)}, Counted(distance))),
      m_rotation(RotationOf(rules)),
      m_halfHeight(std::tan(Radians(rules.referenceFieldOfViewXDegrees) / 2.0) / rules.referenceAspect),
      m_nearDistance(rules.nearDistance), m_farDistance(rules.farDistance) {
    NEXUM_ASSERT(rules.AreComplete());
}

core::DMat4 AerialCamera::View() const noexcept {
    const core::DQuat toEye = core::Inverse(m_rotation);
    return core::MakeTransform(toEye * -m_eye, toEye);
}

core::DMat4 AerialCamera::Projection(ImageSize image) const noexcept {
    return core::Perspective(2.0 * std::atan(m_halfHeight), AspectOf(image), m_nearDistance, m_farDistance);
}

std::optional<core::DVec3> AerialCamera::PointSeenAt(core::Vec2 place, ImageSize image,
                                                     double depth) const noexcept {
    const double x = place.x;
    const double y = place.y;
    // Written so that a number that is not a number does not pass either.
    const bool isInside = x >= 0.0 && x < image.width && y >= 0.0 && y < image.height;
    if (!isInside || !(depth > 0.0 && depth <= kLargest)) {
        return std::nullopt;
    }
    // How far the place is from the middle of the image, from -1 to 1, to the right and up.
    const double right = (2.0 * x / image.width) - 1.0;
    const double up = 1.0 - (2.0 * y / image.height);
    const double halfHeight = m_halfHeight * depth;
    return m_eye + (m_rotation * core::DVec3{right * halfHeight * AspectOf(image), up * halfHeight, -depth});
}

} // namespace nexum::gridrpg
