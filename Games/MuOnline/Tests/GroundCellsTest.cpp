// What covers each cell of a map, by the rules of the MU (Mu/Ground/GroundCells.hpp), against the examples of
// the knowledge center (docs/specs/formatos/chao-do-mapa-map.md, sections 2 to 5, 7 and 9), and its places in
// the textures, once the kit made the parts of the ground. The parts themselves are proved in the kit, with
// other numbers (Kit/GridRpg/Tests/GroundPartsTest.cpp), and what the GPU draws of them, in the tests of the
// engine (Engine/Render/Tests/GroundDrawTest.cpp).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

#include "GroundOfTests.hpp"
#include "Mu/Ground/GroundCells.hpp"
#include "Mu/Ground/GroundNumbers.hpp"
#include "Mu/Ground/GroundVertices.hpp"
#include "Mu/World/MapAttributes.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/GridRpg/Grid/AttributeGrid.hpp"
#include "Nexum/GridRpg/Grid/GridCell.hpp"
#include "Nexum/GridRpg/Terrain/GroundParts.hpp"
#include "Nexum/Render/GroundStore.hpp"

namespace {

using ground_of_tests::kMapSize;
using ground_of_tests::LayersOfTests;
using ground_of_tests::MapOfTests;
using mu::ground::HasGround;
using mu::ground::kNoUpperTexture;
using mu::ground::SurfaceOf;
using mu::ground::SurfacesOf;
using mu::ground::TextureStepOf;
using mu::ground::VerticesOf;
using nexum::core::Vec2;
using nexum::gridrpg::AttributeGrid;
using nexum::gridrpg::CellSurface;
using nexum::gridrpg::GridCell;
using nexum::gridrpg::GridSize;
using nexum::gridrpg::GroundCorner;
using nexum::gridrpg::GroundPart;
using nexum::gridrpg::MakeGroundParts;
using nexum::render::GroundVertex;
using nexum::render::MovingTextures;

constexpr std::uint8_t kNone = kNoUpperTexture;

// The two layers of a cell and its four alphas, in the order of the examples: around it, from (x, y).
struct Numbers {
    std::uint8_t lower;
    std::uint8_t upper;
    std::array<std::uint8_t, 4> alphas;
};

// What covers a cell of a map that has nothing else.
[[nodiscard]] CellSurface SurfaceWith(GridCell cell, const Numbers& numbers) {
    LayersOfTests layers;
    layers.SetCell(cell, numbers.lower, numbers.upper, numbers.alphas);
    const std::optional<CellSurface> surface = SurfaceOf(layers.View(), cell);
    REQUIRE(surface.has_value());
    return *surface;
}

[[nodiscard]] CellSurface Base(std::uint8_t texture, bool moves = false) {
    return {
        .hasGround = true, .baseTexture = texture, .topTexture = {}, .baseMoves = moves, .topMoves = false};
}

[[nodiscard]] CellSurface Mixed(std::uint8_t base, std::uint8_t top, bool baseMoves = false,
                                bool topMoves = false) {
    return {.hasGround = true,
            .baseTexture = base,
            .topTexture = top,
            .baseMoves = baseMoves,
            .topMoves = topMoves};
}

// Attributes with nothing in any cell.
[[nodiscard]] std::vector<std::uint8_t> NoAttributes(GridSize size = kMapSize) {
    return std::vector<std::uint8_t>(size.CellCount());
}

[[nodiscard]] AttributeGrid AttributesOf(const std::vector<std::uint8_t>& values, GridSize size = kMapSize) {
    auto grid = AttributeGrid::FromValues(size.columns, size.rows, values);
    REQUIRE(grid.has_value());
    return *std::move(grid);
}

void CheckRefused(const mu::ground::GroundLayers& layers, const AttributeGrid& attributes,
                  std::string_view reason) {
    const auto surfaces = SurfacesOf(layers, attributes);
    REQUIRE_FALSE(surfaces.has_value());
    CHECK(surfaces.error().message == reason);
}

// The four corners of a cell in the parts that the kit makes of a level map, whose textures have the sizes of
// the ones of Lorencia (section 2).
[[nodiscard]] std::vector<GroundCorner> CornersOf(const LayersOfTests& layers, GridCell cell) {
    constexpr nexum::render::TextureSize kSmall{.width = 128, .height = 128};
    constexpr nexum::render::TextureSize kLarge{.width = 256, .height = 256};
    const std::array steps{TextureStepOf(kLarge), TextureStepOf(kSmall), TextureStepOf(kLarge),
                           TextureStepOf(kSmall)};
    const auto surfaces = SurfacesOf(layers.View(), AttributesOf(NoAttributes()));
    REQUIRE(surfaces.has_value());
    const auto parts =
        MakeGroundParts(MapOfTests(165.0F).Read(),
                        {.surfaces = *surfaces, .topAlphas = layers.View().blend, .textureSteps = steps});
    REQUIRE(parts.has_value());
    for (const GroundPart& part : *parts) {
        for (std::size_t first = 0; first < part.corners.size(); first += 4) {
            if (part.corners[first].column == cell.x && part.corners[first].row == cell.y) {
                const auto start = part.corners.begin() + static_cast<std::ptrdiff_t>(first);
                return {start, start + 4};
            }
        }
    }
    FAIL("the cell is in no part");
    return {};
}

} // namespace

