#pragma once

// The camera of a game seen from above and from one side: it follows a point of the map, always with the same
// angles, from a distance that may change (CameraZoom.hpp). The angles, how high it is for its distance, how
// wide it sees and the two planes come from the game, as data (AerialCameraRules), so the kit has no number
// of any game (INV-03).
//
// The camera only answers where things are seen (INV-04): the view and the projection for the drawing, and
// the point under a place of the image, for the mouse. Everything is in double: far from the origin of a
// large map, the steps of a float are wide enough to move the point under the mouse and to shake the image
// while the camera moves. Whoever gives the matrices to the GPU rounds them, once.
//
// The axes and the clip space are the ones of Nexum/Core/Math.hpp: right-handed, Z up, and an eye that looks
// down its own -Z, with its +Y up on the screen.

#include <cstdint>
#include <limits>
#include <optional>

#include "Nexum/Core/Math.hpp"

namespace nexum::gridrpg {

// The numbers of a game for its camera. The lengths are in the unit of the map.
struct AerialCameraRules {
    // How the eye is turned, in degrees. Without any turn, it looks straight down, with +Y up on the screen.
    // The tilt raises what it looks at, up to the horizon at 90, which it never gets to. Then the turn takes
    // it around Z, counterclockwise when seen from above.
    double tiltDegrees = 0.0;
    double turnDegrees = 0.0;
    // How high the eye is above its target: `heightPerDistance` for each unit of the distance, and
    // `heightAdded`, whatever the distance. The angles do not depend on it, so the target is in the middle of
    // the image only where the two agree.
    double heightPerDistance = 0.0;
    double heightAdded = 0.0;
    // How wide the camera sees, in degrees, in an image `referenceAspect` times wider than it is tall. It
    // gives the vertical angle, which is the same in every image: a wider one shows more on its two sides,
    // and stretches nothing.
    double referenceFieldOfViewXDegrees = 0.0;
    double referenceAspect = 0.0;
    // Nothing nearer than the first or farther than the second is drawn, both measured straight ahead.
    double nearDistance = 0.0;
    double farDistance = 0.0;

    // Whether a camera can use the numbers. Rules that nobody filled in are not complete.
    [[nodiscard]] constexpr bool AreComplete() const noexcept {
        constexpr double kLargest = std::numeric_limits<float>::max();
        const auto isFinite = [](double number) { return number >= -kLargest && number <= kLargest; };
        return tiltDegrees >= 0.0 && tiltDegrees < 90.0 && isFinite(turnDegrees) &&
               isFinite(heightPerDistance) && isFinite(heightAdded) && referenceFieldOfViewXDegrees > 0.0 &&
               referenceFieldOfViewXDegrees < 180.0 && referenceAspect > 0.0 && isFinite(referenceAspect) &&
               nearDistance > 0.0 && nearDistance < farDistance && isFinite(farDistance);
    }
};

// The size of the image that the camera fills, in pixels.
struct ImageSize {
    std::uint32_t width = 0;
    std::uint32_t height = 0;

    friend constexpr bool operator==(const ImageSize&, const ImageSize&) noexcept = default;
};

// The camera of one frame: made from where its target is now, and never changed. It asks for no memory
// (INV-13).
class AerialCamera {
public:
    // A camera that follows `target` from `distance`, which is measured along the ground: from the target to
    // the point below the eye. A number that is not finite, or that a float cannot hold, counts as 0, so the
    // matrices only have finite numbers (INV-12). The rules have to be complete: they are constants of the
    // game.
    AerialCamera(const AerialCameraRules& rules, const core::DVec3& target, double distance) noexcept;

    [[nodiscard]] const core::DVec3& Eye() const noexcept { return m_eye; }

    // Takes a point of the world to the space of the eye.
    [[nodiscard]] core::DMat4 View() const noexcept;

    // Takes a point of the space of the eye to the clip space, for an image of this size. The one of an image
    // without any pixel is the one of a square.
    [[nodiscard]] core::DMat4 Projection(ImageSize image) const noexcept;

    // The point of the world that is seen at a place of the image, `depth` straight ahead of the eye: the
    // line of sight goes from Eye() through it. The depth is not the length of that line, which is longer
    // away from the middle of the image. The place is in pixels from the top left corner of the image, with y
    // going down, so the middle of an image of 800 x 600 is (400, 300).
    //
    // Nothing for a place outside the image, for any place of an image without any pixel, and for a number
    // that is not finite or a depth that is not ahead of the eye (INV-12).
    [[nodiscard]] std::optional<core::DVec3> PointSeenAt(core::Vec2 place, ImageSize image,
                                                         double depth) const noexcept;

private:
    core::DVec3 m_eye;
    // From the space of the eye to the world.
    core::DQuat m_rotation;
    // Half the height of what is seen, at the depth of 1.
    double m_halfHeight;
    double m_nearDistance;
    double m_farDistance;
};

} // namespace nexum::gridrpg
