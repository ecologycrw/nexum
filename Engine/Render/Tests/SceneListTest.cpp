#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <tuple>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Mat4;
using nexum::core::Orthographic;
using nexum::core::Rgba8;
using nexum::core::Vec3;
using nexum::render::Blending;
using nexum::render::GroundDraw;
using nexum::render::GroundLightHandle;
using nexum::render::GroundMeshHandle;
using nexum::render::GroundTexturesHandle;
using nexum::render::MeshDraw;
using nexum::render::MeshHandle;
using nexum::render::MeshLight;
using nexum::render::MeshMaterial;
using nexum::render::PaletteBone;
using nexum::render::SceneLight;
using nexum::render::SceneList;
using nexum::render::TextureHandle;

namespace {

MeshDraw DrawNumber(std::uint32_t index) {
    return MeshDraw{.mesh = MeshHandle{.index = index, .generation = 1},
                    .texture = TextureHandle{.index = index + 100, .generation = 2},
                    .firstBone = index * 3,
                    .light = MeshLight{.color = Vec3{0.5F, 0.25F, static_cast<float>(index)},
                                       .alpha = 0.75F,
                                       .usesDirection = index % 2 == 0},
                    .material = MeshMaterial{.blending = static_cast<Blending>(index % 3),
                                             .twoSided = index % 2 == 1,
                                             .writesDepth = index % 5 != 0,
                                             .cut = static_cast<float>(index) / 1000.0F}};
}

// --- The order of drawing --------------------------------------------------------------------------------

constexpr MeshMaterial kOpaque{};
constexpr MeshMaterial kCutAndBlend{
    .blending = Blending::Alpha, .twoSided = true, .writesDepth = true, .cut = 0.25F};
constexpr MeshMaterial kGlow{.blending = Blending::Add, .twoSided = true, .writesDepth = false, .cut = -1.0F};

MeshDraw Textured(std::uint32_t texture, const MeshMaterial& material) {
    return MeshDraw{.mesh = MeshHandle{.index = 1, .generation = 1},
                    .texture = TextureHandle{.index = texture, .generation = 1},
                    .firstBone = 0,
                    .light = MeshLight{},
                    .material = material};
}

SceneList ListOf(std::span<const MeshDraw> draws) {
    SceneList list;
    for (const MeshDraw& draw : draws) {
        REQUIRE(list.Add(draw).has_value());
    }
    return list;
}

std::vector<std::uint16_t> OrderOf(const SceneList& list) {
    SceneList::DrawOrder order{};
    const std::span<const std::uint16_t> places = list.DrawingOrder(order);
    return {places.begin(), places.end()};
}

bool Blends(const MeshDraw& draw) {
    return draw.material.blending != Blending::None;
}

// What must be together among the meshes that do not blend: the sides, the depth and the texture.
auto GroupOf(const MeshDraw& draw) {
    return std::tuple{draw.material.twoSided, draw.material.writesDepth, draw.texture};
}

// Checks the rule of the order on any list: every place once; first the meshes that do not blend, each group
// in one piece and in the order of addition; then those that blend, in the order of addition.
void CheckOrder(std::span<const MeshDraw> draws, std::span<const std::uint16_t> order) {
    REQUIRE(order.size() == draws.size());
    std::vector<std::uint16_t> sorted(order.begin(), order.end());
    std::ranges::sort(sorted);
    for (std::size_t place = 0; place < sorted.size(); ++place) {
        REQUIRE(sorted[place] == place);
    }

    const auto opaque = static_cast<std::size_t>(
        std::ranges::count_if(draws, [](const MeshDraw& draw) { return !Blends(draw); }));
    for (std::size_t position = 0; position < order.size(); ++position) {
        CAPTURE(position);
        CHECK(Blends(draws[order[position]]) == (position >= opaque));
    }
    // Those that blend, as they were added.
    CHECK(std::ranges::is_sorted(order.subspan(opaque)));
    // Each group of the others: in one piece, and as its meshes were added.
    for (std::size_t position = 1; position < opaque; ++position) {
        CAPTURE(position);
        const MeshDraw& previous = draws[order[position - 1]];
        const MeshDraw& current = draws[order[position]];
        if (GroupOf(previous) == GroupOf(current)) {
            CHECK(order[position - 1] < order[position]);
            continue;
        }
        const auto groupSeenBefore = std::ranges::any_of(order.first(position - 1), [&](std::uint16_t place) {
            return GroupOf(draws[place]) == GroupOf(current);
        });
        CHECK_FALSE(groupSeenBefore);
    }
}

// A bone whose twelve values all say its number.
PaletteBone BoneNumber(std::size_t number) {
    PaletteBone bone;
    bone.rows.fill(static_cast<float>(number));
    return bone;
}

std::vector<PaletteBone> Bones(std::size_t first, std::size_t count) {
    std::vector<PaletteBone> bones;
    for (std::size_t number = first; number < first + count; ++number) {
        bones.push_back(BoneNumber(number));
    }
    return bones;
}

constexpr SceneLight kLight{
    .direction = Vec3{1.0F, 2.0F, 3.0F}, .scale = 0.5F, .offset = 0.25F, .minimum = 0.125F};

} // namespace

