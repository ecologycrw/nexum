#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Mat4;
using nexum::core::Orthographic;
using nexum::core::Rgba8;
using nexum::core::Vec3;
using nexum::render::MeshDraw;
using nexum::render::MeshHandle;
using nexum::render::MeshLight;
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
                                       .usesDirection = index % 2 == 0}};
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

TEST_CASE("a mesh of a scene list takes its bones from the first and its texels as they are by default") {
    const MeshDraw draw{};
    CHECK(draw.firstBone == 0);
    CHECK(draw.light == MeshLight{.color = Vec3{1.0F, 1.0F, 1.0F}, .alpha = 1.0F, .usesDirection = false});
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
