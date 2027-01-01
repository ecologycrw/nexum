#pragma once

// The people over a picture of the map, and what a click on it does (CA-14 of slices 8 and 9, and CA-21 of
// slice 10), only in the development build: the marks of the objects, the way of the character, the cell of
// its order, the choice of an object or of a cell, the order to walk and the lines that say what the marks do
// not show and why the character does not walk. It is the same for the two tabs of the map tool: the panel
// Map and the panel Ground each have one, over their own picture (MapPicture.hpp) and over the same session,
// orders and choice. It draws with ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR
// 0049), with its texts in Portuguese, as the menu of the shell.

#include <optional>
#include <span>

#include "Mu/MapTool/HeroOrders.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPicture.hpp"
#include "Mu/MapTool/MapPointer.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"

namespace mu::maptool {

// The session that a panel shows over the map.
struct SessionOnMap {
    // The map of the session, with the same opening and the same view as the panels; never null.
    SessionMap* map = nullptr;
    // The client of the session, whose counts the panels show; null without one.
    const online::OnlineClient* client = nullptr;
    // The orders of the player, the same for every panel, so the reason of a click that does not have the
    // character walk is in all of them; never null.
    HeroOrders* orders = nullptr;
};

// A place of a picture that was clicked.
struct ClickedPlace {
    // Where it is on the screen.
    nexum::core::Vec2 place;
    // The cell of the map that is there, if any.
    std::optional<nexum::gridrpg::GridCell> cell;
};

class MapPeople {
public:
    // What `session` points to must outlive this one. `choice` is the one of the shell.
    MapPeople(const SessionOnMap& session, const MapChoice& choice);

    // Takes the objects and the way of the character as they are now, on the map that was asked for last,
    // which has this size. On a map that is not the one of the character, nobody has a mark. It asks for no
    // memory (INV-13).
    void Follow(nexum::gridrpg::GridSize map) noexcept;

    // The lines that say how many objects have no mark, why the character does not walk with the last click,
    // how many times the server corrected its position and how many orders had no answer. Each one is there
    // only when it has something to say.
    void DrawNotices() const;

    // Draws into the window of ImGui: the way and the cell of the order, and the marks over them, each of the
    // same size at every zoom, with the two frames around the one of the chosen object. Whoever has no place
    // in the picture is not drawn.
    void DrawOver(const MapPicture& picture) const;

    // A click on the picture of the map `asked`. The left button chooses the object whose mark is there, or
    // the cell under it; beside the map, what was chosen stays. The right one orders the character to walk to
    // the cell of the object whose mark is there, beside which it stops, or to the cell. The mark of the
    // character itself is no target, and the right button chooses nothing.
    void Click(MapButton button, const AskedMap& asked, const MapPicture& picture, const ClickedPlace& at);

    // The marks that the last Follow took (ObjectMarks::Marks).
    [[nodiscard]] std::span<const ObjectMark> Marks() const noexcept { return m_marks.Marks(); }

private:
    void DrawWalkNotices() const;
    void Choose(const AskedMap& asked, std::optional<world::ObjectId> object,
                std::optional<nexum::gridrpg::GridCell> cell);
    void WalkTo(std::optional<world::ObjectId> object, std::optional<nexum::gridrpg::GridCell> cell);

    SessionOnMap m_session;
    MapChoice m_choice;
    ObjectMarks m_marks;
};

} // namespace mu::maptool
