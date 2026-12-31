#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"

#include <algorithm>
#include <cmath>

namespace nexum::gridrpg {

namespace {

// How far the rounding of the GPU may move a point across a side, for each unit of the numbers that are added
// up to place it. The matrix is rounded to float once, and each product and each sum, once more: they are
// fewer than ten steps of 2^-24. This is sixteen of them.
constexpr double kRounding = 1.0 / (1 << 20);

// One row of the matrix: the numbers that a point is multiplied by to give one of its coordinates in the clip
// space.
struct Row {
    core::DVec3 numbers{};
    double added = 0.0;
};

[[nodiscard]] Row RowOf(const core::DMat4& matrix, int row) noexcept {
    return {.numbers = {matrix[0][row], matrix[1][row], matrix[2][row]}, .added = matrix[3][row]};
}

[[nodiscard]] core::DVec3 SizesOf(const core::DVec3& numbers) noexcept {
    return {std::abs(numbers.x), std::abs(numbers.y), std::abs(numbers.z)};
}

} // namespace

ViewVolume::ViewVolume(const core::DMat4& viewProjection) noexcept {
    // A point is seen when x and y are from -w to w, and z, from 0 to w. Each side says one of these six with
    // a sum of rows, so it needs no division: a point behind the eye, whose w is below 0, is outside too.
    const Row w = RowOf(viewProjection, 3);
    const auto sideOf = [&w](double part, double sign, const Row& row) {
        return Side{.inward = (w.numbers * part) + (row.numbers * sign),
                    .offset = (w.added * part) + (row.added * sign),
                    .largest = (SizesOf(w.numbers) * part) + SizesOf(row.numbers),
                    .largestOffset = (std::abs(w.added) * part) + std::abs(row.added)};
    };
    const Row x = RowOf(viewProjection, 0);
    const Row y = RowOf(viewProjection, 1);
    const Row z = RowOf(viewProjection, 2);
    m_sides = {sideOf(1.0, 1.0, x),  sideOf(1.0, -1.0, x), sideOf(1.0, 1.0, y),
               sideOf(1.0, -1.0, y), sideOf(0.0, 1.0, z),  sideOf(1.0, -1.0, z)};
}

bool ViewVolume::MaySee(const WorldBox& box) const noexcept {
    const core::DVec3 least{box.least};
    const core::DVec3 most{box.most};
    return std::ranges::none_of(m_sides, [&least, &most](const Side& side) {
        // The corner of the box that is the farthest to the inner side. When even it is outside, all of the
        // box is.
        const double farthest = std::max(side.inward.x * least.x, side.inward.x * most.x) +
                                std::max(side.inward.y * least.y, side.inward.y * most.y) +
                                std::max(side.inward.z * least.z, side.inward.z * most.z) + side.offset;
        const double largest = (side.largest.x * std::max(std::abs(least.x), std::abs(most.x))) +
                               (side.largest.y * std::max(std::abs(least.y), std::abs(most.y))) +
                               (side.largest.z * std::max(std::abs(least.z), std::abs(most.z))) +
                               side.largestOffset;
        // With a number that is not a number, this is false, and the box stays.
        return farthest < -(largest * kRounding);
    });
}

} // namespace nexum::gridrpg
