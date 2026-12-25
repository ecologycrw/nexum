#pragma once

// The marks of the objects of the world over the map (CA-14 of slice 8; the plan, "A ferramenta do mapa"),
// only in the development build and with nothing of ImGui: which objects have a mark, of which kind, in which
// cell, and which one is at a place of the screen. They follow the view of the world, which they only read
// (INV-04).
//
// An object is in the cell that the server said: the one it walks to, when it walks, with a line from the one
// it came from, because nobody knows the way between them before the search of slice 9. The cells come from
// outside, so each one is checked against the map that is open before it has a mark (INV-12).

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "Mu/MapTool/MapView.hpp"
#include "Mu/World/Directions.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"

namespace mu::maptool {

// Whether the object with this id is the character of the session.
[[nodiscard]] bool IsHero(const world::Hero& hero, world::ObjectId id) noexcept;

// The kinds of mark, those that are drawn over the others first.
enum class MarkKind : std::uint8_t { Hero, OtherPlayer, NpcOrMonster };

[[nodiscard]] MarkKind MarkKindOf(const world::WorldObject& object, const world::Hero& hero) noexcept;

// How far a mark goes from its middle, in pixels, the same at every zoom, so it shows on a map seen from far.
[[nodiscard]] float RadiusOf(MarkKind kind) noexcept;

[[nodiscard]] nexum::gridrpg::GridCell GridCellOf(world::Cell cell) noexcept;
// The cell of an object on the map: where it stands, or where it walks to.
[[nodiscard]] nexum::gridrpg::GridCell CellOfObject(const world::WorldObject& object) noexcept;
// The same for the object with this id, or nothing when it is not in view. The character of the session has a
// cell also before its object comes into view, the one of its data.
[[nodiscard]] std::optional<nexum::gridrpg::GridCell> CellOf(const world::WorldView& world,
                                                             world::ObjectId id) noexcept;

struct ObjectMark {
    world::ObjectId id;
    MarkKind kind = MarkKind::NpcOrMonster;
    nexum::gridrpg::GridCell cell;
    // The cell it walks from; nothing when it stands, or when that cell is not in the map.
    std::optional<nexum::gridrpg::GridCell> from;
    // Where it is turned to; nothing when it walks, because the server only says where it was turned to
    // before the walk, and when the number that came is no direction.
    std::optional<world::CellStep> facing;
};

class ObjectMarks {
public:
    // The most marks at a time. The server says how many objects there are, and what a frame draws has a
    // limit (nexum::render::OverlayList). It is as many as the view of the world reserves room for.
    static constexpr std::size_t kMost = 512;

    ObjectMarks();

    // Takes the marks of the objects of `world` whose cell is in the map that `view` shows, those of the
    // first kinds first. The character of the session has one from the moment it is on its map, before its
    // object comes into view. It asks for no memory (INV-13).
    void Follow(const world::WorldView& world, const MapView& view) noexcept;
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
    void TakeKind(MarkKind kind, const world::WorldView& world, const MapView& view) noexcept;
    void Take(const ObjectMark& mark, const MapView& view) noexcept;

    // With room for kMost from the start.
    std::vector<ObjectMark> m_marks;
    std::size_t m_outside = 0;
    std::size_t m_pastTheMost = 0;
};

} // namespace mu::maptool
