#pragma once

// What a camera sees of the world, and whether something in a box may appear in its image. Whoever draws asks
// it at every frame, so that only what may appear goes to the GPU (INV-13: it asks for no memory).

#include <array>

#include "Nexum/Core/Math.hpp"

namespace nexum::gridrpg {

// A box in the world, with its sides along the axes: from its least x, y and z to its most.
struct WorldBox {
    core::Vec3 least{};
    core::Vec3 most{};

    friend bool operator==(const WorldBox&, const WorldBox&) = default;
};

// The part of the world inside an image, between the near and the far distance of its camera.
class ViewVolume {
public:
    // From the matrix that takes a point of the world to the clip space of the image (Nexum/Core/Math.hpp):
    // the projection times the view, before anyone rounds it for the GPU.
    explicit ViewVolume(const core::DMat4& viewProjection) noexcept;

    // Whether something inside the box may appear in the image.
    //
    // A false is certain: nothing in the box appears, also after the matrix is rounded to float and the GPU
    // works out the place of each point with it. So a box that only touches the edge of the image may be
    // seen. A true may be wrong: a box that is outside past a corner of the image, or that something else
    // hides, may be drawn for nothing, and the image is the same.
    //
    // The box may be behind the eye, around it or larger than all that is seen. A side of the image whose
    // numbers are not finite leaves nothing out (INV-12).
    [[nodiscard]] bool MaySee(const WorldBox& box) const noexcept;

private:
    // One of the six sides of the volume. A point is on the inner side when its product with `inward`, plus
    // `offset`, is not below 0.
    struct Side {
        core::DVec3 inward{};
        double offset = 0.0;
        // The largest that each number of the product may be, for how far the rounding may move a point.
        core::DVec3 largest{};
        double largestOffset = 0.0;
    };

    std::array<Side, 6> m_sides;
};

} // namespace nexum::gridrpg
