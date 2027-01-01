// A ground in many parts (CA-18 of slice 10): the picture is the same with only the parts that the camera
// sees, and what has no ground shows the clear color. Which parts are seen is told here by the lines of
// sight of the picture on the CPU (GroundScene.hpp). The engine knows nothing of who chooses them in a game:
// the choice of the kit has its own tests, and the two together are in the tests of the game.
#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <set>
#include <span>
#include <vector>

#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Render/FrameStats.hpp"
#include "Nexum/Render/GroundStore.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Render/TextureStack.hpp"

using nexum::core::DMat4;
using nexum::core::DVec3;
using nexum::core::Image;
using nexum::core::Rgba8;
using nexum::render::GroundDraw;
using nexum::render::GroundMeshHandle;
using nexum::render::GroundVertex;
using nexum::render::kFrameStatsEnabled;
using nexum::render::SceneList;
using nexum::render::TextureStack;
using nexum::render_tests::CellVertices;
using nexum::render_tests::CheckGroundImage;
using nexum::render_tests::CheckSameImage;
using nexum::render_tests::CornerLight;
using nexum::render_tests::DrawGround;
using nexum::render_tests::ExpectedGround;
using nexum::render_tests::ExpectedPicture;
using nexum::render_tests::FlatGround;
using nexum::render_tests::GpuFixture;
using nexum::render_tests::GroundScene;
using nexum::render_tests::GroundSetup;
using nexum::render_tests::kCellSide;
using nexum::render_tests::kGroundBackground;
using nexum::render_tests::kGroundTarget;
using nexum::render_tests::LightColors;
using nexum::render_tests::LightSize;
using nexum::render_tests::LineThrough;
using nexum::render_tests::MakeGroundSetup;
using nexum::render_tests::MeetGround;
using nexum::render_tests::StartGpu;
using nexum::render_tests::Taken;
using nexum::render_tests::TestGround;

namespace {

constexpr std::uint32_t kColumns = 12;
constexpr std::uint32_t kRows = 10;
// How many columns and rows of cells a part has: 6 x 5 parts.
constexpr std::uint32_t kPartSide = 2;
constexpr std::size_t kPartColumns = kColumns / kPartSide;
constexpr std::size_t kPartCount = kPartColumns * (kRows / kPartSide);

constexpr std::size_t PartOf(std::uint32_t column, std::uint32_t row) {
    return ((row / kPartSide) * kPartColumns) + (column / kPartSide);
}

// Uneven land of three plain textures, whose colors are never the background, seen from one side and near
// enough for many of its parts to be out of the picture.
GroundScene NearScene() {
    TestGround ground = FlatGround(kColumns, kRows,
                                   {Image(8, 8, Rgba8{.r = 200, .g = 160, .b = 90, .a = 255}),
                                    Image(8, 8, Rgba8{.r = 80, .g = 190, .b = 110, .a = 255}),
                                    Image(8, 8, Rgba8{.r = 240, .g = 230, .b = 220, .a = 255})});
    for (std::uint32_t row = 0; row <= kRows; ++row) {
        for (std::uint32_t column = 0; column <= kColumns; ++column) {
            const std::size_t place = ground.CornerPlace(column, row);
            ground.heights[place] = ((column * 5) + (row * 3)) % 7 * 11.0;
            ground.topAlphas[place] = static_cast<std::uint8_t>(((column * 70) + (row * 90)) % 256);
            ground.lights[place] = CornerLight{0.6 + ((column % 3) * 0.2), 0.7 + ((row % 4) * 0.1), 0.9};
        }
    }
    for (std::uint32_t row = 0; row < kRows; ++row) {
        for (std::uint32_t column = 0; column < kColumns; ++column) {
            ground.bases[ground.CellPlace(column, row)] = static_cast<std::uint8_t>((column + row) % 3);
            ground.tops[ground.CellPlace(column, row)] = static_cast<std::uint8_t>((column + (2 * row)) % 3);
        }
    }
    const double aspect = static_cast<double>(kGroundTarget.width) / kGroundTarget.height;
    const DVec3 target{8.2 * kCellSide, 3.1 * kCellSide, 20.0};
    const DMat4 camera =
        nexum::core::Perspective(0.6, aspect, 60.0, 2000.0) *
        nexum::core::LookAt(target + DVec3{150.0, -260.0, 300.0}, target, DVec3{0.0, 0.0, 1.0});
    return {.ground = std::move(ground), .viewProjection = camera, .squares = {}};
}

// The parts on the GPU, by their place. A part without any cell has no mesh, and its handle names nothing.
struct Parts {
    GroundDraw ground;
    std::vector<GroundMeshHandle> meshes;
    std::size_t uploaded = 0;
};

// Each part goes in a trip of its own, or all of them go in one.
Parts UploadParts(GroundSetup& setup, const TestGround& ground, bool inOneTrip = false) {
    std::vector<std::vector<GroundVertex>> vertices(kPartCount);
    for (std::uint32_t row = 0; row < kRows; ++row) {
        for (std::uint32_t column = 0; column < kColumns; ++column) {
            if (!ground.IsHole(column, row)) {
                std::ranges::copy(CellVertices(ground, column, row),
                                  std::back_inserter(vertices[PartOf(column, row)]));
            }
        }
    }
    Parts parts;
    if (inOneTrip) {
        const std::vector<std::span<const GroundVertex>> all(vertices.begin(), vertices.end());
        parts.meshes = Taken(setup.grounds.UploadMeshes(all));
        parts.uploaded = parts.meshes.size();
    } else {
        for (const std::vector<GroundVertex>& part : vertices) {
            parts.meshes.push_back(part.empty() ? GroundMeshHandle{} : Taken(setup.grounds.UploadMesh(part)));
            parts.uploaded += part.empty() ? 0U : 1U;
        }
    }
    parts.ground = {.textures =
                        Taken(setup.grounds.UploadTextures(Taken(TextureStack::Create(ground.textures)))),
                    .light = Taken(setup.grounds.UploadLight(LightSize(ground), LightColors(ground)))};
    return parts;
}

// The picture with some of the parts, by their places.
Image DrawParts(GroundSetup& setup, const Parts& parts, const DMat4& viewProjection,
                const std::set<std::size_t>& places) {
    SceneList list(kGroundBackground);
    list.SetViewProjection(nexum::core::Mat4{viewProjection});
    list.SetGround(parts.ground);
    for (const std::size_t place : places) {
        REQUIRE(list.AddGroundPart(parts.meshes[place]).has_value());
    }
    return DrawGround(setup, list);
}

// The parts that some pixel shows. A pixel whose center is at the edge of a part may show the one beside it,
// so the places around the center count too.
std::set<std::size_t> SeenParts(const GroundScene& scene) {
    const DMat4 unproject = nexum::core::Inverse(scene.viewProjection);
    std::set<std::size_t> seen;
    for (std::uint32_t y = 0; y < kGroundTarget.height; ++y) {
        for (std::uint32_t x = 0; x < kGroundTarget.width; ++x) {
            for (const double nudge : {0.45, 0.55}) {
                const auto point =
                    MeetGround(scene.ground, LineThrough(unproject, kGroundTarget, x + nudge, y + nudge));
                if (point) {
                    seen.insert(PartOf(point->column, point->row));
                }
            }
        }
    }
    return seen;
}

} // namespace

