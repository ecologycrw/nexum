#include "Mu/Ground/GroundVertices.hpp"

#include <algorithm>
#include <iterator>

namespace mu::ground {

namespace {

using nexum::gridrpg::GroundCorner;
using nexum::render::GroundVertex;
using nexum::render::MovingTextures;

[[nodiscard]] MovingTextures MovingOf(const GroundCorner& corner) noexcept {
    if (corner.baseMoves) {
        return corner.topMoves ? MovingTextures::Both : MovingTextures::Base;
    }
    return corner.topMoves ? MovingTextures::Top : MovingTextures::None;
}

[[nodiscard]] GroundVertex VertexOf(const GroundCorner& corner) noexcept {
    return {.position = corner.position,
            .baseUv = corner.baseUv,
            .topUv = corner.topUv,
            .lightColumn = corner.column,
            .lightRow = corner.row,
            .baseTexture = corner.baseTexture,
            .topTexture = corner.topTexture,
            .topAlpha = corner.topAlpha,
            .moving = MovingOf(corner)};
}

} // namespace

std::vector<GroundVertex> VerticesOf(std::span<const GroundCorner> corners) {
    std::vector<GroundVertex> vertices;
    vertices.reserve(corners.size());
    std::ranges::transform(corners, std::back_inserter(vertices), VertexOf);
    return vertices;
}

} // namespace mu::ground
