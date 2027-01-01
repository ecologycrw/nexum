#include "Mu/Ground/GroundScene.hpp"

#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Result.hpp"
#include "Nexum/GridRpg/Terrain/ViewVolume.hpp"

namespace mu::ground {

void ShowGround(const LoadedGround& ground, const nexum::core::DMat4& viewProjection,
                const nexum::render::GroundMovement& movement, nexum::render::SceneList& scene) {
    NEXUM_ASSERT(scene.GroundParts().empty());
    scene.SetViewProjection(nexum::core::Mat4{viewProjection});
    scene.SetGround({.textures = ground.textures, .light = ground.lightOnGpu, .movement = movement});
    const nexum::gridrpg::ViewVolume seen(viewProjection);
    for (const GroundPartOnGpu& part : ground.parts) {
        if (seen.MaySee(part.box)) {
            // A map never has more parts than a scene has room for (kGroundRoom).
            const nexum::core::Result<void> added = scene.AddGroundPart(part.mesh);
            NEXUM_ASSERT(added.has_value());
        }
    }
}

} // namespace mu::ground