TEST_CASE("[0010-CA-18] a ground in many parts is drawn the same with only the parts that the camera sees") {
    const GroundScene scene = NearScene();
    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const Parts parts = UploadParts(setup, scene.ground);
    REQUIRE(parts.uploaded == kPartCount);
    std::set<std::size_t> all;
    for (std::size_t place = 0; place < kPartCount; ++place) {
        all.insert(place);
    }
    const std::set<std::size_t> seen = SeenParts(scene);
    CHECK(seen.size() >= 6);
    CHECK(seen.size() <= kPartCount - 10);

    const Image whole = DrawParts(setup, parts, scene.viewProjection, all);
    CheckGroundImage(whole, ExpectedGround(scene, kGroundTarget));
    CHECK(setup.target.LastFrameStats().ground.draws == (kFrameStatsEnabled ? kPartCount : 0U));
    CheckSameImage(DrawParts(setup, parts, scene.viewProjection, seen), whole);
    CHECK(setup.target.LastFrameStats().ground.draws == (kFrameStatsEnabled ? seen.size() : 0U));

    // The control: without the part in the middle of the picture, it is another one.
    std::set<std::size_t> fewer = seen;
    REQUIRE(fewer.erase(PartOf(8, 3)) == 1);
    CHECK_FALSE(DrawParts(setup, parts, scene.viewProjection, fewer) == whole);
}

TEST_CASE("[0010-CA-16] the parts of a ground that went to the GPU together are the ones that went alone") {
    const GroundScene scene = NearScene();
    GpuFixture gpu = StartGpu();
    GroundSetup alone = MakeGroundSetup(gpu.device);
    GroundSetup together = MakeGroundSetup(gpu.device);
    const Parts parts = UploadParts(alone, scene.ground);
    const Parts same = UploadParts(together, scene.ground, true);
    REQUIRE(same.uploaded == kPartCount);
    // One by one, so a handle in the place of another one shows.
    const std::set<std::size_t> seen = SeenParts(scene);
    REQUIRE(seen.size() >= 6);
    for (const std::size_t place : seen) {
        CAPTURE(place);
        const Image picture = DrawParts(alone, parts, scene.viewProjection, {place});
        CheckSameImage(DrawParts(together, same, scene.viewProjection, {place}), picture);
        CHECK_FALSE(picture == DrawParts(alone, parts, scene.viewProjection, {}));
    }
}

TEST_CASE("[0010-CA-18] where the ground has no cell and beyond its sides, the picture is the clear color") {
    GroundScene scene = NearScene();
    // A single cell, and a whole part and the cells beside it, down to the side of the ground.
    scene.ground.holes.assign(scene.ground.bases.size(), false);
    scene.ground.holes[scene.ground.CellPlace(8, 3)] = true;
    for (std::uint32_t row = 0; row < 3; ++row) {
        for (std::uint32_t column = 5; column < 8; ++column) {
            scene.ground.holes[scene.ground.CellPlace(column, row)] = true;
        }
    }
    const ExpectedPicture expected = ExpectedGround(scene, kGroundTarget);
    CHECK(expected.SurePixels() * 100 >= expected.isSure.size() * 80);
    // The control: the picture has the background inside the ground, at the cell of the target, and much of
    // both.
    CHECK(expected.image.At(kGroundTarget.width / 2, kGroundTarget.height / 2) == kGroundBackground);
    const auto empty = std::ranges::count(expected.image.Pixels(), kGroundBackground);
    CHECK(empty > 1'000);
    CHECK(empty < 9'000);

    GpuFixture gpu = StartGpu();
    GroundSetup setup = MakeGroundSetup(gpu.device);
    const Parts parts = UploadParts(setup, scene.ground);
    CHECK(parts.uploaded == kPartCount - 1);
    CheckGroundImage(DrawParts(setup, parts, scene.viewProjection, SeenParts(scene)), expected);
}
