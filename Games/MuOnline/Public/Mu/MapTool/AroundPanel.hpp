#pragma once

// The panel "Em volta" of the map tool (CA-14 of slice 8; the plan, "A ferramenta do mapa"), only in the
// development build: the state of the session, the character, and the objects that the view of the world has
// around it, each with its mark, its name, its cell and how far it is. A click on one chooses it and puts it
// in the middle of the map. The panel only reads the session (INV-04). It draws with ImGui through the single
// header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its command, which the clicks call, has
// nothing of ImGui. The texts of the panel are in Portuguese, as the menu of the shell; the reasons come in
// English from the engine.

#include <cstddef>
#include <optional>
#include <string_view>
#include <vector>

#include "Mu/Characters/CharactersData.hpp"
#include "Mu/MapTool/MapChoice.hpp"
#include "Mu/MapTool/ObjectMarks.hpp"
#include "Mu/MapTool/SessionMap.hpp"
#include "Mu/Online/ServerAdapter.hpp"
#include "Mu/World/WorldEvent.hpp"
#include "Mu/World/WorldView.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::maptool {

// How far two cells are: the steps of the shortest walk between them with nothing in the way, in which a step
// along both axes counts as one. It is a choice of the Nexum for this panel, and not a rule of the server.
[[nodiscard]] int StepsBetween(nexum::gridrpg::GridCell one, nexum::gridrpg::GridCell other) noexcept;

class AroundPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the lower right side of the default arrangement, under the Inspector.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Around", .title = "Em volta", .side = nexum::authoring::PanelSide::LowerRight};

    // `server` is the one of the session, whose state the panel shows, or null without a session. `choice` is
    // the one of the shell of the panel. `characters` is the data of the characters and of the monsters,
    // which has the names of the monsters, or why there are none. All of them must outlive the panel.
    AroundPanel(const online::ServerAdapter* server, SessionMap& session, const MapChoice& choice,
                const nexum::core::Result<characters::CharactersData>& characters);

    // Draws the state of the session, with the reason of one that failed; the character, with its name, its
    // cell and, while it walks, where it goes (ObjectPlace::goal), and the key that makes the map follow it;
    // and, under how many there are, a line for each other object: its mark, its name (ObjectNames.hpp), its
    // cell and how far it is from the character, in steps (StepsBetween). A cell is the one where the object
    // is now (ObjectPlace::cell), which changes at each step of whoever walks. The players come first, and
    // then the NPCs and the monsters, each in the order of their ids, so a line does not move when an object
    // walks. The line of the object that is chosen is marked. Only the lines in sight are drawn. A click on a
    // line does what Choose does. A frame asks for no memory once the panel drew as many objects before
    // (INV-13).
    void Draw() override;

    // Chooses an object and puts it in the middle of the map (SessionMap::ShowObject). One that is not in
    // view changes nothing, except the character of the session, which only goes to the middle.
    void Choose(world::ObjectId id);

    // How many lines of objects the last Draw drew, without the one of the character: those in sight, and
    // every line in a frame in which ImGui writes what it shows to a log (ImGui::LogToClipboard).
    [[nodiscard]] std::size_t LinesDrawn() const noexcept { return m_lines.size(); }
    // The middle of the line of an object, or of the character, in the last frame that drew the panel, in
    // pixels of the target of the shell, where a click reaches it; nothing for one whose line it did not
    // draw. The tests click the lines there.
    [[nodiscard]] std::optional<nexum::core::Vec2> LineMiddle(world::ObjectId id) const noexcept;
    // The same for the key that makes the map follow the character.
    [[nodiscard]] std::optional<nexum::core::Vec2> FollowKeyMiddle() const noexcept { return m_followKey; }

private:
    // A line that was drawn: its object, and its middle on the screen.
    struct DrawnLine {
        world::ObjectId id;
        nexum::core::Vec2 middle;
    };

    void DrawSession() const;
    void DrawHero(const world::Hero& hero);
    // Takes the objects of the list, in its order.
    void ListObjects();
    void DrawObjects();
    void DrawObject(const world::WorldObject& object);
    // The line that takes the click, marked when its object is chosen, with the mark and the text over it.
    // Gives its middle.
    nexum::core::Vec2 DrawLine(world::ObjectId id, MarkKind kind, std::string_view text);

    const online::ServerAdapter* m_server;
    SessionMap* m_session;
    MapChoice m_choice;
    const nexum::core::Result<characters::CharactersData>* m_characters;
    // The objects of the list in the frame that is drawn; they point into the view of the world.
    std::vector<const world::WorldObject*> m_objects;
    // What the last frame drew.
    std::vector<DrawnLine> m_lines;
    std::optional<DrawnLine> m_heroLine;
    std::optional<nexum::core::Vec2> m_followKey;
};

} // namespace mu::maptool
