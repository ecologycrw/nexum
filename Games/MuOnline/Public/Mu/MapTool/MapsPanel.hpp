#pragma once

// The panel Maps of the map tool (CA-13 of slice 8; the plan, "A ferramenta do mapa"), only in the
// development build: the maps of the list of the cache, each by the numbers of its folder and of its grid,
// and a click on one opens it, in place of the one before, for the panel Map to show. The panel draws with
// ImGui through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its command, which
// the clicks call, has nothing of ImGui. The texts of the panel are in Portuguese, as the menu of the shell;
// the reasons come in English from the engine.

#include <cstddef>
#include <optional>
#include <vector>

#include "Mu/MapTool/MapList.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"

namespace mu::maptool {

class MapsPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the left side of the default arrangement.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Maps", .title = "Mapas", .side = nexum::authoring::PanelSide::Left};

    // `list` and `opening` must outlive the panel.
    MapsPanel(const MapList& list, MapOpening& opening);

    // Draws, while the list is read, that it is read; without a map in the list, why, by the state of the
    // list and with its reason, and, with a cache open, that a new import brings the maps; and with maps, how
    // many there are and the line of each one, in the order of the list, such as "World31, grade 311", marked
    // for the map that was asked for last, open, being read or refused, about which the panel Map says the
    // rest. Only the lines in sight are drawn. A click on a line does what Choose does. A frame asks for no
    // memory once the panel drew as many lines before (INV-13).
    void Draw() override;

    // Opens the map at `place` of the list (MapOpening::Open): the one that is open, or being read, is not
    // read again, and one that was refused is. A place that the list does not have changes nothing.
    void Choose(std::size_t place);

    // How many lines of maps the last Draw drew: those in sight, and every line in a frame in which ImGui
    // writes what it shows to a log (ImGui::LogToClipboard).
    [[nodiscard]] std::size_t LinesDrawn() const noexcept { return m_lines.size(); }
    // The middle of the line of the map at `place` in the last frame that drew the panel, in pixels of the
    // target of the shell, where a click reaches it; nothing for a map whose line it did not draw. The tests
    // click the lines there.
    [[nodiscard]] std::optional<nexum::core::Vec2> LineMiddle(std::size_t place) const noexcept;

private:
    // A line that was drawn: the place of its map in the list, and its middle on the screen.
    struct DrawnLine {
        std::size_t place = 0;
        nexum::core::Vec2 middle;
    };

    void DrawList();
    void DrawLines();
    [[nodiscard]] bool IsAskedFor(assets::AttributeGridNumbers map) const noexcept;

    const MapList* m_list;
    MapOpening* m_opening;
    // The lines of the last frame, in their order.
    std::vector<DrawnLine> m_lines;
};

} // namespace mu::maptool