TEST_CASE(
    "a new scene list has its clear color, the identity camera, no meshes, no bones and a factor of 1") {
    const SceneList black;
    CHECK(black.ClearColor() == Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
    CHECK(black.ViewProjection() == Mat4{1.0F});
    CHECK(black.Draws().empty());
    CHECK(black.Bones().empty());
    // Whatever the normal, scale × (N · direction) + offset is 1, above the minimum.
    CHECK(black.Light() ==
          SceneLight{.direction = Vec3{0.0F, 0.0F, 0.0F}, .scale = 0.0F, .offset = 1.0F, .minimum = 0.0F});

    const SceneList blue(Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
    CHECK(blue.ClearColor() == Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
}

TEST_CASE("a mesh of a scene list takes its bones from the first, its texels as they are and is opaque by "
          "default") {
    const MeshDraw draw{};
    CHECK(draw.firstBone == 0);
    CHECK(draw.light == MeshLight{.color = Vec3{1.0F, 1.0F, 1.0F}, .alpha = 1.0F, .usesDirection = false});
    CHECK(draw.material ==
          MeshMaterial{.blending = Blending::None, .twoSided = false, .writesDepth = true, .cut = -1.0F});
}

TEST_CASE("[0004-CA-13] the meshes that do not blend go first and those that blend keep their order: the "
          "example of the plan") {
    // The glow A, the opaque B, the cut and blended C and the opaque D, with the texture of B: B and D
    // together first, then A and C, in that order.
    const std::array draws{Textured(7, kGlow), Textured(3, kOpaque), Textured(5, kCutAndBlend),
                           Textured(3, kOpaque)};
    const SceneList list = ListOf(draws);
    CHECK(OrderOf(list) == std::vector<std::uint16_t>{1, 3, 0, 2});
    CheckOrder(draws, OrderOf(list));
}

TEST_CASE("[0004-CA-13] the meshes that do not blend are grouped by how they are drawn and by texture") {
    // Opaque meshes of two textures, one with both sides, one without its depth and one with a cut, which
    // does not change its group, between meshes that blend with the same textures.
    MeshMaterial noDepth = kOpaque;
    noDepth.writesDepth = false;
    MeshMaterial bothSides = kOpaque;
    bothSides.twoSided = true;
    MeshMaterial cut = kOpaque;
    cut.cut = 0.5F;
    const std::array draws{Textured(5, kOpaque),      Textured(1, kGlow),   Textured(3, kOpaque),
                           Textured(5, kCutAndBlend), Textured(5, kOpaque), Textured(3, bothSides),
                           Textured(1, kGlow),        Textured(3, kOpaque), Textured(3, noDepth),
                           Textured(5, cut),          Textured(5, kGlow)};
    const SceneList list = ListOf(draws);
    const std::vector<std::uint16_t> order = OrderOf(list);
    CheckOrder(draws, order);
    // The meshes that blend come last, as they were added.
    CHECK(std::vector(order.end() - 4, order.end()) == std::vector<std::uint16_t>{1, 3, 6, 10});
}

TEST_CASE("the order of drawing of an empty list is empty, and with every mesh blending it is the order of "
          "addition") {
    const SceneList empty;
    CHECK(OrderOf(empty).empty());

    const std::array draws{Textured(2, kGlow), Textured(1, kCutAndBlend), Textured(2, kCutAndBlend),
                           Textured(1, kGlow)};
    CHECK(OrderOf(ListOf(draws)) == std::vector<std::uint16_t>{0, 1, 2, 3});
}

TEST_CASE("the order of drawing of a full list has every place once") {
    SceneList list;
    std::vector<MeshDraw> draws;
    for (std::uint32_t index = 0; index < SceneList::kMaxDraws; ++index) {
        draws.push_back(DrawNumber(index));
        REQUIRE(list.Add(draws.back()).has_value());
    }
    CheckOrder(draws, OrderOf(list));
}

TEST_CASE("a scene list keeps its meshes in order up to a fixed number and then refuses more") {
    SceneList list;
    for (std::size_t index = 0; index < SceneList::kMaxDraws; ++index) {
        REQUIRE(list.Add(DrawNumber(static_cast<std::uint32_t>(index))).has_value());
    }
    const auto refused = list.Add(DrawNumber(999));
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message == "the scene list is full (256 meshes)");

    REQUIRE(list.Draws().size() == SceneList::kMaxDraws);
    for (std::size_t index = 0; index < SceneList::kMaxDraws; ++index) {
        CAPTURE(index);
        const MeshDraw expected = DrawNumber(static_cast<std::uint32_t>(index));
        CHECK(list.Draws()[index].mesh == expected.mesh);
        CHECK(list.Draws()[index].texture == expected.texture);
        CHECK(list.Draws()[index].firstBone == expected.firstBone);
        CHECK(list.Draws()[index].light == expected.light);
        CHECK(list.Draws()[index].material == expected.material);
    }
}

TEST_CASE("a scene list keeps its bones in order and says where each group starts") {
    SceneList list;
    const auto first = list.AddBones(Bones(0, 3));
    REQUIRE(first.has_value());
    CHECK(*first == 0);
    const auto second = list.AddBones(Bones(3, 2));
    REQUIRE(second.has_value());
    CHECK(*second == 3);
    const auto empty = list.AddBones({});
    REQUIRE(empty.has_value());
    CHECK(*empty == 5);

    CHECK(list.Bones().size() == 5);
    for (std::size_t number = 0; number < list.Bones().size(); ++number) {
        CAPTURE(number);
        CHECK(list.Bones()[number] == BoneNumber(number));
    }
}

TEST_CASE("a scene list refuses the bones that do not fit, and keeps those it has") {
    SceneList list;
    const auto tooMany = list.AddBones(Bones(0, SceneList::kMaxBones + 1));
    REQUIRE_FALSE(tooMany.has_value());
    CHECK(tooMany.error().message ==
          "the scene list has room for 4096 bones, and 4097 more do not fit after its 0");
    CHECK(list.Bones().empty());

    REQUIRE(list.AddBones(Bones(0, SceneList::kMaxBones - 1)).has_value());
    const auto last = list.AddBones(Bones(SceneList::kMaxBones - 1, 1));
    REQUIRE(last.has_value());
    CHECK(*last == SceneList::kMaxBones - 1);

    const auto full = list.AddBones(Bones(SceneList::kMaxBones, 1));
    REQUIRE_FALSE(full.has_value());
    CHECK(full.error().message ==
          "the scene list has room for 4096 bones, and 1 more do not fit after its 4096");
    REQUIRE(list.Bones().size() == SceneList::kMaxBones);
    CHECK(list.Bones().back() == BoneNumber(SceneList::kMaxBones - 1));
}

TEST_CASE("a scene list starts over for a new frame and keeps its camera and its light") {
    SceneList list;
    const Mat4 camera = Orthographic(0.0F, 64.0F, 0.0F, 48.0F, 1.0F, 101.0F);
    list.SetViewProjection(camera);
    list.SetLight(kLight);
    REQUIRE(list.AddBones(Bones(0, 4)).has_value());
    REQUIRE(list.Add(DrawNumber(1)).has_value());

    list.Reset(Rgba8{.r = 1, .g = 2, .b = 3, .a = 4});
    CHECK(list.Draws().empty());
    CHECK(list.Bones().empty());
    CHECK(list.ClearColor() == Rgba8{.r = 1, .g = 2, .b = 3, .a = 4});
    CHECK(list.ViewProjection() == camera);
    CHECK(list.Light() == kLight);

    // The bones of the new frame start again at the first.
    const auto first = list.AddBones(Bones(7, 2));
    REQUIRE(first.has_value());
    CHECK(*first == 0);
    CHECK(list.Bones()[0] == BoneNumber(7));
}

TEST_CASE(
    "[0010-CA-16] a scene list keeps its ground and the parts in the order they were added, until it is "
    "filled again") {
    SceneList list;
    CHECK(list.Ground() == GroundDraw{});
    CHECK(list.GroundParts().empty());

    const GroundDraw ground{
        .textures = GroundTexturesHandle{.index = 3, .generation = 5},
        .light = GroundLightHandle{.index = 2, .generation = 7},
        .movement = {.drift = 0.5F, .waveHeight = 0.25F, .wavePhase = 0.75F, .wavePhasePerColumn = 0.125F}};
    list.SetGround(ground);
    for (std::uint32_t number = 0; number < SceneList::kMaxGroundParts; ++number) {
        REQUIRE(list.AddGroundPart(GroundMeshHandle{.index = number, .generation = 1}).has_value());
    }
    const auto refused = list.AddGroundPart(GroundMeshHandle{.index = 9999, .generation = 1});
    REQUIRE_FALSE(refused.has_value());
    CHECK(refused.error().message ==
          "the scene list has room for 1024 parts of a ground, and one more does not fit");
    CHECK(list.Ground() == ground);
    REQUIRE(list.GroundParts().size() == SceneList::kMaxGroundParts);
    for (std::uint32_t number = 0; number < SceneList::kMaxGroundParts; ++number) {
        REQUIRE(list.GroundParts()[number] == GroundMeshHandle{.index = number, .generation = 1});
    }

    list.Reset(Rgba8{});
    CHECK(list.Ground() == GroundDraw{});
    CHECK(list.GroundParts().empty());
    REQUIRE(list.AddGroundPart(GroundMeshHandle{.index = 8, .generation = 1}).has_value());
    REQUIRE(list.GroundParts().size() == 1);
    CHECK(list.GroundParts()[0] == GroundMeshHandle{.index = 8, .generation = 1});
}
