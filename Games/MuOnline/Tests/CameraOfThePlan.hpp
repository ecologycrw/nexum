#pragma once

// Where the camera of the game puts a point of the world on the screen, worked out here from the numbers of
// the plan of slice 10 ("Comportamento: a câmera") and from nothing of the program: the tests of what is
// drawn over the ground compare it with these places. Its own check, against the five points that the
// knowledge center gives, is in GroundPictureTest.cpp.

#include <cmath>
#include <numbers>
#include <optional>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace camera_of_the_plan {

using nexum::core::DVec3;
using nexum::core::Vec2;
using nexum::render::ClipRect;

// The camera over a point of the world, from a distance, seen in a part of the target.
struct Camera {
    DVec3 target;
    ClipRect area;
    double distance = 1'300.0;
};

// How far a point is straight ahead of the eye, and to the right and up from there, in the unit of the map.
struct Seen {
    double ahead = 0.0;
    double right = 0.0;
    double up = 0.0;
};

[[nodiscard]] inline Seen Look(const Camera& camera, const DVec3& point) {
    // The eye is at the distance along +X -Y, and at that less 150 up; it looks 48.5 degrees up from straight
    // down, towards -X +Y.
    const double side = std::numbers::sqrt2 / 2.0;
    const double tilt = 48.5 * std::numbers::pi / 180.0;
    const double x = point.x - (camera.target.x + (side * camera.distance));
    const double y = point.y - (camera.target.y - (side * camera.distance));
    const double z = point.z - (camera.target.z + camera.distance - 150.0);
    const double along = (y - x) * side;
    return {.ahead = (along * std::sin(tilt)) - (z * std::cos(tilt)),
            .right = (x + y) * side,
            .up = (along * std::cos(tilt)) + (z * std::sin(tilt))};
}

// How much of what is 1 ahead of the eye there is from the middle of the image to its top: 40 degrees from
// side to side in an image of 4:3.
[[nodiscard]] inline double HalfHeight() {
    return std::tan(20.0 * std::numbers::pi / 180.0) * 3.0 / 4.0;
}

// The place on the screen, in pixels, also for a point behind the eye, which the division puts on the other
// side.
[[nodiscard]] inline Vec2 Divide(const Camera& camera, const Seen& seen) {
    const double half = camera.area.height / 2.0;
    const double perPixel = HalfHeight() * seen.ahead / half;
    return {static_cast<float>(camera.area.x + (camera.area.width / 2.0) + (seen.right / perPixel)),
            static_cast<float>(camera.area.y + half - (seen.up / perPixel))};
}

// The other way: the point that a place on the screen, in pixels, shows at this far straight ahead of the
// eye. At 0 ahead, it is the eye.
[[nodiscard]] inline DVec3 PointAt(const Camera& camera, Vec2 place, double ahead) {
    const double side = std::numbers::sqrt2 / 2.0;
    const double tilt = 48.5 * std::numbers::pi / 180.0;
    const double half = camera.area.height / 2.0;
    const double perPixel = HalfHeight() * ahead / half;
    const double right = (double{place.x} - camera.area.x - (camera.area.width / 2.0)) * perPixel;
    const double up = (camera.area.y + half - place.y) * perPixel;
    // How far along the ground, towards -X +Y, and up from the eye.
    const double along = (ahead * std::sin(tilt)) + (up * std::cos(tilt));
    const double rise = (up * std::sin(tilt)) - (ahead * std::cos(tilt));
    return {camera.target.x + (side * (camera.distance + right - along)),
            camera.target.y + (side * (right + along - camera.distance)),
            camera.target.z + camera.distance - 150.0 + rise};
}

// The place of a point that the camera draws: from 20 to 4,200 ahead of the eye.
[[nodiscard]] inline std::optional<Vec2> PlaceOf(const Camera& camera, const DVec3& point) {
    const Seen seen = Look(camera, point);
    return seen.ahead >= 20.0 && seen.ahead <= 4'200.0 ? std::optional(Divide(camera, seen)) : std::nullopt;
}

} // namespace camera_of_the_plan
