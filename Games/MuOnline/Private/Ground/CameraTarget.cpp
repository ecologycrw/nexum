#include "Mu/Ground/CameraTarget.hpp"

#include "Mu/Ground/GroundNumbers.hpp"

namespace mu::ground {

nexum::core::DVec3 CameraTargetAt(const nexum::gridrpg::HeightGrid& heights,
                                  nexum::core::Vec2 place) noexcept {
    const double height =
        heights.IsSpecialAt(place) ? kCameraHeightOnSpecialCell : double{heights.HeightAt(place)};
    return {place.x, place.y, height};
}

} // namespace mu::ground
