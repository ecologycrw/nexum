// The camera of the model viewer (CA-15 of slice 4): it starts looking at the front of the model, from −Y and
// a little above, with Z up, and far enough for the whole model to fit; it turns, comes nearer and goes back.
// Since slice 5, it frames the model in a part of the image too, the center between the panels of the tools
// (CA-15 of slice 5, the decision of the owner in T24).
#include <doctest/doctest.h>

#include <algorithm>
#include <array>
#include <cmath>

#include "Mu/Viewer/ViewerCamera.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/OffscreenTarget.hpp"
#include "Nexum/Render/OverlayList.hpp"

using mu::viewer::ModelBounds;
using mu::viewer::ViewerCamera;
using nexum::core::Mat4;
using nexum::core::Vec2;
using nexum::core::Vec3;

namespace {

// A model 2 wide, 1 deep and 4 tall, standing on the ground away from the origin.
constexpr ModelBounds kBounds{.low = Vec3{9.0F, 19.5F, 0.0F}, .high = Vec3{11.0F, 20.5F, 4.0F}};

[[nodiscard]] std::array<Vec3, 8> CornersOf(const ModelBounds& bounds) {
    std::array<Vec3, 8> corners{};
    for (std::size_t corner = 0; corner < corners.size(); ++corner) {
        corners[corner] = Vec3{(corner & 1U) != 0 ? bounds.high.x : bounds.low.x,
                               (corner & 2U) != 0 ? bounds.high.y : bounds.low.y,
                               (corner & 4U) != 0 ? bounds.high.z : bounds.low.z};
    }
    return corners;
}

// Every corner of the box lands inside the image and between the near and the far distances.
void CheckFits(const Mat4& viewProjection) {
    for (const Vec3& corner : CornersOf(kBounds)) {
        const Vec3 placed = nexum::core::ProjectPoint(viewProjection, corner);
        CAPTURE(corner.x);
        CAPTURE(corner.y);
        CAPTURE(corner.z);
        CHECK(std::abs(placed.x) <= 1.0F);
        CHECK(std::abs(placed.y) <= 1.0F);
        CHECK(placed.z >= 0.0F);
        CHECK(placed.z <= 1.0F);
    }
}

} // namespace

TEST_CASE("[0004-CA-15] the camera starts at the front of the model, a little above, with the model inside") {
    const ViewerCamera camera(kBounds);
    const Vec3 center{10.0F, 20.0F, 2.0F};
    CHECK(camera.Center().x == doctest::Approx(center.x));
    CHECK(camera.Center().y == doctest::Approx(center.y));
    CHECK(camera.Center().z == doctest::Approx(center.z));
    const Vec3 eye = camera.Eye();
    // On the side of −Y, where the front of a MU model looks, and 20° above the center.
    CHECK(eye.x == doctest::Approx(center.x));
    CHECK(eye.y < center.y);
    CHECK(eye.z > center.z);
    CHECK(std::atan2(eye.z - center.z, center.y - eye.y) == doctest::Approx(ViewerCamera::kStartPitch));
    // The center lands in the middle of the image, with Z up on the screen.
    const Mat4 viewProjection = camera.ViewProjection(4.0F / 3.0F);
    const Vec3 middle = nexum::core::ProjectPoint(viewProjection, center);
    CHECK(middle.x == doctest::Approx(0.0F).epsilon(0.0001));
    CHECK(middle.y == doctest::Approx(0.0F).epsilon(0.0001));
    CHECK(nexum::core::ProjectPoint(viewProjection, center + Vec3{0.0F, 0.0F, 1.0F}).y > 0.0F);
    // +X of the model is on the right of the screen, as seen from its front.
    CHECK(nexum::core::ProjectPoint(viewProjection, center + Vec3{1.0F, 0.0F, 0.0F}).x > 0.0F);
    // The whole model fits in a wide image, a square one and a tall one.
    for (const float aspect : {16.0F / 9.0F, 1.0F, 0.5F}) {
        CAPTURE(aspect);
        CheckFits(camera.ViewProjection(aspect));
    }
}

