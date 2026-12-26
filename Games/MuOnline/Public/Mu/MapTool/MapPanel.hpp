#pragma once

// The panel Map of the map tool (CA-12, CA-13 and CA-14 of slice 8 and CA-14 of slice 9; the plans, "A
// ferramenta do mapa"), only in the development build: the map that is open, seen from above, with X to the
// right and Y up, and, on the map of the session, the marks of the character and of the objects around it,
// with the way of the character. The wheel goes nearer and farther around the pointer, a drag with the left
// button moves the map, a click chooses an object or a cell, a click with the right button has the character
// walk, and the line under the map says which cell is under the pointer. The panel draws with ImGui through
// the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049); what it shows of the map and the
// conversion between the cells and the screen are in MapView.hpp, the map of the session in SessionMap.hpp,
// the marks in ObjectMarks.hpp, the orders in HeroOrders.hpp, the choice in MapChoice.hpp, and the colors in
// MapLayers.hpp, all with nothing of ImGui. The texts of the panel are in Portuguese, as the menu of the
// shell; the reasons of the files come in English from the engine.

#include <cstdint>
#include <optional>

#include "Mu/MapTool/HeroOrders.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapImage.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/OnlineClient.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace mu::maptool {

// The session that the panel shows on the map.
struct SessionOnMap {
    // The map of the session, with the same opening and the same view as the panel; never null.
    SessionMap* map = nullptr;
    // The client of the session, which takes the orders of the player; null without one.
    online::OnlineClient* client = nullptr;
};

class MapPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the center of the default arrangement.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Map", .title = "Mapa", .side = nexum::authoring::PanelSide::Center};

    // `choice` is the one of the shell of the panel. `opening`, `view`, what `session` points to, `textures`,
    // the store that the shell draws with, and `log` must outlive the panel.
    MapPanel(const MapOpening& opening, MapView& view, const SessionOnMap& session, const MapChoice& choice,
             nexum::render::TextureStore& textures, nexum::debug::Logger& log);

    // Follows the map that was asked for last (MapView::Follow and MapImage::Follow), then draws it, with the
    // lines between the cells from MapView::kPixelsPerCellOfLines on, and, under it, the cell under the
    // pointer, with its place, its value and the names of all its attributes, or how many cells the map has.
    // Without a map that is open, or without its image, it says why, and nothing of the map before is there.
    // A panel too small for a pixel of the map draws nothing. A frame in which neither the map nor the layers
    // changed asks for no memory (INV-13).
    //
    // A click chooses the cell under the pointer when the button goes up, the one that the line under the map
    // says. A click is a press that never went farther than the threshold of ImGui for a drag, so moving the
    // map chooses nothing, and neither does a click beside the map: what was chosen stays. The chosen cell
    // has two frames around it, outside its pixels, of the same width at every zoom, so it shows on a map
    // seen from far, and its own color is never covered.
    //
    // On the map of the session (SessionMap::ShowsObjects), the objects have their marks over the cells, of
    // the same size at every zoom (ObjectMarks.hpp): each where the object is now, between two cells while it
    // walks, with a short line to where it is turned to. The marks of the players are over those of the NPCs
    // and of the monsters, and the one of the character over all. A click on a mark chooses its object, and
    // not the cell under it, and the mark then has the two frames. Without the grid of that map, the panel
    // says which one is missing, and the marks are over an empty place. Over the map, the panel says how many
    // times the server changed cells, which are not painted, and how many objects have no mark. A drag stops
    // the view from following the character.
    //
    // A click with the right button orders the character to walk to the cell where the button goes up, or to
    // the one of the object whose mark is there, beside which it stops. It is a click by the same rule as the
    // one of the left button, chooses nothing, and the view goes on following the character. Only one button
    // counts at a time: the one that went down first over the map. Under the marks, a line shows the way that
    // the character still has, and a cross, the cell of the order. When the character does not walk with the
    // click, the panel says why, over any map, and it always says how many times the server corrected its
    // position and how many orders to walk had no answer, when there was any.
    void Draw() override;

    // The opening (AskedMap::opening) of the map whose image the last Draw drew; 0 when it drew none.
    [[nodiscard]] std::uint64_t DrawnOpening() const noexcept { return m_drawnOpening; }

private:
    // The buttons that do something over the map.
    enum class MapButton : std::uint8_t { Left, Right };

    // Why the map, or its image, is not there.
    void DrawWithoutMap(const AskedMap& asked) const;
    // What the marks do not show.
    void DrawNotices() const;
    // Why the character does not walk, and what the server did with its walks.
    void DrawWalkNotices() const;
    // The map, without its colors when there is no image, and what is over it.
    void DrawMap(const AskedMap& asked, std::optional<nexum::render::TextureHandle> texture);
    // The wheel, the drag and the click over the item that ImGui has just made, the place of the map.
    // `letGo` says that a press that started there ended there in this frame.
    void TakePointer(const AskedMap& asked, bool letGo);
    // A click there: the object whose mark is there, or the cell.
    void ChooseAt(const AskedMap& asked, nexum::core::Vec2 place);
    // A click with the right button there: the character walks to the object whose mark is there, or to the
    // cell.
    void WalkTo(nexum::core::Vec2 place);

    const MapOpening* m_opening;
    MapView* m_view;
    SessionMap* m_session;
    const online::OnlineClient* m_client;
    MapChoice m_choice;
    ObjectMarks m_marks;
    HeroOrders m_orders;
    // The button of the press that is held, or that ended last, and whether it was a drag.
    MapButton m_button = MapButton::Left;
    bool m_dragged = false;
    std::uint64_t m_drawnOpening = 0;
    MapImage m_image;
};

} // namespace mu::maptool
