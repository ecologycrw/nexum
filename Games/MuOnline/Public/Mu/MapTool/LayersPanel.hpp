#pragma once

// The panel Layers of the map tool (CA-13 of slice 8; the plan, "A ferramenta do mapa"), only in the
// development build: the color, the name and how many cells of the open map each layer has, and a key that
// turns the layer on and off in the view that the panel Map shows (MapView::SetLayers). The colors, the names
// and the counts are the ones of MapLayers.hpp, the same that paint the map. The panel draws with ImGui
// through the single header of the shell (Nexum/Authoring/Gui.hpp, ADR 0049), and its texts are in
// Portuguese, as the menu of the shell.

#include <array>
#include <cstddef>
#include <optional>

#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"

namespace mu::maptool {

class LayersPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the lower left side of the default arrangement, under the panel Maps.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Layers", .title = "Camadas", .side = nexum::authoring::PanelSide::LowerLeft};

    // The lines of the panel: one for each layer of kAttributeLayers, in the same order, which is the one of
    // the colors, then the ground and then the cells where only the client walks.
    static constexpr std::size_t kGroundLine = kAttributeLayers.size();
    static constexpr std::size_t kOnlyClientWalksLine = kGroundLine + 1;
    static constexpr std::size_t kLineCount = kOnlyClientWalksLine + 1;

    // `opening` and `view` must outlive the panel.
    LayersPanel(const MapOpening& opening, MapView& view);

    // Draws how many cells the open map has; the lines, each with its color, its key, marked while the layer
    // is on, its name and its count (AskedMap::counts); and why the counts together may be more than the
    // cells. Without a map that is open there are no counts, and the panel says so, but the keys work. A
    // click on a key changes only its layer, for this map and for the next ones. A frame asks for no memory
    // (INV-13).
    void Draw() override;

    // Where a line has its color and its key, by their middles, in pixels of the target of the shell.
    struct LineMiddles {
        nexum::core::Vec2 color;
        nexum::core::Vec2 key;
    };
    // The middles of a line in the last frame that drew the panel; nothing for a line that it did not draw.
    // The tests look at the color and click the key there.
    [[nodiscard]] std::optional<LineMiddles> Middles(std::size_t line) const noexcept;

private:
    // The lines, in the table that BeginTable started. Without `counts`, no line has its count.
    void DrawLines(const LayerCounts* counts);
    // One line, with the key marked when `on`, which a click on the key changes.
    void DrawLine(std::size_t line, const char* name, nexum::core::Rgba8 color, bool& on,
                  const std::size_t* count);

    const MapOpening* m_opening;
    MapView* m_view;
    std::array<std::optional<LineMiddles>, kLineCount> m_middles{};
};

} // namespace mu::maptool
