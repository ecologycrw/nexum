#include <doctest/doctest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/TextureStack.hpp"

using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::render::GroundCounts;
using nexum::render::GroundLightHandle;
using nexum::render::GroundMeshHandle;
using nexum::render::GroundStore;
using nexum::render::GroundTexturesHandle;
using nexum::render::GroundVertex;
using nexum::render::LightGridSize;
using nexum::render::MovingTextures;
using nexum::render::TextureStack;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::StartGpu;

namespace {

constexpr Rgba8 kGray{.r = 128, .g = 128, .b = 128, .a = 255};

GroundStore MakeStore(GpuFixture& gpu, GroundCounts capacity) {
    auto store = GroundStore::Create(gpu.device, capacity);
    REQUIRE_MESSAGE(store.has_value(), (store ? "" : store.error().message));
    return std::move(*store);
}

TextureStack OneTexture() {
    const std::array images{Image(2, 2, kGray)};
    auto stack = TextureStack::Create(images);
    REQUIRE(stack.has_value());
    return *stack;
}

// The reason of a refusal, whatever the thing that was not made.
template <typename T>
std::string ReasonOf(const T& result) {
    REQUIRE_FALSE(result.has_value());
    return result.error().message;
}

} // namespace

TEST_CASE("[0010-CA-16] a ground store keeps each piece until it is released, and refuses its old handle") {
    GpuFixture gpu = StartGpu();
    GroundStore store = MakeStore(gpu, {.meshes = 2, .textures = 1, .lights = 1});
    CHECK(store.Capacity() == GroundCounts{.meshes = 2, .textures = 1, .lights = 1});
    CHECK(store.Count() == GroundCounts{});

    const std::vector<GroundVertex> cell(4);
    const std::vector<Rgba8> colors(6, kGray);
    const auto mesh = store.UploadMesh(cell);
    REQUIRE_MESSAGE(mesh.has_value(), (mesh ? "" : mesh.error().message));
    const auto textures = store.UploadTextures(OneTexture());
    REQUIRE_MESSAGE(textures.has_value(), (textures ? "" : textures.error().message));
    const auto light = store.UploadLight(LightGridSize{.columns = 3, .rows = 2}, colors);
    REQUIRE_MESSAGE(light.has_value(), (light ? "" : light.error().message));
    CHECK(store.Count() == GroundCounts{.meshes = 1, .textures = 1, .lights = 1});

    // Each kind has its own room, and a full one refuses one more without a change.
    REQUIRE(store.UploadMesh(cell).has_value());
    CHECK(ReasonOf(store.UploadMesh(cell)) == "the ground store is full (2 meshes)");
    CHECK(ReasonOf(store.UploadTextures(OneTexture())) == "the ground store is full (1 stacks)");
    CHECK(ReasonOf(store.UploadLight(LightGridSize{.columns = 3, .rows = 2}, colors)) ==
          "the ground store is full (1 lights)");
    CHECK(store.Count() == GroundCounts{.meshes = 2, .textures = 1, .lights = 1});

    CHECK(store.ChangeLight(*light, colors).has_value());
    CHECK(store.Release(*mesh));
    CHECK(store.Release(*textures));
    CHECK(store.Release(*light));
    CHECK(store.Count() == GroundCounts{.meshes = 1, .textures = 0, .lights = 0});
    CHECK_FALSE(store.Release(*mesh));
    CHECK_FALSE(store.Release(*textures));
    CHECK_FALSE(store.Release(*light));
    CHECK(ReasonOf(store.ChangeLight(*light, colors)) == "the light to change is not in the ground store");

    // The places are free for others, and the old handles do not reach them.
    REQUIRE(store.UploadLight(LightGridSize{.columns = 2, .rows = 3}, colors).has_value());
    CHECK(ReasonOf(store.ChangeLight(*light, colors)) == "the light to change is not in the ground store");
}

TEST_CASE("[0010-CA-16] a ground store refuses a room of nothing, and handles that refer to nothing") {
    GpuFixture gpu = StartGpu();
    for (const GroundCounts& capacity : {GroundCounts{.meshes = 0, .textures = 1, .lights = 1},
                                         GroundCounts{.meshes = 1, .textures = 0, .lights = 1},
                                         GroundCounts{.meshes = 1, .textures = 1, .lights = 0}}) {
        CHECK(ReasonOf(GroundStore::Create(gpu.device, capacity)) ==
              "a ground store needs room for at least one mesh, one stack and one light");
    }
    GroundStore store = MakeStore(gpu, {.meshes = 1, .textures = 1, .lights = 1});
    CHECK_FALSE(store.Release(GroundMeshHandle{}));
    CHECK_FALSE(store.Release(GroundTexturesHandle{}));
    CHECK_FALSE(store.Release(GroundLightHandle{}));
}

