// How the map tool shows the attributes of a cell (CA-12 of slice 8): the color of each one, the order of the
// colors in a cell with more than one, which is the one of the plan ("A ferramenta do mapa"), the layers that
// are off, and the names in Portuguese; and, for CA-13, the layer of the cells where only the client walks,
// over all the others, the ground that is off, and how many cells each layer has; and, for CA-14, the colors
// of the marks of the objects, which are none of those of the map.
#include <doctest/doctest.h>

#include <array>
#include <cstddef>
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
    std::vector<Rgba8> colors{kGroundColor, mu::maptool::kOnlyClientWalksColor};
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

TEST_CASE(
    "[0008-CA-14] no color of a mark looks like that of another kind of mark, nor like one of the map") {
    const std::array<Rgba8, 3> marks{mu::maptool::kHeroMarkColor, mu::maptool::kOtherPlayerMarkColor,
                                     mu::maptool::kNpcOrMonsterMarkColor};
    std::vector<Rgba8> others{kGroundColor, mu::maptool::kOnlyClientWalksColor};
    for (const mu::maptool::AttributeLayer& layer : mu::maptool::kAttributeLayers) {
        others.push_back(layer.color);
    }
    for (std::size_t mark = 0; mark < marks.size(); ++mark) {
        CAPTURE(mark);
        CHECK(marks[mark].a == 255);
        for (std::size_t other = 0; other < others.size(); ++other) {
            CAPTURE(other);
            CHECK(Difference(marks[mark], others[other]) >= 100);
        }
        others.push_back(marks[mark]);
    }
    // The ring and the edge are as far from each other as two colors may be.
    CHECK(Difference(mu::maptool::kMarkRingColor, mu::maptool::kMarkEdgeColor) == 3 * 255);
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

TEST_CASE("[0008-CA-13] the layer of the cells where only the client walks is off at first, and paints over "
          "every other color") {
    constexpr LayersOn kWithOnlyClient{.onlyClientWalks = true};
    constexpr LayersOn kNothingElse{.attributes = 0, .ground = false, .onlyClientWalks = true};
    int painted = 0;
    for (int number = 0; number < 256; ++number) {
        CAPTURE(number);
        const auto value = static_cast<std::uint8_t>(number);
        // By the description of the knowledge center: the client looks only at 0x04, 0x08 and 0x10 of the
        // bits over the safe zone, and the server lets only 0 and 1 through.
        const bool onlyClient = (number & 0x1C) == 0 && number > 1;
        painted += onlyClient ? 1 : 0;
        CHECK(ColorOfCell(value, kEveryLayer) != mu::maptool::kOnlyClientWalksColor);
        CHECK(ColorOfCell(value, kWithOnlyClient) ==
              (onlyClient ? mu::maptool::kOnlyClientWalksColor : ColorOfCell(value, kEveryLayer)));
        CHECK(ColorOfCell(value, kNothingElse) ==
              (onlyClient ? mu::maptool::kOnlyClientWalksColor : mu::maptool::kNoColor));
    }
    CHECK(painted == 30);
}

TEST_CASE("[0008-CA-13] with the ground off, a cell without a layer that is on has no color at all") {
    CHECK(mu::maptool::kNoColor.a == 0);
    constexpr LayersOn kNoGround{.ground = false};
    CHECK(ColorOfCell(0x00, kNoGround) == mu::maptool::kNoColor);
    CHECK(ColorOfCell(0x82, kNoGround) == mu::maptool::kNoColor);
    CHECK(ColorOfCell(0x01, kNoGround) == ColorOfCell(0x01, kEveryLayer));
    CHECK(ColorOfCell(0x01, LayersOn{.attributes = 0, .ground = false}) == mu::maptool::kNoColor);
}

TEST_CASE("[0008-CA-13] a cell is counted in the layer of each of its attributes, and only a cell with none "
          "of them is ground") {
    CHECK(mu::maptool::CountLayers({}) == mu::maptool::LayerCounts{});

    // Each count is written here by hand, in the order of the plan: no ground, no passage, water, special
    // height, action and safe zone.
    // No passage and safe zone (5) twice, the mark of a character, nothing, and every attribute.
    const std::vector<std::uint8_t> cells{0x05, 0x05, 0x02, 0x00, 0xFF};
    CHECK(mu::maptool::CountLayers(cells) ==
          mu::maptool::LayerCounts{
              .cells = 5, .attributes = {1, 3, 1, 1, 1, 3}, .ground = 2, .onlyClientWalks = 1});

    // Every value once: each bit is in half of them; 0x00, 0x02, 0x80 and 0x82 have none with a color.
    std::vector<std::uint8_t> every(mu::maptool::kCellValues);
    for (std::size_t value = 0; value < every.size(); ++value) {
        every[value] = static_cast<std::uint8_t>(value);
    }
    CHECK(
        mu::maptool::CountLayers(every) ==
        mu::maptool::LayerCounts{
            .cells = 256, .attributes = {128, 128, 128, 128, 128, 128}, .ground = 4, .onlyClientWalks = 30});
}
