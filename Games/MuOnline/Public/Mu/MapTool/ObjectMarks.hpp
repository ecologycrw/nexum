#pragma once

// The marks of the objects of the world over the map (CA-14 of slice 8 and CA-15 of slice 9), only in the
// development build and with nothing of ImGui: which objects have a mark, of which kind, where, and which one
// is at a place of the screen. They follow the places of the objects (ObjectPlaces.hpp), which they only read
// (INV-04): the mark of whoever walks goes from cell to cell, turned to where each step goes.
//
// The cells come from outside, so each one is checked against the map that is open before it has a mark
// (INV-12).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectPlaces.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

// The kinds of mark, those that are drawn over the others first.
enum class MarkKind : std::uint8_t { Hero, OtherPlayer, NpcOrMonster };

[[nodiscard]] MarkKind MarkKindOf(const world::WorldObject& object, const world::Hero& hero) noexcept;

// How far a mark goes from its middle, in pixels, the same at every zoom, so it shows on a map seen from far.
[[nodiscard]] float RadiusOf(MarkKind kind) noexcept;

struct ObjectMark {
    world::ObjectId id;
    MarkKind kind = MarkKind::NpcOrMonster;
    // ObjectPlace::cell and ObjectPlace::middle, the point of the map where the mark is drawn.
    nexum::gridrpg::GridCell cell;
    nexum::core::Vec2 middle;
    // The start of the line that shows a walk whose way nobody knows (ObjectPlace::cameFrom); nothing also
    // when that cell is not in the map.
    std::optional<nexum::gridrpg::GridCell> from;
    // Where it is turned to; nothing when nobody knows it (ObjectPlace::direction), and when the number that
    // came is no direction.
    std::optional<world::CellStep> facing;
};

class ObjectMarks {
public:
    // The most marks at a time. The server says how many objects there are, and what a frame draws has a
    // limit (nexum::render::OverlayList). It is as many as the view of the world reserves room for.
    static constexpr std::size_t kMost = 512;

    ObjectMarks();

    // Takes the marks of the objects of `places` whose cell is in the map that `view` shows, those of the
    // first kinds first. The character of the session has one from the moment it is on its map, before its
    // object comes into view. It asks for no memory (INV-13).
    void Follow(const ObjectPlaces& places, const MapView& view) noexcept;
    // Leaves no marks, for a map that is not the one of the objects.
    void Clear() noexcept;

    // The marks, those that are drawn over the others first.
    [[nodiscard]] std::span<const ObjectMark> Marks() const noexcept { return m_marks; }
    // How many objects have no mark because their cell is not in the map.
    [[nodiscard]] std::size_t OutsideTheMap() const noexcept { return m_outside; }
    // How many have none because there are more than kMost.
    [[nodiscard]] std::size_t PastTheMost() const noexcept { return m_pastTheMost; }

    // The object whose mark is at a place of the screen: the one with the nearest middle, and, of two in the
    // same cell, the one that is drawn over the other. Nothing where there is no mark.
    [[nodiscard]] std::optional<world::ObjectId> At(nexum::core::Vec2 place,
                                                    const MapView& view) const noexcept;

private:
    void TakeKind(MarkKind kind, const ObjectPlaces& places, const MapView& view) noexcept;
    void Take(world::ObjectId id, MarkKind kind, const ObjectPlace& place, const MapView& view) noexcept;

    // With room for kMost from the start.
    std::vector<ObjectMark> m_marks;
    std::size_t m_outside = 0;
    std::size_t m_pastTheMost = 0;
};

} // namespace mu::maptool
