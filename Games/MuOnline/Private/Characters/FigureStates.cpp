#include "Mu/Characters/FigureStates.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

#include "Nexum/Core/Assert.hpp"

namespace mu::characters {

namespace {

// The names of the states, in Portuguese, in the order of ClassState, MonsterState and BodyState: those of a
// character (the spec of the animations, section 3.3), those of the cycle of a monster model (section 8) and
// those of the body of the Skeleton (section 8.5).
constexpr std::array<std::string_view, kClassStateCount> kClassStateNames{"Parado", "Andar", "Correr",
                                                                          "Soco",   "Dano",  "Morte"};
constexpr std::array<std::string_view, kMonsterActionCount> kMonsterStateNames{
    "Parado", "Parado 2", "Andar", "Ataque 1", "Ataque 2", "Dano", "Morte"};
constexpr std::array<std::string_view, kBodyStateCount> kBodyStateNames{
    "Parado", "Parado na zona segura", "Andar", "Correr", "Ataque 1", "Ataque 2", "Dano", "Aparecer"};

// The action `number` of the player in the data. ReadCharactersData keeps in playerActions the action of
// each state.
[[nodiscard]] const PlayerAction& PlayerActionOf(const CharactersData& data, std::uint16_t number) noexcept {
    std::size_t found = 0;
    while (found < data.playerActions.size() && data.playerActions[found].action != number) {
        ++found;
    }
    NEXUM_ASSERT(found < data.playerActions.size());
    return data.playerActions[found];
}

// Where the walk and the run are among the states of a figure with the model of the player.
struct WalkAndRun {
    std::size_t walk = 0;
    std::size_t run = 0;
};

// The states that play the actions `actions` of the player, named `names`: each at the speed and with the end
// of its action, but the walk and the run, which play the speeds of the class `speedsOf` (the spec of the
// animations, sections 3.2 and 8.5).
template <std::size_t Count>
[[nodiscard]] FigureStates PlayerStates(const CharactersData& data,
                                        const std::array<std::string_view, Count>& names,
                                        const std::array<std::uint16_t, Count>& actions,
                                        const CharacterClass& speedsOf, WalkAndRun places) noexcept {
    FigureStates states;
    for (std::size_t index = 0; index < Count; ++index) {
        const PlayerAction& action = PlayerActionOf(data, actions[index]);
        FigureState state{.name = names[index],
                          .action = action.action,
                          .timing = action.timing,
                          .bonus = action.bonus,
                          .actionSource = action.source,
                          .speedSource = action.source};
        if (index == places.walk || index == places.run) {
            state.timing.speed = index == places.walk ? speedsOf.walkSpeed : speedsOf.runSpeed;
            state.speedSource = speedsOf.source;
        }
        states.Add(state);
    }
    return states;
}

// The 7 states of the cycle of a monster model: the action of each is its number.
[[nodiscard]] FigureStates ModelStates(const MonsterModel& model) noexcept {
    FigureStates states;
    for (std::size_t action = 0; action < kMonsterActionCount; ++action) {
        states.Add({.name = kMonsterStateNames[action],
                    .action = static_cast<std::uint16_t>(action),
                    .timing = model.actions[action],
                    .bonus = SpeedBonus::None,
                    .actionSource = model.source,
                    .speedSource = model.source});
    }
    return states;
}

} // namespace

void FigureStates::Add(const FigureState& state) noexcept {
    NEXUM_ASSERT(m_count < m_states.size());
    m_states[m_count] = state;
    ++m_count;
}

FigureStates ClassStates(const CharactersData& data, std::size_t characterClass) noexcept {
    NEXUM_ASSERT(characterClass < data.classes.size());
    const CharacterClass& read = data.classes[characterClass];
    return PlayerStates(data, kClassStateNames, read.states, read,
                        {.walk = static_cast<std::size_t>(ClassState::Walk),
                         .run = static_cast<std::size_t>(ClassState::Run)});
}

FigureStates MonsterStates(const CharactersData& data, std::size_t monster) noexcept {
    NEXUM_ASSERT(monster < data.monsters.size());
    const auto& figure = data.monsters[monster].figure;
    if (const auto* body = std::get_if<MonsterBody>(&figure)) {
        NEXUM_ASSERT(body->characterClass < data.classes.size());
        return PlayerStates(data, kBodyStateNames, body->states, data.classes[body->characterClass],
                            {.walk = static_cast<std::size_t>(BodyState::Walk),
                             .run = static_cast<std::size_t>(BodyState::Run)});
    }
    const auto* model = std::get_if<MonsterModelIndex>(&figure);
    NEXUM_ASSERT(model != nullptr && model->index < data.monsterModels.size());
    return ModelStates(data.monsterModels[model->index]);
}

} // namespace mu::characters
