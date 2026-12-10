#include "Nexum/Render/SceneList.hpp"

#include <string>

namespace nexum::render {

core::Result<void> SceneList::Add(MeshDraw draw) {
    if (m_count == kMaxDraws) {
        return core::MakeError("the scene list is full (" + std::to_string(kMaxDraws) + " meshes)");
    }
    m_draws[m_count] = draw;
    ++m_count;
    return {};
}

} // namespace nexum::render
