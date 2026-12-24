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
    for (const AttributeLayer& layer : kAttributeLayers) {
        if ((value & layers.attributes & layer.bit) != 0) {
            return layer.color;
        }
    }
    return kGroundColor;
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
        line.Append("chão");
    }
}

} // namespace mu::maptool
