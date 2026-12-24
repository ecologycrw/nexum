#pragma once

// The neutral events of the world (Mu/World/WorldEvent.hpp) that the tests of the view of the world
// (WorldViewTest.cpp) and of the map tool give to it, without packets and without a network. The cells and
// the ids are those of the examples of the plan of slice 1 ("Comportamento: os pacotes do mundo e os
// eventos").

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

#include "Mu/World/WorldEvent.hpp"

namespace world_events {

inline constexpr mu::world::ObjectId kHero{0x0200};
inline constexpr mu::world::ObjectId kMonster{0x0021};

[[nodiscard]] inline mu::world::ObjectName Name(std::string_view text) {
    std::array<std::byte, mu::world::ObjectName::kLongest> bytes{};
    for (std::size_t index = 0; index < std::min(text.size(), bytes.size()); ++index) {
        bytes[index] = static_cast<std::byte>(text[index]);
    }
    return mu::world::ObjectName::FromBytes(bytes);
}

[[nodiscard]] inline mu::world::HeroLoaded Hero() {
    return mu::world::HeroLoaded{.id = kHero,
                                 .map = 0,
                                 .position = {145, 123},
                                 .stats = {.health = 110, .mana = 20, .attackSpeed = 29, .magicSpeed = 29},
                                 .maxima = {.health = 120, .mana = 30}};
}

[[nodiscard]] inline mu::world::ObjectEntered Player(mu::world::ObjectId id, std::string_view name,
                                                     mu::world::Cell position) {
    mu::world::ObjectEntered entered;
    entered.id = id;
    entered.kind = mu::world::ObjectKind::Player;
    entered.position = position;
    entered.target = position;
    entered.name = Name(name);
    return entered;
}

[[nodiscard]] inline mu::world::ObjectEntered Monster(mu::world::ObjectId id, std::uint16_t type,
                                                      mu::world::Cell position) {
    mu::world::ObjectEntered entered;
    entered.id = id;
    entered.kind = mu::world::ObjectKind::NpcOrMonster;
    entered.justAppeared = true;
    entered.position = position;
    entered.target = position;
    entered.rotation = 3;
    entered.typeNumber = type;
    return entered;
}

} // namespace world_events
