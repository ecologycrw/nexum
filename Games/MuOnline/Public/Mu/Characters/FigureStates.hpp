#pragma once

// The states of a figure (the plan of slice 6, "As regras dos personagens e dos monstros"): which action each
// state plays, how fast and how it ends, from the data of the characters and of the monsters
// (CharactersData.hpp). A character has the states of ClassState; a monster with a monster model, the 7
// actions of its cycle, as MonsterState lists them; and a monster with the body of a character, as the
// Skeleton, the states of BodyState. The name of each state is in Portuguese, as the panel Animations shows
// it.
//
// The rules come from the spec of the animations of the knowledge center:
// - the action of a state is the one that the class gives it, and the form does not change it: an evolution
//   plays the actions of its class (section 3.3). A body plays the actions that the monster gives its states
//   (section 8.5);
// - the speed is the one of the action, except in the walk and in the run of a character, which play the
//   speeds of its class, and in those of a body, which play the speeds of the class of the body (sections
//   3.2 and 8.5);
// - the end is the one of the action (sections 3 and 8.3). The lock of the root comes from the model.
// The bonus of the speed does not enter: the viewer has no attack speed, so the punch and the attacks of the
// Skeleton play the speed of their action (docs/TECH_DEBT.md, TD-0063).

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "Mu/Characters/CharactersData.hpp"

namespace mu::characters {

// The 7 actions of the cycle of a monster model, which are its states, in the order of their numbers.
enum class MonsterState : std::uint8_t { Idle, SecondIdle, Walk, Attack1, Attack2, Shock, Death };

// A state of a figure. Its texts view the data that gave it and the names of this header: they live as long
// as the data does.
struct FigureState {
    // The name of the state, in Portuguese: "Parado", "Andar", "Ataque 1".
    std::string_view name;
    // The action that the state plays: the clip of the model of the player, for a character and for a body,
    // or the clip of the monster model, from 0 to 6.
    std::uint16_t action = 0;
    // The speed that the state plays and how it ends.
    ActionTiming timing;
    // How the bonus of the speed of the action is counted, which does not enter the speed (TD-0063).
    SpeedBonus bonus = SpeedBonus::None;
    // Where the action and its end come from: the source of the action of the player, or of the monster
    // model.
    std::string_view actionSource;
    // Where the speed comes from: the source of the class in the walk and in the run of a character or of a
    // body, and the actionSource in the other states.
    std::string_view speedSource;
};

// The most states that a figure has: those of a body.
inline constexpr std::size_t kMostFigureStates = kBodyStateCount;
static_assert(kClassStateCount <= kMostFigureStates && kMonsterActionCount <= kMostFigureStates);

// The states of a figure, in the order of the enum of its kind, kept without asking for memory.
class FigureStates {
public:
    // Adds a state after the others, up to kMostFigureStates.
    void Add(const FigureState& state) noexcept;

    // The states added, which live as long as this object does: a temporary does not give them.
    [[nodiscard]] std::span<const FigureState> States() const& noexcept { return {m_states.data(), m_count}; }
    [[nodiscard]] std::span<const FigureState> States() const&& = delete;

private:
    std::array<FigureState, kMostFigureStates> m_states{};
    std::size_t m_count = 0;
};

// The states of the class `characterClass`, its place in `data.classes`, in the order of ClassState: the same
// for each of its forms. `data` is as ReadCharactersData gives it.
[[nodiscard]] FigureStates ClassStates(const CharactersData& data, std::size_t characterClass) noexcept;

// The states of the monster `monster`, its place in `data.monsters`: in the order of MonsterState with a
// monster model, and of BodyState with the body of a character. `data` is as ReadCharactersData gives it.
[[nodiscard]] FigureStates MonsterStates(const CharactersData& data, std::size_t monster) noexcept;

} // namespace mu::characters
