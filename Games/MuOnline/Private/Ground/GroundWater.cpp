#include "Mu/Ground/GroundWater.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

#include "Mu/Ground/GroundNumbers.hpp"

namespace mu::ground {

namespace {

using nexum::time::Seconds;

// How much of the period has gone since it last started again, from 0 to less than the whole of it.
[[nodiscard]] double SinceLastStart(double time, Seconds period) noexcept {
    return std::fmod(time, period.count());
}

// An angle in turns, without the whole ones: from half a turn before 0 to half a turn after it. It is the
// smallest number for the angle, and a float keeps more of its digits: the phase of a column is multiplied by
// up to 255.
[[nodiscard]] double PartOfTurn(double radians) noexcept {
    return std::remainder(radians / (2.0 * std::numbers::pi), 1.0);
}

} // namespace

nexum::render::GroundMovement WaterMovementAt(Seconds sinceStart) noexcept {
    const double time = std::isfinite(sinceStart.count()) ? std::max(sinceStart.count(), 0.0) : 0.0;
    return {.drift = static_cast<float>(SinceLastStart(time, kWaterDriftTime) / kWaterDriftTime.count()),
            .waveHeight = static_cast<float>(kWindStrength * kWaterPerWind),
            .wavePhase =
                static_cast<float>(PartOfTurn(SinceLastStart(time, kWindTime) * kWindRadiansPerSecond)),
            .wavePhasePerColumn = static_cast<float>(PartOfTurn(kWindRadiansPerColumn))};
}

} // namespace mu::ground
