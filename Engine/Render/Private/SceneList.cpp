#include "Nexum/Render/SceneList.hpp"

#include <algorithm>
#include <cstddef>
#include <string>

namespace nexum::render {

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

} // namespace nexum::render
