#pragma once

// The image of a map in the map tool (the plan of slice 8, "A ferramenta do mapa"), only in the development
// build and with nothing of ImGui: one pixel for each cell, in the colors of the layers that are on
// (MapLayers.hpp), as the map is seen: X to the right and Y up. It goes to the GPU as a sharp texture, so the
// edges of the cells stay sharp at any zoom, and only when the map or the layers change.

#include <cstdint>
#include <optional>
#include <string>

#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/MapTool/MapOpening.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Debug/Logger.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/Render/TextureStore.hpp"

namespace mu::maptool {

// The image of the cells of a grid: the cell (x, y) is the pixel in the column x, counted from the left, and
// in the row y, counted from the bottom.
[[nodiscard]] nexum::core::Image PaintCells(const nexum::gridrpg::AttributeGrid& grid, LayersOn layers);

class MapImage {
public:
    // `textures` and `log` must outlive the image.
    MapImage(nexum::render::TextureStore& textures, nexum::debug::Logger& log);
    MapImage(const MapImage&) = delete;
    MapImage& operator=(const MapImage&) = delete;
    MapImage(MapImage&&) = delete;
    MapImage& operator=(MapImage&&) = delete;
    // Gives the texture back to the store.
    ~MapImage();

    // Makes the image the one of the map that was asked for last (MapOpening::Asked), with these layers. With
    // the same opening and the same layers, it does nothing. With others, the texture of before goes back to
    // the store at once, and the new one, when the map is open, goes to the GPU. A store that refuses it
    // leaves the map without an image, with the reason in Refusal and in the log, and is asked again only
    // when the map or the layers change.
    void Follow(const AskedMap& asked, LayersOn layers);

    // The texture of the image; nothing without a map that is open, and when the store refused it.
    [[nodiscard]] std::optional<nexum::render::TextureHandle> Texture() const noexcept { return m_texture; }
    // Why the store refused the image; empty when it did not.
    [[nodiscard]] const std::string& Refusal() const noexcept { return m_refusal; }

private:
    void Forget() noexcept;

    nexum::render::TextureStore* m_textures;
    nexum::debug::Logger* m_log;
    std::optional<nexum::render::TextureHandle> m_texture;
    std::string m_refusal;
    // The opening (AskedMap::opening) and the layers that the image, or the refusal, is of; 0 for no map.
    std::uint64_t m_opening = 0;
    LayersOn m_layers;
};

} // namespace mu::maptool
