// How the map tool shows the attributes of a cell (CA-12 of slice 8): the color of each one, the order of the
// colors in a cell with more than one, which is the one of the plan ("A ferramenta do mapa"), the layers that
// are off, and the names in Portuguese.
#include <doctest/doctest.h>

#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>
#include <vector>

#include "Mu/MapTool/MapLayers.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Debug/LogLine.hpp"

namespace {

using mu::maptool::ColorOfCell;
using mu::maptool::kGroundColor;
using mu::maptool::LayersOn;
using nexum::core::Rgba8;

constexpr LayersOn kEveryLayer{};

[[nodiscard]] std::string NamesOf(std::uint8_t value) {
    nexum::debug::LogLine line;
    mu::maptool::AppendAttributeNames(line, value);
    CHECK_FALSE(line.Cut());
    return std::string(line.View());
}

[[nodiscard]] int Difference(Rgba8 one, Rgba8 other) {
    return std::abs(int{one.r} - int{other.r}) + std::abs(int{one.g} - int{other.g}) +
           std::abs(int{one.b} - int{other.b});
}

} // namespace

TEST_CASE("[0008-CA-12] a cell with more than one attribute has the color of the first one in the order of "
          "the plan: no ground, no passage, water, special height, action and safe zone") {
    // Written here from the plan, by the values of the knowledge center.
    const std::vector<std::uint8_t> order{0x08, 0x04, 0x10, 0x40, 0x20, 0x01};
    std::uint8_t later = 0;
    for (auto bit = order.rbegin(); bit != order.rend(); ++bit) {
        CAPTURE(int{*bit});
        const Rgba8 color = ColorOfCell(*bit, kEveryLayer);
        CHECK(color != kGroundColor);
        // With every attribute that comes after it, alone and together, the color is still its own.
        for (int others = 0; others < 256; ++others) {
            if ((others & later) == others) {
                CHECK(ColorOfCell(static_cast<std::uint8_t>(*bit | others), kEveryLayer) == color);
            }
        }
        later = static_cast<std::uint8_t>(later | *bit);
    }
    // The mark of a character and the high camera have no color.
    for (const int value : {0x00, 0x02, 0x80, 0x82}) {
        CAPTURE(value);
        CHECK(ColorOfCell(static_cast<std::uint8_t>(value), kEveryLayer) == kGroundColor);
    }
    CHECK(ColorOfCell(0x83, kEveryLayer) == ColorOfCell(0x01, kEveryLayer));
}

TEST_CASE("[0008-CA-12] a layer that is off gives its cells to the next one, or to the ground") {
    // No passage and safe zone: 5.
    const Rgba8 noPassage = ColorOfCell(mu::world::kNoPassage, kEveryLayer);
    const Rgba8 safeZone = ColorOfCell(mu::world::kSafeZone, kEveryLayer);
    CHECK(ColorOfCell(5, kEveryLayer) == noPassage);
    constexpr auto kWithoutNoPassage = static_cast<std::uint8_t>(0xFF & ~mu::world::kNoPassage);
    CHECK(ColorOfCell(5, LayersOn{.attributes = kWithoutNoPassage}) == safeZone);
    CHECK(ColorOfCell(5, LayersOn{.attributes = mu::world::kWater}) == kGroundColor);
    CHECK(ColorOfCell(5, LayersOn{.attributes = 0}) == kGroundColor);
}

TEST_CASE("[0008-CA-12] no two colors of the map look alike, and all of them hide what is under them") {
    std::vector<Rgba8> colors{kGroundColor};
    for (const mu::maptool::AttributeLayer& layer : mu::maptool::kAttributeLayers) {
        colors.push_back(layer.color);
    }
    for (std::size_t one = 0; one < colors.size(); ++one) {
        CHECK(colors[one].a == 255);
        for (std::size_t other = one + 1; other < colors.size(); ++other) {
            CAPTURE(one);
            CAPTURE(other);
            CHECK(Difference(colors[one], colors[other]) >= 100);
        }
    }
}

TEST_CASE("[0008-CA-12] the names of every attribute of a cell, in full, the one of its color first") {
    CHECK(NamesOf(0x00) == "chão");
    CHECK(NamesOf(0x01) == "zona segura");
    CHECK(NamesOf(0x02) == "marca de personagem");
    CHECK(NamesOf(0x04) == "sem passagem");
    CHECK(NamesOf(0x08) == "sem chão");
    CHECK(NamesOf(0x10) == "água");
    CHECK(NamesOf(0x20) == "ação");
    CHECK(NamesOf(0x40) == "altura especial");
    CHECK(NamesOf(0x80) == "câmera alta");
    CHECK(NamesOf(0x05) == "sem passagem, zona segura");
    CHECK(NamesOf(0x44) == "sem passagem, altura especial");
    CHECK(NamesOf(0xFF) == "sem chão, sem passagem, água, altura especial, ação, zona segura, marca de "
                           "personagem, câmera alta");
}
