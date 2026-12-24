#include "Mu/MapTool/MapLayers.hpp"

namespace mu::maptool {

namespace {

// Adds the name of an attribute, after a comma when it is not the first one.
void AppendName(nexum::debug::LogLine& line, const char* name, bool& first) noexcept {
    line.Append(first ? "" : ", ").Append(name);
    first = false;
}

} // namespace

nexum::core::Rgba8 ColorOfCell(std::uint8_t value, LayersOn layers) noexcept {
    if (layers.onlyClientWalks && world::OnlyClientWalks(value)) {
        return kOnlyClientWalksColor;
    }
    for (const AttributeLayer& layer : kAttributeLayers) {
        if ((value & layers.attributes & layer.bit) != 0) {
            return layer.color;
        }
    }
    return layers.ground ? kGroundColor : kNoColor;
}

LayerCounts CountLayers(std::span<const std::uint8_t> cells) noexcept {
    // The cells are looked at once, and the layers only at the values.
    std::array<std::size_t, kCellValues> cellsOfValue{};
    for (const std::uint8_t value : cells) {
        ++cellsOfValue[value];
    }
    LayerCounts counts{.cells = cells.size()};
    for (std::size_t value = 0; value < cellsOfValue.size(); ++value) {
        bool isGround = true;
        for (std::size_t layer = 0; layer < kAttributeLayers.size(); ++layer) {
            if ((value & kAttributeLayers[layer].bit) != 0) {
                counts.attributes[layer] += cellsOfValue[value];
                isGround = false;
            }
        }
        if (isGround) {
            counts.ground += cellsOfValue[value];
        }
        if (world::OnlyClientWalks(static_cast<std::uint8_t>(value))) {
            counts.onlyClientWalks += cellsOfValue[value];
        }
    }
    return counts;
}

void AppendAttributeNames(nexum::debug::LogLine& line, std::uint8_t value) noexcept {
    bool first = true;
    for (const AttributeLayer& layer : kAttributeLayers) {
        if ((value & layer.bit) != 0) {
            AppendName(line, layer.name, first);
        }
    }
    if ((value & world::kCharacterMark) != 0) {
        AppendName(line, "marca de personagem", first);
    }
    if ((value & world::kHighCamera) != 0) {
        AppendName(line, "câmera alta", first);
    }
    if (first) {
        line.Append(kGroundName);
    }
}

} // namespace mu::maptool