TEST_CASE(
    "[0010-CA-16] the cells of the knowledge center have the textures that it gives, at the base and on "
    "top") {
    // Section 3, "Exemplos reais de Lorencia".
    CHECK(SurfaceWith({.x = 143, .y = 123}, {3, kNone, {0, 0, 0, 0}}) == Base(3));
    CHECK(SurfaceWith({.x = 166, .y = 127}, {3, 2, {178, 153, 153, 178}}) == Mixed(3, 2));
    CHECK(SurfaceWith({.x = 181, .y = 126}, {0, 2, {0, 0, 255, 255}}) == Mixed(0, 2));
    // One corner under 255: the lower texture is still the base, also when the two are the same.
    CHECK(SurfaceWith({.x = 150, .y = 115}, {0, 0, {255, 255, 229, 255}}) == Mixed(0, 0));
    CHECK(SurfaceWith({.x = 184, .y = 121}, {0, kNone, {0, 0, 0, 0}}) == Base(0));
    // The four at 255: only the upper one is left, at the base.
    CHECK(SurfaceWith({.x = 60, .y = 70}, {3, 7, {255, 255, 255, 255}}) == Base(7));
    // Something at a corner, but there is no upper texture; and an upper texture that covers nothing.
    CHECK(SurfaceWith({.x = 60, .y = 70}, {3, kNone, {90, 0, 255, 0}}) == Base(3));
    CHECK(SurfaceWith({.x = 60, .y = 70}, {3, 7, {0, 0, 0, 0}}) == Base(3));
}

TEST_CASE("[0010-CA-16] each of the four corners of a cell counts for its textures, and no other corner") {
    constexpr GridCell kCell{.x = 40, .y = 90};
    for (std::size_t corner = 0; corner < 4; ++corner) {
        CAPTURE(corner);
        Numbers numbers{.lower = 1, .upper = 8, .alphas = {0, 0, 0, 0}};
        numbers.alphas.at(corner) = 1;
        CHECK(SurfaceWith(kCell, numbers) == Mixed(1, 8));
        numbers.alphas = {255, 255, 255, 255};
        numbers.alphas.at(corner) = 254;
        CHECK(SurfaceWith(kCell, numbers) == Mixed(1, 8));
    }
    // The corners beside the cell say the opposite.
    for (const auto& [own, other, expected] : {std::tuple{std::uint8_t{0}, std::uint8_t{255}, Base(1)},
                                               {std::uint8_t{255}, std::uint8_t{0}, Base(8)}}) {
        LayersOfTests layers;
        for (std::int32_t y = kCell.y - 2; y <= kCell.y + 3; ++y) {
            for (std::int32_t x = kCell.x - 2; x <= kCell.x + 3; ++x) {
                layers.SetBlend({.x = x, .y = y}, other);
            }
        }
        layers.SetCell(kCell, 1, 8, {own, own, own, own});
        CHECK(SurfaceOf(layers.View(), kCell) == expected);
    }
}

