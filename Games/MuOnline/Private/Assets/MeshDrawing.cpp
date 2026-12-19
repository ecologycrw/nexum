#include "Mu/Assets/MeshDrawing.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <optional>

#include "Mu/Assets/MaterialTags.hpp"
#include "Nexum/Core/Assert.hpp"
#include "Nexum/Core/Math.hpp"
#include "Nexum/Render/SceneList.hpp"
#include "Nexum/Time/TickClock.hpp"

namespace mu::assets {

namespace {

using nexum::core::Vec3;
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

// The pulse of the hair (the spec of the animations, section 9): its middle, how far it swings, and how fast
// its angle turns, in radians for each millisecond, a turn in about 6.3 s.
constexpr double kHairPulseMiddle = 0.7;
constexpr double kHairPulseSwing = 0.1;
constexpr double kHairPulseTurn = 0.001;
// The milliseconds of one tick.
constexpr double kTickMilliseconds =
    std::chrono::duration<double, std::milli>(nexum::time::kTickDuration).count();

[[nodiscard]] bool HasAny(std::uint32_t tags, std::uint32_t marks) noexcept {
    return (tags & marks) != 0U;
}

} // namespace

std::optional<Vec3> LightOfLookLevel(std::uint8_t level) noexcept {
    const auto found = std::ranges::find(kLookLevelLights, level, &LookLevelLight::level);
    if (found == kLookLevelLights.end()) {
        return std::nullopt;
    }
    return found->light;
}

std::optional<ModelLighting> ViewerMonsterLighting(std::uint8_t lookLevel, float glowStrength) noexcept {
    const std::optional<Vec3> own = LightOfLookLevel(lookLevel);
    if (!own) {
        return std::nullopt;
    }
    ModelLighting lighting;
    lighting.body = Vec3{kViewerFloorLight, kViewerFloorLight, kViewerFloorLight} + *own;
    lighting.glowStrength = glowStrength;
    return lighting;
}

float HairGlowStrength(std::uint64_t ticks, float alpha) noexcept {
    // In double: after hours of ticks, the milliseconds still keep the part of the frame.
    const double milliseconds = (static_cast<double>(ticks) + static_cast<double>(alpha)) * kTickMilliseconds;
    return static_cast<float>(kHairPulseMiddle + (kHairPulseSwing * std::sin(kHairPulseTurn * milliseconds)));
}

ModelLighting ViewerCharacterLighting(bool hairPulses, std::uint64_t ticks, float alpha) noexcept {
    ModelLighting lighting;
    lighting.body = kOwnPlayerLight;
    lighting.glowStrength = hairPulses ? HairGlowStrength(ticks, alpha) : 1.0F;
    return lighting;
}

MeshState StateOfMesh(const MeshOfModel& mesh, float objectAlpha, const MeshesOfData& data) noexcept {
    if (HasAny(mesh.tags, kLeftOutOfTheBody) || (data.hidden && mesh.index == *data.hidden)) {
        return MeshState::LeftOut;
    }
    if (HasAny(mesh.tags, kMaterialMayGlow) || (data.glow && mesh.texture == *data.glow)) {
        return MeshState::Glow;
    }
    if (mesh.file.hasAlpha || objectAlpha < kOpaqueObjectAlpha) {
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
