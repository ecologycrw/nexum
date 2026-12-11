#include "Mu/Assets/MeshDrawing.hpp"

#include <cstdint>

#include "Mu/Assets/MaterialTags.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Render/SceneList.hpp"

namespace mu::assets {

namespace {

using nexum::render::Blending;
using nexum::render::MeshLight;
using nexum::render::MeshMaterial;

// The three states of the table of section 5 of the spec of the light, in the words of the engine. Every
// state tests the depth with "less or equal", which the engine always does.
constexpr MeshMaterial kOpaque{
    .blending = Blending::None, .twoSided = false, .writesDepth = true, .cut = -1.0F};
constexpr MeshMaterial kCutAndBlend{
    .blending = Blending::Alpha, .twoSided = true, .writesDepth = true, .cut = kCutAlpha};
constexpr MeshMaterial kGlow{.blending = Blending::Add, .twoSided = true, .writesDepth = false, .cut = -1.0F};

constexpr std::uint32_t kLeftOutOfTheBody = kMaterialHiddenMesh | kMaterialHiddenInSomeDrawings;
constexpr std::uint32_t kSecondCopy = kMaterialBlackCopy | kMaterialTexturedCopy;

[[nodiscard]] bool HasAny(std::uint32_t tags, std::uint32_t marks) noexcept {
    return (tags & marks) != 0U;
}

} // namespace

MeshState StateOfMesh(std::uint32_t tags, MeshTexture texture, float objectAlpha) noexcept {
    if (HasAny(tags, kLeftOutOfTheBody)) {
        return MeshState::LeftOut;
    }
    if (HasAny(tags, kMaterialMayGlow)) {
        return MeshState::Glow;
    }
    if (texture.hasAlpha || objectAlpha < kOpaqueObjectAlpha) {
        return MeshState::CutAndBlend;
    }
    return MeshState::Opaque;
}

MeshDrawing DrawingOfMesh(MeshState state, const ModelLighting& lighting) noexcept {
    NEXUM_ASSERT(state != MeshState::LeftOut);
    if (state == MeshState::Glow) {
        return MeshDrawing{.material = kGlow,
                           .light = MeshLight{.color = lighting.body * lighting.glowStrength,
                                              .alpha = 1.0F,
                                              .usesDirection = false}};
    }
    return MeshDrawing{
        .material = state == MeshState::CutAndBlend ? kCutAndBlend : kOpaque,
        .light =
            MeshLight{.color = lighting.body, .alpha = lighting.alpha, .usesDirection = lighting.lightOn}};
}

bool AsksForSecondCopy(std::uint32_t tags) noexcept {
    return HasAny(tags, kSecondCopy);
}

} // namespace mu::assets
