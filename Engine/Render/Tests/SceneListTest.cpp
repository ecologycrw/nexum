#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>

#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/MeshStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStore.hpp"

using nexum::core::Mat4;
using nexum::core::Orthographic;
using nexum::core::Rgba8;
using nexum::render::MeshDraw;
using nexum::render::MeshHandle;
using nexum::render::SceneList;
using nexum::render::TextureHandle;

namespace {

MeshDraw DrawNumber(std::uint32_t index) {
    return MeshDraw{.mesh = MeshHandle{.index = index, .generation = 1},
                    .texture = TextureHandle{.index = index + 100, .generation = 2}};
}

} // namespace

TEST_CASE("a new scene list has its clear color, the identity camera and no meshes") {
    const SceneList black;
    CHECK(black.ClearColor() == Rgba8{.r = 0, .g = 0, .b = 0, .a = 255});
    CHECK(black.ViewProjection() == Mat4{1.0F});
    CHECK(black.Draws().empty());

    const SceneList blue(Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
    CHECK(blue.ClearColor() == Rgba8{.r = 0, .g = 0, .b = 255, .a = 255});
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
    }
}

TEST_CASE("a scene list starts over for a new frame and keeps its camera") {
    SceneList list;
    const Mat4 camera = Orthographic(0.0F, 64.0F, 0.0F, 48.0F, 1.0F, 101.0F);
    list.SetViewProjection(camera);
    REQUIRE(list.Add(DrawNumber(1)).has_value());

    list.Reset(Rgba8{.r = 1, .g = 2, .b = 3, .a = 4});
    CHECK(list.Draws().empty());
    CHECK(list.ClearColor() == Rgba8{.r = 1, .g = 2, .b = 3, .a = 4});
    CHECK(list.ViewProjection() == camera);
}
