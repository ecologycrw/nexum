// How far the camera is from what it follows (CA-13 of slice 10): the levels, the part that each tick goes
// and the distance between two ticks. The numbers are of the tests alone (INV-03). The distances and the part
// are sums of powers of 2, so every expected distance is exact.
#include <doctest/doctest.h>

#include <array>
#include <cstdint>
#include <limits>
#include <span>

#include "Nexum/GridRpg/Camera/CameraZoom.hpp"

namespace {

using nexum::gridrpg::CameraZoom;
using nexum::gridrpg::ZoomRules;

constexpr double kNan = std::numeric_limits<double>::quiet_NaN();
constexpr double kInfinity = std::numeric_limits<double>::infinity();

// The steps between them are not all alike.
constexpr std::array kDistances{16.0, 32.0, 64.0, 256.0};
constexpr ZoomRules kRules{.distances = kDistances, .firstLevel = 1, .partPerTick = 0.25};
static_assert(kRules.AreComplete());

[[nodiscard]] constexpr bool AreCompleteWith(std::span<const double> distances, std::size_t firstLevel,
                                             double partPerTick) {
    return ZoomRules{.distances = distances, .firstLevel = firstLevel, .partPerTick = partPerTick}
        .AreComplete();
}

constexpr std::array kOnlyOne{5.0};
constexpr std::array kAtZero{0.0, 5.0};
constexpr std::array kTwice{5.0, 5.0};
constexpr std::array kBackwards{6.0, 5.0};
constexpr std::array kWithNan{5.0, kNan, 6.0};
constexpr std::array kEndless{5.0, kInfinity};

static_assert(!ZoomRules{}.AreComplete());
static_assert(AreCompleteWith(kOnlyOne, 0, 1.0));
static_assert(!AreCompleteWith(kOnlyOne, 1, 1.0));
static_assert(!AreCompleteWith(kOnlyOne, 0, 0.0));
static_assert(!AreCompleteWith(kOnlyOne, 0, 1.5));
static_assert(!AreCompleteWith(kOnlyOne, 0, kNan));
static_assert(!AreCompleteWith(kAtZero, 0, 1.0));
static_assert(!AreCompleteWith(kTwice, 0, 1.0));
static_assert(!AreCompleteWith(kBackwards, 0, 1.0));
static_assert(!AreCompleteWith(kWithNan, 0, 1.0));
static_assert(!AreCompleteWith(kEndless, 0, 1.0));

// The distance at the end of the next tick.
[[nodiscard]] double AfterATick(CameraZoom& zoom) {
    zoom.Advance();
    return zoom.DistanceAt(1.0F);
}

} // namespace

TEST_CASE("[0010-CA-13] the zoom stands at the first level until someone asks for another") {
    CameraZoom zoom(kRules);
    CHECK(zoom.Level() == 1);
    CHECK(zoom.DistanceAt(0.0F) == 32.0);
    CHECK(zoom.DistanceAt(1.0F) == 32.0);
    CHECK(AfterATick(zoom) == 32.0);
    CHECK(zoom.DistanceAt(0.0F) == 32.0);
}

TEST_CASE("[0010-CA-13] the zoom goes a part of what is missing at each tick") {
    CameraZoom zoom(kRules);
    zoom.Step(1);
    CHECK(zoom.Level() == 2);
    // Only a tick moves the camera.
    CHECK(zoom.DistanceAt(1.0F) == 32.0);
    // A quarter of 32, and then a quarter of what is left.
    CHECK(AfterATick(zoom) == 40.0);
    CHECK(AfterATick(zoom) == 46.0);
    CHECK(AfterATick(zoom) == 50.5);
    CHECK(AfterATick(zoom) == 53.875);

    // On its way to 64, someone asks for the nearest one. It turns back from where it is.
    zoom.Step(-2);
    CHECK(zoom.Level() == 0);
    CHECK(AfterATick(zoom) == 44.40625);

    // It arrives, without going past it: what is missing gets smaller than any step of a double.
    double last = zoom.DistanceAt(1.0F);
    for (int tick = 0; tick < 200; ++tick) {
        const double now = AfterATick(zoom);
        CHECK(now >= 16.0);
        CHECK(now <= last);
        last = now;
    }
    CHECK(last == doctest::Approx(16.0).epsilon(1e-14));
    CHECK(zoom.DistanceAt(0.0F) == last);
}

TEST_CASE("[0010-CA-13] a zoom that goes the whole way at once arrives in one tick") {
    ZoomRules rules = kRules;
    rules.partPerTick = 1.0;
    CameraZoom zoom(rules);
    zoom.Step(2);
    CHECK(AfterATick(zoom) == 256.0);
    CHECK(AfterATick(zoom) == 256.0);
}

TEST_CASE("[0010-CA-13] the zoom stops at the last level on each side") {
    CameraZoom zoom(kRules);
    zoom.Step(3);
    CHECK(zoom.Level() == 3);
    zoom.Step(1);
    CHECK(zoom.Level() == 3);
    // What was asked for beyond the end is forgotten: one step back is one level nearer.
    zoom.Step(-1);
    CHECK(zoom.Level() == 2);
    zoom.Step(std::numeric_limits<std::int32_t>::min());
    CHECK(zoom.Level() == 0);
    zoom.Step(std::numeric_limits<std::int32_t>::max());
    CHECK(zoom.Level() == 3);
    zoom.Step(0);
    CHECK(zoom.Level() == 3);
}

TEST_CASE("[0010-CA-13] the drawing takes a distance between the last two ticks") {
    CameraZoom zoom(kRules);
    zoom.Step(1);
    zoom.Advance();
    zoom.Advance();
    // From 40 to 46.
    CHECK(zoom.DistanceAt(0.0F) == 40.0);
    CHECK(zoom.DistanceAt(0.5F) == 43.0);
    CHECK(zoom.DistanceAt(0.75F) == 44.5);
    CHECK(zoom.DistanceAt(1.0F) == 46.0);
    // The drawing gives nothing back: the next tick goes on from the last one.
    CHECK(AfterATick(zoom) == 50.5);
    CHECK(zoom.DistanceAt(0.0F) == 46.0);
    // Never before the first of the two ticks nor after the last one.
    CHECK(zoom.DistanceAt(-3.0F) == 46.0);
    CHECK(zoom.DistanceAt(7.0F) == 50.5);
    CHECK(zoom.DistanceAt(std::numeric_limits<float>::infinity()) == 50.5);
    CHECK(zoom.DistanceAt(std::numeric_limits<float>::quiet_NaN()) == 46.0);
}