TEST_CASE("[0004-CA-15] the camera turns with the pointer, stops before going over, zooms and goes back") {
    ViewerCamera camera(kBounds);
    const float start = camera.Distance();
    const Mat4 first = camera.ViewProjection(1.0F);

    // The pointer to the right turns the model with it: the camera goes to the side of −X.
    camera.Turn(Vec2{50.0F, 0.0F});
    CHECK(camera.Eye().x < camera.Center().x);
    CHECK(camera.Distance() == doctest::Approx(start));
    // Down raises the camera, never past 85°.
    camera.Turn(Vec2{0.0F, 10000.0F});
    CHECK(camera.Pitch() == doctest::Approx(ViewerCamera::kMostPitch));
    camera.Turn(Vec2{0.0F, -20000.0F});
    CHECK(camera.Pitch() == doctest::Approx(-ViewerCamera::kMostPitch));

    // Each step of the wheel away from the user comes 10% nearer, between a tenth and 20 times the start.
    camera.Zoom(1.0F);
    CHECK(camera.Distance() == doctest::Approx(start * 0.9F));
    camera.Zoom(-2.0F);
    CHECK(camera.Distance() == doctest::Approx(start / 0.9F));
    camera.Zoom(1000.0F);
    CHECK(camera.Distance() == doctest::Approx(start * ViewerCamera::kNearestZoom));
    camera.Zoom(-1000.0F);
    CHECK(camera.Distance() == doctest::Approx(start * ViewerCamera::kFarthestZoom));

    camera.Reset();
    CHECK(camera.ViewProjection(1.0F) == first);
}

TEST_CASE("a camera of a model without vertices still sees its point") {
    const ViewerCamera camera(ModelBounds{});
    CHECK(camera.Distance() > 0.0F);
    const Vec3 middle = nexum::core::ProjectPoint(camera.ViewProjection(1.0F), Vec3{0.0F, 0.0F, 0.0F});
    CHECK(middle.x == doctest::Approx(0.0F).epsilon(0.0001));
    CHECK(middle.z >= 0.0F);
    CHECK(middle.z <= 1.0F);
}

TEST_CASE(
    "[0005-CA-15] in a part of the image, the camera frames the model as in a whole image of that size") {
    const ViewerCamera camera(kBounds);
    constexpr nexum::render::TargetSize kImage{.width = 1000, .height = 500};
    constexpr nexum::render::ClipRect kPart{.x = 600, .y = 100, .width = 300, .height = 200};
    const Mat4 inPart = camera.ViewProjection(kImage, kPart);
    const Mat4 alone = camera.ViewProjection(300.0F / 200.0F);

    // Each corner of the model, and its center, lands on the pixel of the part where an image of the size of
    // the part alone puts it, at the same depth. The pixels go down from the top, and the clip space goes up.
    std::array<Vec3, 9> points{};
    const std::array<Vec3, 8> corners = CornersOf(kBounds);
    std::copy(corners.begin(), corners.end(), points.begin());
    points.back() = camera.Center();
    for (const Vec3& point : points) {
        CAPTURE(point.x);
        CAPTURE(point.y);
        CAPTURE(point.z);
        const Vec3 placed = nexum::core::ProjectPoint(inPart, point);
        const Vec3 seen = nexum::core::ProjectPoint(alone, point);
        CHECK((placed.x + 1.0F) * 500.0F == doctest::Approx(600.0F + ((seen.x + 1.0F) * 150.0F)));
        CHECK((1.0F - placed.y) * 250.0F == doctest::Approx(100.0F + ((1.0F - seen.y) * 100.0F)));
        CHECK(placed.z == doctest::Approx(seen.z));
    }
    // The center of the model in the middle of the part, the pixel (750, 200) of the image.
    const Vec3 middle = nexum::core::ProjectPoint(inPart, camera.Center());
    CHECK(middle.x == doctest::Approx(0.5F));
    CHECK(middle.y == doctest::Approx(0.2F));

    // The whole image as the part is the projection of the whole image.
    const Mat4 whole =
        camera.ViewProjection(kImage, nexum::render::ClipRect{.x = 0, .y = 0, .width = 1000, .height = 500});
    const Mat4 before = camera.ViewProjection(2.0F);
    for (int column = 0; column < 4; ++column) {
        for (int row = 0; row < 4; ++row) {
            CHECK(whole[column][row] == doctest::Approx(before[column][row]));
        }
    }
}
