#include "Nexum/Render/SceneList.hpp"

#include <algorithm>
#include <cstddef>
#include <string>
#include <tuple>

namespace nexum::render {

namespace {

[[nodiscard]] bool Blends(const MeshDraw& draw) noexcept {
    return draw.material.blending != Blending::None;
}

// What groups two meshes that do not blend: how they are drawn (the only parts of the material that change
// the pipeline of such a mesh; the cut does not), then the texture, then the order in which they were added,
// which keeps each group in that order.
[[nodiscard]] auto GroupOf(const MeshDraw& draw, std::uint16_t place) noexcept {
    return std::tuple{draw.material.twoSided, draw.material.writesDepth, draw.texture.index,
                      draw.texture.generation, place};
}

} // namespace

core::Result<void> SceneList::AddGroundPart(GroundMeshHandle part) {
    if (m_groundPartCount == kMaxGroundParts) {
        return core::MakeError("the scene list has room for " + std::to_string(kMaxGroundParts) +
                               " parts of a ground, and one more does not fit");
    }
    m_groundParts[m_groundPartCount] = part;
    ++m_groundPartCount;
    return {};
}

core::Result<std::uint32_t> SceneList::AddBones(std::span<const PaletteBone> bones) {
    if (bones.size() > kMaxBones - m_boneCount) {
        return core::MakeError("the scene list has room for " + std::to_string(kMaxBones) + " bones, and " +
                               std::to_string(bones.size()) + " more do not fit after its " +
                               std::to_string(m_boneCount));
    }
    const auto first = static_cast<std::uint32_t>(m_boneCount);
    std::ranges::copy(bones, m_bones.begin() + static_cast<std::ptrdiff_t>(m_boneCount));
    m_boneCount += bones.size();
    return first;
}

core::Result<void> SceneList::Add(MeshDraw draw) {
    if (m_count == kMaxDraws) {
        return core::MakeError("the scene list is full (" + std::to_string(kMaxDraws) + " meshes)");
    }
    m_draws[m_count] = draw;
    ++m_count;
    return {};
}

std::span<const std::uint16_t> SceneList::DrawingOrder(DrawOrder& order) const noexcept {
    const std::span<const MeshDraw> draws = Draws();
    std::size_t next = 0;
    const auto append = [&order, &next](std::size_t place) {
        order[next] = static_cast<std::uint16_t>(place);
        ++next;
    };
    for (std::size_t place = 0; place < draws.size(); ++place) {
        if (!Blends(draws[place])) {
            append(place);
        }
    }
    const std::size_t opaque = next;
    for (std::size_t place = 0; place < draws.size(); ++place) {
        if (Blends(draws[place])) {
            append(place);
        }
    }
    // std::sort works in place, without memory; the place in each key keeps each group in the order of
    // addition.
    std::ranges::sort(std::span(order).first(opaque), [draws](std::uint16_t first, std::uint16_t second) {
        return GroupOf(draws[first], first) < GroupOf(draws[second], second);
    });
    return std::span(order).first(draws.size());
}

} // namespace nexum::render
