#pragma once

// The panel "Chão" of the map tool (CA-19 to CA-21 of slice 10; the plan, "A ferramenta do mapa"), only in
// the development build: the ground of the open map in 3D, through the camera of the game. The ground itself
// is the scene of the program, which is seen through the panel (PanelEntry::showsScene): the panel says where
// (SceneArea), and moves the camera (GroundView.hpp) with the pointer, or has it follow the character of the
// session (SessionMap.hpp). Over the ground, where GroundPicture.hpp says, it draws the cell under the
// pointer, the chosen one and the people of the session, and takes the same clicks as the panel Map
// (MapPeople.hpp). The panel draws with ImGui through the single header of the shell
// (Nexum/Authoring/Gui.hpp, ADR 0049). Its texts are in Portuguese, as the menu of the shell; the reasons
// come in English from the engine.

#include <optional>

#include "Mu/Ground/GroundLoading.hpp"
#include "Mu/MapTool/GroundPicture.hpp"
#include "Mu/MapTool/GroundView.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapPeople.hpp"
#include "Mu/MapTool/MapPointer.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/HeightGrid.hpp"
#include "Nexum/Render/OverlayList.hpp"

namespace mu::maptool {

class GroundPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the center of the default arrangement, which it shares with the panel Map.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Ground", .title = "Chão", .side = nexum::authoring::PanelSide::Center, .showsScene = true};

    // `loading` and `opening` have the same map, asked for in the same frame: the ground, and the attributes
    // of its cells. `choice` is the one of the shell of the panel. The others, and what `session` points to,
    // must outlive the panel.
    GroundPanel(const ground::GroundLoading& loading, const MapOpening& opening, GroundView& view,
                const SessionOnMap& session, const MapChoice& choice);

    // Draws what is around the ground, and has the camera see it (GroundView::See) in what is left of the
    // window. Without a ground, it says why: no map was asked for, the map is still loading, or it cannot be
    // drawn, with the reason.
    //
    // Over the ground, the wheel takes the camera nearer and farther, and a drag with the left button moves
    // it over the map, and has it stop following the character. The button of this panel has it follow the
    // character again, as the key of the panel Around does (SessionMap::SetFollowsHero): the ground and the
    // map seen from above follow it, or not, together. A frame asks for no memory (INV-13).
    //
    // The cell of the ground under the pointer has a mark, with its corners on the ground, so it goes with a
    // slope, and the line under the ground says its place and its attributes, as the one of the panel Map.
    // The chosen cell has the two frames that it has there. On the map of the session, the objects have their
    // marks over the ground, with the way of the character and the cell of its order. Everything is placed
    // with the camera of this same frame.
    //
    // A click does what it does in the panel Map, with the same rule for what is a click (MapPointer), at the
    // cell that is marked: the left button chooses the cell, or the object whose mark is there, and the right
    // one orders the character to walk. Beside the ground, and without one, it does nothing, and neither does
    // a press that started before the ground was there.
    void Draw() override;

    // Where the ground is seen, or would be: the window, without the texts around it.
    [[nodiscard]] nexum::render::ClipRect SceneArea() const noexcept override { return m_area; }

    // The middle of the button that has the camera follow the character, in the last Draw, in pixels of the
    // target of the shell; nothing without a character. The tests click it there.
    [[nodiscard]] std::optional<nexum::core::Vec2> FollowButtonMiddle() const noexcept {
        return m_followButton;
    }

private:
    void DrawFollowButton();
    // What the marks do not show, and why the character does not walk.
    void DrawNotices(const nexum::gridrpg::HeightGrid& heights) const;
    // Takes what is left of the window, but for one line, as the place of the ground, and says what the
    // pointer did over it.
    [[nodiscard]] PointerUse TakePlace();
    void MoveCamera(const PointerUse& use);
    // The cells and the people over the ground, and the line under it.
    void DrawOver(const GroundPicture& picture, const ClickedPlace& pointed) const;
    // The attributes of the cells of the map, or null while nobody has them.
    [[nodiscard]] const nexum::gridrpg::AttributeGrid* Cells() const noexcept;

    const ground::GroundLoading* m_loading;
    const MapOpening* m_opening;
    GroundView* m_view;
    SessionMap* m_session;
    MapChoice m_choice;
    MapPeople m_people;
    MapPointer m_pointer;
    nexum::render::ClipRect m_area;
    std::optional<nexum::core::Vec2> m_followButton;
};

} // namespace mu::maptool
