#pragma once

// The data of the characters and of the monsters, read from the text of Games/MuOnline/Data/characters.json
// (docs/adr/0050-dados-dos-personagens-e-dos-monstros.md, and the plan of slice 6, "O arquivo de dados"): the
// speed and the end of each action of the player that a state uses, the action of each class in each state
// and the 5 parts of each of its forms, the monster models with their 7 actions, and the monsters with their
// maps and levels on the server and what is drawn of each. The numbers come from the specs of the knowledge
// center, each with its source in the text (ADR 0037); this reader only takes them.
//
// The text comes from outside (INV-12). The JSON reader of the core checks it first (Nexum/Core/Json.hpp),
// and then each field is checked here: its kind, its range, the repetitions and the references between the
// parts. A refusal says the path of the field and the reason, as in "monsters[3].glowMesh: is the same mesh
// as the hiddenMesh"; a text that is not JSON keeps the reason of the core, with its line and column.

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "Nexum/Animation/FrameAdvance.hpp"
#include "Nexum/Core/Result.hpp"

namespace mu::characters {

// The only format of the text that this reader reads, in its field "format".
inline constexpr std::int64_t kCharactersDataFormat = 1;

// The fastest an action may play, in keys per tick: a limit of the Nexum against a number typed wrong, far
// above the speeds of the knowledge center (the plan of slice 6, "O arquivo de dados").
inline constexpr double kFastestActionSpeed = 10.0;

// The forms a class may have: the first and its evolutions (the spec of the animations, section 9).
inline constexpr std::size_t kMostClassForms = 3;

// How the bonus of the speed of an action is counted (the spec of the animations, section 3.1): only the
// kinds of the actions that the text has. The bonus itself does not enter the viewer (M4).
enum class SpeedBonus : std::uint8_t {
    None,
    // The A of the knowledge center: the attack speed times the factor of its table.
    Attack,
};

// How fast an action plays and how it ends.
struct ActionTiming {
    // In keys per tick, from 0 to kFastestActionSpeed.
    float speed = 0.0F;
    nexum::animation::ClipEnd end = nexum::animation::ClipEnd::Repeat;
};

// An action of the model of the player that some state uses.
struct PlayerAction {
    // The number of the action: the clip of the model of the player.
    std::uint16_t action = 0;
    ActionTiming timing;
    SpeedBonus bonus = SpeedBonus::None;
    // Where the numbers come from: the spec of the knowledge center and its section.
    std::string source;
};

// A model and the folder of its textures, by their names in the cache (Mu/Assets/CacheNames.hpp): the model
// as ModelPathOfName takes it (player/player), and the folder as TextureFolderPathOf does (player).
struct ModelInFolder {
    std::string model;
    std::string textures;
};

// The states of a character, in the order of CharacterClass::states.
enum class ClassState : std::uint8_t { Idle, Walk, Run, Punch, Shock, Death };
inline constexpr std::size_t kClassStateCount = 6;

// The parts of the body of a form, in the order of ClassForm::parts.
enum class BodyPart : std::uint8_t { Head, Armor, Pants, Gloves, Boots };
inline constexpr std::size_t kBodyPartCount = 5;

// A form of a class: the first, or one of its evolutions.
struct ClassForm {
    std::string name;
    // The model of each part, by its name in the cache, in the order of BodyPart.
    std::array<std::string, kBodyPartCount> parts;
};

struct CharacterClass {
    // The name that the body of a monster uses for the class.
    std::string id;
    // The action of each state, in the order of ClassState. Each is in CharactersData::playerActions.
    std::array<std::uint16_t, kClassStateCount> states{};
    // The speeds of the walk and of the run of the class, which take the place of those of their actions (the
    // spec of the animations, section 3.2), from 0 to kFastestActionSpeed.
    float walkSpeed = 0.0F;
    float runSpeed = 0.0F;
    // The glow of the hair pulses.
    bool hairPulse = false;
    // From 1 to kMostClassForms: the first and its evolutions.
    std::vector<ClassForm> forms;
    std::string source;
};

// The actions of the cycle of a monster model, 0 to 6.
inline constexpr std::size_t kMonsterActionCount = 7;

struct MonsterModel {
    // The name that a monster uses for the model.
    std::string id;
    ModelInFolder look;
    // The speed and the end of each action of the cycle.
    std::array<ActionTiming, kMonsterActionCount> actions{};
    std::string source;
};

// The states of the body of a character that a monster takes, in the order of MonsterBody::states.
enum class BodyState : std::uint8_t { Idle, SafeIdle, Walk, Run, Attack1, Attack2, Shock, Appear };
inline constexpr std::size_t kBodyStateCount = 8;

// The body of a character that a monster takes: models drawn over the pose of the model of the player, with
// the actions of the player.
struct MonsterBody {
    // The class whose speeds of the walk and of the run the body takes: its place in CharactersData::classes.
    std::size_t characterClass = 0;
    // The models drawn over the pose, by their names in the cache: at least one.
    std::vector<std::string> parts;
    std::string textures;
    // The action of each state, in the order of BodyState. Each is in CharactersData::playerActions.
    std::array<std::uint16_t, kBodyStateCount> states{};
};

// The monster model that a monster takes: its place in CharactersData::monsterModels.
struct MonsterModelIndex {
    std::size_t index = 0;
};

// The mesh of a monster model that glows, and the strength of the glow.
struct MonsterGlow {
    std::uint16_t mesh = 0;
    // From 0 to 1.
    float strength = 1.0F;
};

struct Monster {
    // The number of the monster on the server.
    std::uint16_t number = 0;
    std::string name;
    // Where the monster appears on the server, by the name of the map, as "Lorencia", and its level there:
    // values of the server, which the panel Monsters of the viewer shows.
    std::string map;
    std::uint16_t level = 0;
    // What is drawn: a monster model, or the body of a character.
    std::variant<MonsterModelIndex, MonsterBody> figure;
    // The mesh of the monster model left out of the drawing, if any. Only with a monster model.
    std::optional<std::uint16_t> hiddenMesh;
    // The mesh that glows, if any, never the hidden one. Only with a monster model.
    std::optional<MonsterGlow> glow;
    // The look level, which gives the monster a light of its own: one of the table of the drawing
    // (Mu/Assets/MeshDrawing.hpp, kLookLevelLights), today 0, 1 or 3.
    std::uint8_t lookLevel = 0;
    std::string source;
};

struct CharactersData {
    // The model of the player: its skeleton and actions, which the parts of the forms and the bodies use.
    ModelInFolder player;
    // Each action once.
    std::vector<PlayerAction> playerActions;
    // Each id once.
    std::vector<CharacterClass> classes;
    // Each id once.
    std::vector<MonsterModel> monsterModels;
    // Each number once.
    std::vector<Monster> monsters;
};

// Reads the text of the data of the characters and of the monsters, in the format kCharactersDataFormat.
// Refuses, with the path of the field and the reason, a field that is missing, of another kind or that the
// format does not know; a speed outside 0 to kFastestActionSpeed; an end or a bonus that does not exist; a
// repeated action, class, monster model or monster number; a state whose action is not in playerActions; a
// class without a form or with more than kMostClassForms; a name that does not make a path of the cache; a
// monster model without exactly 7 actions; a monster whose model or class does not exist, or that has neither
// a model nor a body, or both; a level of a monster that is not a whole number of 0 to 65535; a look level
// without a known light; a glow mesh that is the hidden mesh; and an empty source, name or map.
[[nodiscard]] nexum::core::Result<CharactersData> ReadCharactersData(std::string_view text);

} // namespace mu::characters