TEST_CASE("[0010-CA-16] a part of a ground is refused without whole cells, or with an unknown movement") {
    GpuFixture gpu = StartGpu();
    GroundStore store = MakeStore(gpu, {.meshes = 4, .textures = 1, .lights = 1});
    std::vector<GroundVertex> vertices(8);
    CHECK(ReasonOf(store.UploadMesh({})) == "a part of a ground needs at least one cell");
    CHECK(ReasonOf(store.UploadMesh(std::span(vertices).first(6))) ==
          "a part of a ground needs four vertices for each cell, not 6 vertices");

    vertices[5].moving = MovingTextures::Both;
    CHECK(store.UploadMesh(vertices).has_value());
    vertices[5].moving = static_cast<MovingTextures>(4);
    CHECK(ReasonOf(store.UploadMesh(vertices)) ==
          "vertex 5 of the ground says in an unknown way which textures move (4)");
    CHECK(store.Count().meshes == 1);
}

TEST_CASE("[0010-CA-16] several parts of a ground go together, and either all of them or none") {
    GpuFixture gpu = StartGpu();
    GroundStore store = MakeStore(gpu, {.meshes = 3, .textures = 1, .lights = 1});
    const std::vector<GroundVertex> one(4);
    const std::vector<GroundVertex> two(8);
    const std::vector<GroundVertex> broken(6);
    using Parts = std::vector<std::span<const GroundVertex>>;

    // Nothing to send is not an error.
    const auto none = store.UploadMeshes({});
    REQUIRE(none.has_value());
    CHECK(none->empty());

    const auto sent = store.UploadMeshes(Parts{one, two});
    REQUIRE_MESSAGE(sent.has_value(), (sent ? "" : sent.error().message));
    REQUIRE(sent->size() == 2);
    CHECK((*sent)[0] != (*sent)[1]);
    CHECK(store.Count().meshes == 2);

    // Room for one of the two is not enough, and a part that is refused stops the others.
    CHECK(ReasonOf(store.UploadMeshes(Parts{one, two})) == "the ground store is full (3 meshes)");
    CHECK(store.Count().meshes == 2);
    CHECK(store.Release((*sent)[0]));
    CHECK(ReasonOf(store.UploadMeshes(Parts{one, broken})) ==
          "a part of a ground needs four vertices for each cell, not 6 vertices");
    CHECK(store.Count().meshes == 1);
    CHECK_FALSE(store.Release((*sent)[0]));
    CHECK(store.Release((*sent)[1]));
    CHECK(store.UploadMeshes(Parts{one, two, one}).has_value());
    CHECK(store.Count().meshes == 3);
}

TEST_CASE("[0010-CA-16] a light is refused with an empty or oversized grid, or with another number of "
          "colors") {
    GpuFixture gpu = StartGpu();
    GroundStore store = MakeStore(gpu, {.meshes = 1, .textures = 1, .lights = 4});
    const std::vector<Rgba8> colors(4097, kGray);
    const auto reasonOf = [&](std::uint32_t columns, std::uint32_t rows, std::size_t count) {
        return ReasonOf(store.UploadLight(LightGridSize{.columns = columns, .rows = rows},
                                          std::span(colors).first(count)));
    };
    CHECK(reasonOf(0, 2, 0) ==
          "the light of a ground must have between 1 and 4096 corners on each side, not 0x2");
    CHECK(reasonOf(2, 0, 0) ==
          "the light of a ground must have between 1 and 4096 corners on each side, not 2x0");
    CHECK(reasonOf(4097, 1, 4097) ==
          "the light of a ground must have between 1 and 4096 corners on each side, not 4097x1");
    CHECK(reasonOf(1, 4097, 4097) ==
          "the light of a ground must have between 1 and 4096 corners on each side, not 1x4097");
    CHECK(reasonOf(3, 4, 11) == "a light of 3x4 corners needs 12 colors, not 11");
    CHECK(reasonOf(3, 4, 13) == "a light of 3x4 corners needs 12 colors, not 13");
    // The product does not go around 32 bits: 65536 x 65536 is not 0 corners.
    CHECK(reasonOf(65536, 65536, 0) ==
          "the light of a ground must have between 1 and 4096 corners on each side, not 65536x65536");
    CHECK(store.Count().lights == 0);

    const auto longest =
        store.UploadLight(LightGridSize{.columns = 4096, .rows = 1}, std::span(colors).first(4096));
    REQUIRE_MESSAGE(longest.has_value(), (longest ? "" : longest.error().message));
    CHECK(ReasonOf(store.ChangeLight(*longest, colors)) ==
          "a light of 4096x1 corners needs 4096 colors, not 4097");
}
