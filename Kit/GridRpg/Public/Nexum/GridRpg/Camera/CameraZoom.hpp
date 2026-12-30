#pragma once

// How far a camera is from what it follows, on the distances that a game gives it. The player asks for a
// nearer or a farther one, and the camera goes there little by little: at each tick, a part of what is
// missing. The drawing takes a distance between two ticks, and gives nothing back (INV-04, INV-05).

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>

namespace nexum::gridrpg {

// The numbers of a game for the zoom of its camera, all of them its own (INV-03).
struct ZoomRules {
    // The distances where the camera stops, from the nearest to the farthest, in the unit of the map. They
    // are a constant of the game, and the zoom only looks at them.
    std::span<const double> distances;
    // Where the camera starts, by the place in the list.
    std::size_t firstLevel = 0;
    // The part of what is missing that each tick goes: 1 goes all the way at once.
    double partPerTick = 0.0;

    // Whether a camera can use the numbers: at least one distance, each one farther than the one before and
    // the first one above 0, a start in the list and a part above 0 and up to 1. Rules that nobody filled in
    // are not complete.
    [[nodiscard]] constexpr bool AreComplete() const noexcept {
        double before = 0.0;
        for (const double distance : distances) {
            if (!(distance > before && distance <= std::numeric_limits<float>::max())) {
                return false;
            }
            before = distance;
        }
        return firstLevel < distances.size() && partPerTick > 0.0 && partPerTick <= 1.0;
    }
};

class CameraZoom {
public:
    // A camera that stands at the first level. The rules have to be complete: they are constants of the game.
    explicit CameraZoom(const ZoomRules& rules) noexcept;

    // Asks for the distance so many levels farther, or nearer when they are negative, and stops at the last
    // one on each side. The levels count from the one asked for last, also while the camera is still on its
    // way. The camera only moves with the ticks.
    void Step(std::int32_t levels) noexcept;

    // Goes one tick.
    void Advance() noexcept;

    // The level asked for last, by its place in the list of the game.
    [[nodiscard]] std::size_t Level() const noexcept { return m_level; }

    // The distance to draw between two ticks: with `alpha` 0, the one of the tick before, and with 1, the one
    // of the last tick. Anything outside that counts as the nearest of the two, and what is not a number, as
    // 0 (INV-12). While the camera stands, it is exactly the same with every `alpha`.
    [[nodiscard]] double DistanceAt(float alpha) const noexcept;

private:
    ZoomRules m_rules;
    std::size_t m_level;
    double m_now;
    double m_before;
};

} // namespace nexum::gridrpg
