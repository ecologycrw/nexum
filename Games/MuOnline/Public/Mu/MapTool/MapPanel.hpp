#pragma once

// The panel Map of the map tool (CA-12 of slice 8; the plan, "A ferramenta do mapa"), only in the development
// build: the map that is open, seen from above, with X to the right and Y up. The wheel goes nearer and
// farther around the pointer, a drag with the left button moves the map, and the line under it says which
// cell is under the pointer. The panel draws with ImGui through the single header of the shell
// (Nexum/Authoring/Gui.hpp, ADR 0049); what it shows of the map and the conversion between the cells and the
// screen are in MapView.hpp, and the colors in MapLayers.hpp, both with nothing of ImGui. The texts of the
// panel are in Portuguese, as the menu of the shell; the reasons come in English from the engine.

#include "Mu/MapTool/MapImage.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Mu/MapTool/MapView.hpp"
#include "Nexum/Authoring/Panel.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace mu::maptool {

class MapPanel final : public nexum::authoring::Panel {
public:
    // The panel in the shell: its fixed name, which keeps it in the arrangement, its line in the Tools menu,
    // and the center of the default arrangement.
    static constexpr nexum::authoring::PanelEntry kEntry{
        .name = "Map", .title = "Mapa", .side = nexum::authoring::PanelSide::Center};

    // `opening`, `view`, `textures`, the store that the shell draws with, and `log` must outlive the panel.
    MapPanel(const MapOpening& opening, MapView& view, nexum::render::TextureStore& textures,
             nexum::debug::Logger& log);

    // Follows the map that was asked for last (MapView::Follow and MapImage::Follow), then draws it, with the
    // lines between the cells from MapView::kPixelsPerCellOfLines on, and, under it, the cell under the
    // pointer, with its place, its value and the names of all its attributes, or how many cells the map has.
    // Without a map that is open, or without its image, it says why, and nothing of the map before is there.
    // A panel too small for a pixel of the map draws nothing. A frame in which neither the map nor the layers
    // changed asks for no memory (INV-13).
    void Draw() override;

private:
    void DrawWithoutMap(const AskedMap& asked) const;
    void DrawMap(const nexum::gridrpg::AttributeGrid& grid, nexum::render::TextureHandle texture);

    const MapOpening* m_opening;
    MapView* m_view;
    MapImage m_image;
};

} // namespace mu::maptool