TEST_CASE("[0010-CA-16] every cell of the synthetic map of the knowledge center is as its rule says, worked "
          "out again from the text") {
    // Section 11.1, with x and y in place of its loops, and section 3 as it is written, with the alphas from
    // 0 to 1.
    LayersOfTests layers;
    for (std::int32_t y = 0; y < kMapSize.rows; ++y) {
        for (std::int32_t x = 0; x < kMapSize.columns; ++x) {
            const int upper = (x + y) % 4 == 0 ? 255 : (x + (2 * y)) % 14;
            layers.SetTextures({.x = x, .y = y}, static_cast<std::uint8_t>(((x / 8) + (y / 16)) % 14),
                               static_cast<std::uint8_t>(upper));
            layers.SetBlend({.x = x, .y = y}, static_cast<std::uint8_t>((x * y) % 256));
        }
    }
    const auto alphaAt = [](std::int32_t x, std::int32_t y) { return ((x * y) % 256) / 255.0; };
    std::size_t mixed = 0;
    std::size_t different = 0;
    for (std::int32_t y = 0; y < 255; ++y) {
        for (std::int32_t x = 0; x < 255; ++x) {
            const std::array alphas{alphaAt(x, y), alphaAt(x + 1, y), alphaAt(x + 1, y + 1),
                                    alphaAt(x, y + 1)};
            const int layer1 = ((x / 8) + (y / 16)) % 14;
            const int layer2 = (x + y) % 4 == 0 ? 255 : (x + (2 * y)) % 14;
            int base = layer1;
            int over = 255;
            if (std::ranges::all_of(alphas, [](double alpha) { return alpha >= 1.0; })) {
                base = layer2;
            } else if (std::ranges::any_of(alphas, [](double alpha) { return alpha > 0.0; })) {
                over = layer2;
            }
            const std::optional<CellSurface> surface = SurfaceOf(layers.View(), {.x = x, .y = y});
            REQUIRE(surface.has_value());
            if (over != 255) {
                ++mixed;
            }
            if (surface->baseTexture != base || surface->topTexture.value_or(255) != over) {
                ++different;
            }
        }
    }
    CHECK(different == 0);
    CHECK(mixed > 10'000);
}

TEST_CASE("[0010-CA-16] the water moves only where the knowledge center says") {
    constexpr GridCell kCell{.x = 163, .y = 121};
    constexpr std::array<std::uint8_t, 4> kSome{0, 100, 255, 0};
    // Section 7: at the base, from the lower layer.
    CHECK(SurfaceWith(kCell, {5, kNone, {0, 0, 0, 0}}) == Base(5, true));
    CHECK(SurfaceWith(kCell, {5, kNone, kSome}) == Base(5, true));
    CHECK(SurfaceWith(kCell, {5, 3, kSome}) == Mixed(5, 3, true, false));
    // On top, only over water.
    CHECK(SurfaceWith(kCell, {5, 5, kSome}) == Mixed(5, 5, true, true));
    CHECK(SurfaceWith(kCell, {3, 5, kSome}) == Mixed(3, 5));
    // At the base, but from the upper layer: also over water, which is not seen.
    CHECK(SurfaceWith(kCell, {3, 5, {255, 255, 255, 255}}) == Base(5));
    CHECK(SurfaceWith(kCell, {5, 5, {255, 255, 255, 255}}) == Base(5));
    // Every other texture stands.
    for (std::uint8_t texture = 0; texture < mu::ground::kGroundTextureCount; ++texture) {
        CAPTURE(texture);
        CHECK(SurfaceWith(kCell, {texture, texture, kSome}).baseMoves == (texture == 5));
    }
}

TEST_CASE("[0010-CA-16] a cell takes 64 x 64 pixels of its texture, by its place in the whole map") {
    // Section 4, "Exemplo": the texture 3 has 128 x 128 pixels, and the texture 0, 256 x 256.
    LayersOfTests layers;
    layers.SetCell({.x = 143, .y = 123}, 3, kNone, {0, 0, 0, 0});
    const std::vector<GroundCorner> paving = CornersOf(layers, {.x = 143, .y = 123});
    CHECK(paving[0].baseUv == Vec2{71.5F, 61.5F});
    CHECK(paving[1].baseUv == Vec2{72.0F, 61.5F});
    CHECK(paving[2].baseUv == Vec2{72.0F, 62.0F});
    CHECK(paving[3].baseUv == Vec2{71.5F, 62.0F});
    const std::vector<GroundCorner> grass = CornersOf(layers, {.x = 184, .y = 121});
    CHECK(grass[0].baseUv == Vec2{46.0F, 30.25F});
    CHECK(grass[1].baseUv == Vec2{46.25F, 30.25F});
    CHECK(grass[2].baseUv == Vec2{46.25F, 30.5F});
    CHECK(grass[3].baseUv == Vec2{46.0F, 30.5F});

    // The table of the steps, an image that is not square and one that is missing.
    CHECK(TextureStepOf({.width = 64, .height = 64}) == Vec2{1.0F, 1.0F});
    CHECK(TextureStepOf({.width = 512, .height = 512}) == Vec2{0.125F, 0.125F});
    CHECK(TextureStepOf({.width = 256, .height = 64}) == Vec2{0.25F, 1.0F});
    CHECK(TextureStepOf({}) == Vec2{0.0F, 0.0F});
}

TEST_CASE("[0010-CA-16] the four alphas of a cell go to its corners, and mix by the part of the knowledge "
          "center at its middle") {
    LayersOfTests layers;
    layers.SetCell({.x = 166, .y = 127}, 3, 2, {178, 153, 153, 178});
    const std::vector<GroundCorner> corners = CornersOf(layers, {.x = 166, .y = 127});
    CHECK(corners[0].topAlpha == 178);
    CHECK(corners[1].topAlpha == 153);
    CHECK(corners[2].topAlpha == 153);
    CHECK(corners[3].topAlpha == 178);
    // The middle of the cell is on the diagonal, half way between the corners 0 and 2. Section 3 writes three
    // decimals.
    CHECK((corners[0].topAlpha + corners[2].topAlpha) / 2.0 / 255.0 ==
          doctest::Approx(0.649).epsilon(0.0005));
    // The vertices that the GPU gets say the same, in the same order.
    const std::vector<GroundVertex> vertices = VerticesOf(corners);
    REQUIRE(vertices.size() == 4);
    for (std::size_t number = 0; number < 4; ++number) {
        CAPTURE(number);
        const GroundCorner& corner = corners[number];
        CHECK(vertices[number] == GroundVertex{.position = corner.position,
                                               .baseUv = corner.baseUv,
                                               .topUv = corner.topUv,
                                               .lightColumn = corner.column,
                                               .lightRow = corner.row,
                                               .baseTexture = 3,
                                               .topTexture = 2,
                                               .topAlpha = corner.topAlpha,
                                               .moving = MovingTextures::None});
    }
    CHECK(vertices[1].baseUv != vertices[1].topUv);
    CHECK(vertices[2].lightColumn == 167);
    CHECK(vertices[2].lightRow == 128);
}

TEST_CASE("[0010-CA-16] the vertices say which textures of the cell move") {
    std::array<GroundCorner, 4> corners{};
    corners[1].baseMoves = true;
    corners[2].topMoves = true;
    corners[3].baseMoves = true;
    corners[3].topMoves = true;
    const std::vector<GroundVertex> vertices = VerticesOf(corners);
    REQUIRE(vertices.size() == 4);
    CHECK(vertices[0].moving == MovingTextures::None);
    CHECK(vertices[1].moving == MovingTextures::Base);
    CHECK(vertices[2].moving == MovingTextures::Top);
    CHECK(vertices[3].moving == MovingTextures::Both);
}

TEST_CASE(
    "[0010-CA-16] only the cells with the bit of the knowledge center have no ground, and neither do the "
    "last column and the last row") {
    // Section 9: the bit 0x08, alone or with others.
    CHECK_FALSE(HasGround(0x08));
    CHECK_FALSE(HasGround(0x08 | 0x01));
    CHECK_FALSE(HasGround(0xFF));
    CHECK(HasGround(0x00));
    CHECK(HasGround(static_cast<std::uint8_t>(~0x08U)));

    const LayersOfTests layers;
    std::vector<std::uint8_t> attributes = NoAttributes();
    attributes[kMapSize.PlaceOf({.x = 10, .y = 20})] = mu::world::kNoGround;
    attributes[kMapSize.PlaceOf({.x = 11, .y = 20})] = mu::world::kNoPassage | mu::world::kWater;
    const auto surfaces = SurfacesOf(layers.View(), AttributesOf(attributes));
    REQUIRE(surfaces.has_value());
    REQUIRE(surfaces->size() == kMapSize.CellCount());
    const auto hasGroundAt = [&](GridCell cell) { return (*surfaces)[kMapSize.PlaceOf(cell)].hasGround; };
    CHECK_FALSE(hasGroundAt({.x = 10, .y = 20}));
    CHECK(hasGroundAt({.x = 11, .y = 20}));
    CHECK(hasGroundAt({.x = 254, .y = 254}));
    CHECK_FALSE(hasGroundAt({.x = 255, .y = 100}));
    CHECK_FALSE(hasGroundAt({.x = 100, .y = 255}));
    // 255 x 255 cells are drawn, as in Lorencia, but for the one of the bit.
    CHECK(std::ranges::count_if(*surfaces, [](const CellSurface& surface) { return surface.hasGround; }) ==
          (255 * 255) - 1);

    // And the rule itself has no answer for the cells without their four corners, nor outside the map.
    for (const GridCell cell : {GridCell{.x = 255, .y = 0},
                                {.x = 0, .y = 255},
                                {.x = -1, .y = 4},
                                {.x = 4, .y = -1},
                                {.x = 256, .y = 4},
                                {.x = 2'147'483'647, .y = 2'147'483'647}}) {
        CAPTURE(cell.x);
        CHECK_FALSE(SurfaceOf(layers.View(), cell).has_value());
    }
}

TEST_CASE("[0010-CA-16] a ground of another size, or with a texture that the game does not have where it is "
          "drawn, is refused with the reason") {
    const LayersOfTests whole;
    const AttributeGrid attributes = AttributesOf(NoAttributes());
    CHECK(SurfacesOf(whole.View(), attributes).has_value());

    mu::ground::GroundLayers layers = whole.View();
    layers.lower = layers.lower.first(65'535);
    CheckRefused(layers, attributes,
                 "the lower layer of the ground has 65535 numbers, and a map of 256 x 256 needs 65536");
    layers = whole.View();
    layers.upper = layers.upper.first(10);
    CheckRefused(layers, attributes,
                 "the upper layer of the ground has 10 numbers, and a map of 256 x 256 needs 65536");
    layers = whole.View();
    layers.blend = {};
    CheckRefused(layers, attributes,
                 "the blend of the ground has 0 numbers, and a map of 256 x 256 needs 65536");
    // As many cells, in another shape.
    constexpr GridSize kOther{.columns = 512, .rows = 128};
    CheckRefused(whole.View(), AttributesOf(NoAttributes(kOther), kOther),
                 "the attributes are of a map of 512 x 128 cells, and the ground is of one of 256 x 256");

    // The last texture of the game is still one of them.
    constexpr GridCell kCell{.x = 7, .y = 9};
    LayersOfTests changed;
    changed.SetCell(kCell, 29, 29, {0, 0, 9, 0});
    CHECK(SurfacesOf(changed.View(), attributes).has_value());
    changed.SetCell(kCell, 30, kNone, {0, 0, 0, 0});
    CheckRefused(
        changed.View(), attributes,
        "the cell (7, 9) of the ground has the texture 30, and the game has only 30 of them, from 0");
    changed.SetCell(kCell, 0, 200, {0, 0, 9, 0});
    CheckRefused(
        changed.View(), attributes,
        "the cell (7, 9) of the ground has the texture 200, and the game has only 30 of them, from 0");
    // Only the upper texture is left, and there is none.
    changed.SetCell(kCell, 0, kNone, {255, 255, 255, 255});
    CheckRefused(
        changed.View(), attributes,
        "the cell (7, 9) of the ground has the texture 255, and the game has only 30 of them, from 0");

    // What is not seen is not looked at: under a whole upper texture, on top without covering anything, in a
    // cell without ground, and in the last column.
    changed.SetCell(kCell, 200, 3, {255, 255, 255, 255});
    CHECK(SurfacesOf(changed.View(), attributes).has_value());
    changed.SetCell(kCell, 3, 200, {0, 0, 0, 0});
    CHECK(SurfacesOf(changed.View(), attributes).has_value());
    changed.SetTextures({.x = 255, .y = 9}, 200, kNone);
    CHECK(SurfacesOf(changed.View(), attributes).has_value());
    changed.SetCell(kCell, 200, kNone, {0, 0, 0, 0});
    std::vector<std::uint8_t> hole = NoAttributes();
    hole[kMapSize.PlaceOf(kCell)] = mu::world::kNoGround;
    CHECK(SurfacesOf(changed.View(), AttributesOf(hole)).has_value());
}
