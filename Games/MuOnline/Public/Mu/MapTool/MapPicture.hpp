#pragma once

// Where the points of a map are on the screen, for what is drawn over it: the marks of the objects, the way
// of the character and the cell of its order. The map tool has two pictures of the same map, the one seen
// from above (MapView.hpp) and the ground in 3D (GroundPicture.hpp), and what goes over them is written once,
// over this contract. Only in the development build, and with nothing of ImGui.
//
// A point of the map is counted in cells, from its corner, and a place of the screen, in pixels of the
// target, which grow down (MapView.hpp).

#include <optional>

#include "Mu/World/Directions.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::maptool {

class MapPicture {
public:
    // Where a point of the map is on the screen, also outside the part where the picture is drawn. Nothing
    // for one that the picture has no place for.
    [[nodiscard]] virtual std::optional<nexum::core::Vec2> SeenAt(nexum::core::Vec2 point) const noexcept = 0;

    // Which way a step from that point goes on the screen. Only its direction counts: it may have any length
    // but 0. Nothing for a point without a place.
    [[nodiscard]] virtual std::optional<nexum::core::Vec2>
    StepSeenFrom(nexum::core::Vec2 point, world::CellStep step) const noexcept = 0;

    // In how many straight parts a line from a cell to the next one is drawn: more than one where the line
    // bends on the screen. An even number has a part that ends at the edge between the two.
    [[nodiscard]] virtual int PartsOfStep() const noexcept = 0;

protected:
    MapPicture() = default;
    ~MapPicture() = default;
    MapPicture(const MapPicture&) = default;
    MapPicture& operator=(const MapPicture&) = default;
    MapPicture(MapPicture&&) = default;
    MapPicture& operator=(MapPicture&&) = default;
};

} // namespace mu::maptool
