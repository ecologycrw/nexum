#include "Mu/Characters/MonsterDrawing.hpp"

#include <cstdint>
#include <optional>

namespace mu::characters {

namespace {

// The strength of a glow without the light of the data (section 6.1).
constexpr float kPlainGlowStrength = 1.0F;

} // namespace

assets::MeshesOfData MeshesOfMonster(const Monster& monster) noexcept {
    return assets::MeshesOfData{.hidden = monster.hiddenMesh,
                                .glow = monster.glow ? std::optional<std::uint16_t>{monster.glow->mesh}
                                                     : std::nullopt};
}

float GlowStrengthOfMonster(const Monster& monster) noexcept {
    return monster.glow ? monster.glow->strength : kPlainGlowStrength;
}

} // namespace mu::characters
