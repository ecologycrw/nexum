#include "Mu/MapTool/MapImage.hpp"

#include <array>
#include <cstddef>
#include <string>

#include "Mu/Assets/CacheNames.hpp"

#include "MapLog.hpp"

namespace mu::maptool {

namespace core = nexum::core;
namespace render = nexum::render;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::GridCell;

namespace {

// Every value of a cell.
constexpr std::size_t kCellValues = 256;

} // namespace

core::Image PaintCells(const AttributeGrid& grid, LayersOn layers) {
    // Worked out once for each value, and not for each of the cells, which may be 16 million.
    std::array<core::Rgba8, kCellValues> colors{};
    for (std::size_t value = 0; value < colors.size(); ++value) {
        colors[value] = ColorOfCell(static_cast<std::uint8_t>(value), layers);
    }
    core::Image image(grid.Columns(), grid.Rows());
    for (std::int32_t y = 0; y < grid.Rows(); ++y) {
        // The rows of an image go down from the top.
        const auto row = static_cast<std::uint32_t>(grid.Rows() - 1 - y);
        for (std::int32_t x = 0; x < grid.Columns(); ++x) {
            const std::optional<std::uint8_t> value = grid.At(GridCell{.x = x, .y = y});
            image.At(static_cast<std::uint32_t>(x), row) = value ? colors[*value] : kGroundColor;
        }
    }
    return image;
}

MapImage::MapImage(render::TextureStore& textures, nexum::debug::Logger& log)
    : m_textures(&textures), m_log(&log) {}

MapImage::~MapImage() {
    Forget();
}

void MapImage::Follow(const AskedMap& asked, LayersOn layers) {
    if (asked.state != AskedMapState::Open || !asked.grid) {
        Forget();
        return;
    }
    if (asked.opening == m_opening && layers == m_layers) {
        return;
    }
    Forget();
    m_opening = asked.opening;
    m_layers = layers;
    const auto sent = m_textures->Upload(PaintCells(*asked.grid, layers), render::TextureSampling::Sharp);
    if (!sent) {
        m_refusal = sent.error().message;
        m_log->Warning(kMapCategory,
                       "the image of the map " +
                           assets::AttributeGridCacheName(asked.numbers.folder, asked.numbers.grid) +
                           " did not go to the GPU: " + m_refusal);
        return;
    }
    m_texture = *sent;
}

void MapImage::Forget() noexcept {
    if (m_texture) {
        m_textures->Release(*m_texture);
    }
    m_texture.reset();
    m_refusal.clear();
    m_opening = 0;
}

} // namespace mu::maptool
