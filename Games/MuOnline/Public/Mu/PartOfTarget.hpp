#pragma once

// A scene drawn only in a part of the target, such as the one that the panels of the tools leave free.

#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace mu {

// The matrix that moves and squeezes an image of the size of `area` into that part of a target, for after the
// projection of the image: what would fill the image then fills the area, and what falls outside it is still
// drawn, around it. The matrix is a Mat4 or a DMat4 of Nexum/Core/Math.hpp. The area is not empty, and is
// inside the target.
template <typename Matrix>
[[nodiscard]] Matrix SqueezeInto(nexum::render::TargetSize target, nexum::render::ClipRect area) noexcept {
    using Number = typename Matrix::value_type;
    constexpr Number kOne{1};
    constexpr Number kTwo{2};
    const auto targetWidth = static_cast<Number>(target.width);
    const auto targetHeight = static_cast<Number>(target.height);
    const auto left = static_cast<Number>(area.x);
    const auto top = static_cast<Number>(area.y);
    const auto width = static_cast<Number>(area.width);
    const auto height = static_cast<Number>(area.height);
    // The clip space of the GPU goes from −1 to 1 across the target, with Y up, and the pixels go down from
    // the top: the squeeze takes the whole clip space to the area. It moves x and y by multiples of w, so the
    // division by w that follows keeps them in the area.
    Matrix squeeze{kOne};
    squeeze[0][0] = width / targetWidth;
    squeeze[1][1] = height / targetHeight;
    squeeze[3][0] = (((kTwo * left) + width) / targetWidth) - kOne;
    squeeze[3][1] = kOne - (((kTwo * top) + height) / targetHeight);
    return squeeze;
}

} // namespace mu
