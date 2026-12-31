#pragma once

// What the ground tests see and how: the cameras, textures of many colors, a ground with everything at once,
// and the drawing of some scenes on every backend, against the picture on the CPU (GroundScene.hpp).

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "GpuFixture.hpp"
#include "GroundScene.hpp"
#include "Nexum/Core/Image.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Core/Rgba8.hpp"
#include "Nexum/Platform/PlatformInfo.hpp"
#include "Nexum/Platform/Png.hpp"
#include "Nexum/Render/GpuBackend.hpp"
#include "Nexum/Render/GpuDevice.hpp"
#include "Nexum/TestSupport/OutputFolder.hpp"

namespace nexum::render_tests {

// --- The cameras -----------------------------------------------------------------------------------------

// The size of the ground that fills the target from above, in cells of 16 x 16 pixels: two pixels for each
// texel, so no center of a pixel is at a border.
inline constexpr std::uint32_t kColumns = 8;
inline constexpr std::uint32_t kRows = 6;
inline constexpr double kEyeHeight = 500.0;

// The middle of the ground in the world.
inline core::DVec3 MiddleOf(const TestGround& ground, double z) {
    return {(ground.firstColumn + (ground.columns / 2.0)) * kCellSide,
            (ground.firstRow + (ground.rows / 2.0)) * kCellSide, z};
}

// Straight down, with x to the right and y up, the ground from edge to edge.
inline core::DMat4 FromAbove(const TestGround& ground) {
    const double halfWidth = kColumns * kCellSide / 2.0;
    const double halfHeight = kRows * kCellSide / 2.0;
    return core::Orthographic(-halfWidth, halfWidth, -halfHeight, halfHeight, 1.0, 2.0 * kEyeHeight) *
           core::LookAt(MiddleOf(ground, kEyeHeight), MiddleOf(ground, 0.0), core::DVec3{0.0, 1.0, 0.0});
}

// An aerial view with perspective, from one side and turned.
inline core::DMat4 FromTheSide(const TestGround& ground) {
    constexpr double kFieldOfView = 0.6;
    const double aspect = static_cast<double>(kGroundTarget.width) / kGroundTarget.height;
    const core::DVec3 target = MiddleOf(ground, 20.0);
    return core::Perspective(kFieldOfView, aspect, 60.0, 2000.0) *
           core::LookAt(target + core::DVec3{170.0, -390.0, 410.0}, target, core::DVec3{0.0, 0.0, 1.0});
}

inline constexpr std::size_t kPixels = std::size_t{kGroundTarget.width} * kGroundTarget.height;

// --- The textures ----------------------------------------------------------------------------------------

// Another color for each texel, so any other texel in its place shows up. The alpha says nothing.
inline core::Image EachTexelItsOwn(std::uint32_t width, std::uint32_t height, std::uint32_t seed) {
    core::Image image(width, height);
    for (std::uint32_t y = 0; y < height; ++y) {
        for (std::uint32_t x = 0; x < width; ++x) {
            const std::uint32_t number = (y * width) + x + seed;
            image.At(x, y) = core::Rgba8{.r = static_cast<std::uint8_t>((number * 53) % 256),
                                         .g = static_cast<std::uint8_t>((number * 101) % 256),
                                         .b = static_cast<std::uint8_t>((number * 197) % 256),
                                         .a = static_cast<std::uint8_t>((number * 31) % 256)};
        }
    }
    return image;
}

// Of 1 x 1 cell, 2 x 2, 1 x 2 and one that is missing, which is white.
inline std::vector<core::Image> SeveralTextures() {
    return {EachTexelItsOwn(8, 8, 3), EachTexelItsOwn(16, 16, 40), EachTexelItsOwn(8, 16, 90), core::Image{}};
}

// --- The scenes ------------------------------------------------------------------------------------------

inline GroundScene SeenFromAbove(TestGround ground) {
    const core::DMat4 camera = FromAbove(ground);
    return {.ground = std::move(ground), .viewProjection = camera, .squares = {}};
}

// A ground with everything at once, on uneven land, from the side: every texture, light and part of the top,
// the ones out of the range of a light included.
inline GroundScene AerialScene(std::uint32_t firstColumn, std::uint32_t firstRow) {
    TestGround ground = FlatGround(kColumns, kRows, SeveralTextures());
    ground.firstColumn = firstColumn;
    ground.firstRow = firstRow;
    for (std::uint32_t row = 0; row <= kRows; ++row) {
        for (std::uint32_t column = 0; column <= kColumns; ++column) {
            const std::size_t place = ground.CornerPlace(column, row);
            ground.heights[place] = ((column * 3) + (row * 5)) % 7 * 9.0;
            ground.topAlphas[place] = static_cast<std::uint8_t>(((column * 90) + (row * 70)) % 256);
            ground.lights[place] = CornerLight{0.3 + (((column + (2 * row)) % 6) * 0.2),
                                               0.9 - (((column + row) % 5) * 0.3), 0.7};
        }
    }
    for (std::uint32_t row = 0; row < kRows; ++row) {
        for (std::uint32_t column = 0; column < kColumns; ++column) {
            ground.bases[ground.CellPlace(column, row)] = static_cast<std::uint8_t>((column + row) % 4);
            ground.tops[ground.CellPlace(column, row)] = static_cast<std::uint8_t>(((2 * column) + row) % 4);
        }
    }
    const core::DMat4 camera = FromTheSide(ground);
    return {.ground = std::move(ground), .viewProjection = camera, .squares = {}};
}

// --- Every backend ---------------------------------------------------------------------------------------

struct NamedScene {
    std::string_view name;
    GroundScene scene;
};

// Draws the scenes on every backend that this system offers and compares each picture with the one of the
// CPU. It writes how far the farthest channel is, and in how many pixels it looked. The pictures stay in the
// folder `group` of the build folder of the test, to be opened.
inline void DrawOnEveryBackend(const std::vector<NamedScene>& scenes, std::string_view group) {
    std::vector<ExpectedPicture> pictures;
    pictures.reserve(scenes.size());
    for (const NamedScene& named : scenes) {
        pictures.push_back(ExpectedGround(named.scene, kGroundTarget));
    }
    const auto folder = test_support::FreshFolder(group);
    const platform::VideoSystem video = StartVideo();
    int started = 0;
    for (const render::GpuBackend backend : render::PreferredBackends(platform::CurrentOperatingSystem())) {
        CAPTURE(render::ToString(backend));
        auto device = render::GpuDevice::Create(video, render::GpuDeviceOptions{.forcedBackend = backend});
        if (!device) {
            MESSAGE("not available here: ", device.error().message);
            continue;
        }
        ++started;
        GroundSetup setup = MakeGroundSetup(*device);
        for (std::size_t number = 0; number < scenes.size(); ++number) {
            const NamedScene& named = scenes.at(number);
            CAPTURE(named.name);
            const core::Image drawn = DrawGround(setup, MakeGroundList(setup, named.scene));
            const int largest = CheckGroundImage(drawn, pictures.at(number));
            MESSAGE(render::ToString(backend), ", ", named.name, ": at most ", largest,
                    " level(s) of difference in ", pictures.at(number).SurePixels(), " pixels");
            const std::string file =
                std::string(named.name) + "-" + std::string(render::ToString(backend)) + ".png";
            CHECK(platform::SavePng(drawn, folder / file).has_value());
        }
    }
    CHECK(started >= 1);
}

} // namespace nexum::render_tests
